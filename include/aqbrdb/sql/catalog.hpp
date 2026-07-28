#ifndef AQBRDB_SQL_CATALOG_HPP
#define AQBRDB_SQL_CATALOG_HPP

#include "aqbrdb/cache/page_pool.hpp"
#include "aqbrdb/cache/lru_evictor.hpp"
#include "aqbrdb/core/types.hpp"
#include "aqbrdb/exec/disk_table.hpp"
#include "aqbrdb/io/storage_engine.hpp"
#include "aqbrdb/tree/btree_index.hpp"
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace aqbrdb::sql {

struct ColumnInfo {
    std::string name;
    enum class Type { INT } type = Type::INT;
};

class Catalog {
public:
    explicit Catalog(const std::string& dataDir);

    void createTable(const std::string& name, const std::vector<ColumnInfo>& columns);
    void createIndex(const std::string& tableName, size_t columnIndex);
    void dropTable(const std::string& name);

    bool hasTable(const std::string& name) const;
    const std::vector<ColumnInfo>& getColumns(const std::string& name) const;
    size_t getColumnIndex(const std::string& table, const std::string& col) const;

    exec::DiskBackedTable* getTable(const std::string& name);
    cache::PagePool* getPool(const std::string& name);
    tree::BTreeIndex* getIndex(const std::string& name);
    bool hasIndex(const std::string& name) const;
    io::StorageEngine* getDataStorage(const std::string& name);
    io::StorageEngine* getIndexStorage(const std::string& name);

    std::vector<std::string> tableNames() const;
    void flushAll();

private:
    struct TableEntry {
        std::vector<ColumnInfo> columns;
        size_t indexedColumn = 0;
        bool hasIndex = false;
        std::unique_ptr<io::StorageEngine> dataStorage;
        std::unique_ptr<io::StorageEngine> indexStorage;
        std::unique_ptr<cache::PagePool> pool;
        std::unique_ptr<exec::DiskBackedTable> table;
        std::unique_ptr<tree::BTreeIndex> index;
    };

    std::string tableDataPath(const std::string& name) const;
    std::string tableIndexPath(const std::string& name) const;

    std::string catalogPath() const;
    void persist();
    void load();

    std::string m_dataDir;
    std::unordered_map<std::string, TableEntry> m_tables;
    bool m_loading = false;
};

} // namespace aqbrdb::sql

#endif
