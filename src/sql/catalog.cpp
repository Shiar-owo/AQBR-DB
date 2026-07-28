#include "aqbrdb/sql/catalog.hpp"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace aqbrdb::sql {

Catalog::Catalog(const std::string& dataDir)
    : m_dataDir(dataDir)
{
    std::filesystem::create_directories(m_dataDir);
    load();
}

std::string Catalog::catalogPath() const {
    return m_dataDir + "/_catalog.txt";
}

std::string Catalog::tableDataPath(const std::string& name) const {
    return m_dataDir + "/" + name + ".db";
}

std::string Catalog::tableIndexPath(const std::string& name) const {
    return m_dataDir + "/" + name + ".idx";
}

void Catalog::persist() {
    std::ofstream out(catalogPath());
    if (!out) return;
    for (const auto& [name, entry] : m_tables) {
        out << name;
        for (const auto& c : entry.columns) {
            out << " " << c.name;
        }
        out << "\n";
    }
}

void Catalog::load() {
    m_loading = true;
    std::ifstream in(catalogPath());
    if (!in) { m_loading = false; return; }
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::istringstream iss(line);
        std::string name;
        iss >> name;
        std::vector<ColumnInfo> cols;
        std::string colName;
        while (iss >> colName) {
            cols.push_back({colName, ColumnInfo::Type::INT});
        }
        if (!cols.empty()) {
            createTable(name, cols);
            if (std::filesystem::exists(tableIndexPath(name)) &&
                std::filesystem::file_size(tableIndexPath(name)) > 0) {
                createIndex(name, 0);
            }
        }
    }
    m_loading = false;
}

void Catalog::createTable(const std::string& name, const std::vector<ColumnInfo>& columns) {
    if (m_tables.find(name) != m_tables.end()) {
        return;
    }

    TableEntry entry;
    entry.columns = columns;
    entry.dataStorage = std::make_unique<io::StorageEngine>(tableDataPath(name));
    entry.indexStorage = std::make_unique<io::StorageEngine>(tableIndexPath(name));

    entry.pool = std::make_unique<cache::PagePool>(
        64, entry.indexStorage.get(),
        std::make_unique<cache::LRUEvictor>(64));
    entry.table = std::make_unique<exec::DiskBackedTable>(entry.dataStorage.get());

    m_tables[name] = std::move(entry);
    if (!m_loading) persist();
}

void Catalog::createIndex(const std::string& tableName, size_t columnIndex) {
    auto it = m_tables.find(tableName);
    if (it == m_tables.end()) {
        throw std::runtime_error("table not found: " + tableName);
    }
    if (it->second.hasIndex) {
        return;
    }
    it->second.hasIndex = true;
    it->second.indexedColumn = columnIndex;
    it->second.index = std::make_unique<tree::BTreeIndex>(it->second.pool.get());
}

void Catalog::dropTable(const std::string& name) {
    auto it = m_tables.find(name);
    if (it == m_tables.end()) {
        throw std::runtime_error("table not found: " + name);
    }
    it->second.pool->flushAll();
    it->second.dataStorage.reset();
    it->second.indexStorage.reset();
    m_tables.erase(it);
    std::filesystem::remove(tableDataPath(name));
    std::filesystem::remove(tableIndexPath(name));
    persist();
}

bool Catalog::hasTable(const std::string& name) const {
    return m_tables.find(name) != m_tables.end();
}

const std::vector<ColumnInfo>& Catalog::getColumns(const std::string& name) const {
    auto it = m_tables.find(name);
    if (it == m_tables.end()) {
        throw std::runtime_error("table not found: " + name);
    }
    return it->second.columns;
}

size_t Catalog::getColumnIndex(const std::string& table, const std::string& col) const {
    auto it = m_tables.find(table);
    if (it == m_tables.end()) {
        throw std::runtime_error("table not found: " + table);
    }
    for (size_t i = 0; i < it->second.columns.size(); ++i) {
        if (it->second.columns[i].name == col) return i;
    }
    throw std::runtime_error("column not found: " + col + " in table " + table);
}

exec::DiskBackedTable* Catalog::getTable(const std::string& name) {
    return m_tables.at(name).table.get();
}

cache::PagePool* Catalog::getPool(const std::string& name) {
    return m_tables.at(name).pool.get();
}

tree::BTreeIndex* Catalog::getIndex(const std::string& name) {
    auto& entry = m_tables.at(name);
    return entry.index.get();
}

bool Catalog::hasIndex(const std::string& name) const {
    auto it = m_tables.find(name);
    return it != m_tables.end() && it->second.hasIndex;
}

io::StorageEngine* Catalog::getDataStorage(const std::string& name) {
    return m_tables.at(name).dataStorage.get();
}

io::StorageEngine* Catalog::getIndexStorage(const std::string& name) {
    return m_tables.at(name).indexStorage.get();
}

std::vector<std::string> Catalog::tableNames() const {
    std::vector<std::string> names;
    for (const auto& [name, _] : m_tables) {
        names.push_back(name);
    }
    return names;
}

void Catalog::flushAll() {
    persist();
    for (auto& [_, entry] : m_tables) {
        entry.pool->flushAll();
    }
}

} // namespace aqbrdb::sql
