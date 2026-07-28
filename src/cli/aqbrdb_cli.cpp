#include "aqbrdb/cache/page_pool.hpp"
#include "aqbrdb/cache/lru_evictor.hpp"
#include "aqbrdb/exec/data_row.hpp"
#include "aqbrdb/exec/disk_table.hpp"
#include "aqbrdb/exec/index_probe.hpp"
#include "aqbrdb/exec/query_step.hpp"
#include "aqbrdb/exec/table_walker.hpp"
#include "aqbrdb/sql/catalog.hpp"
#include "aqbrdb/sql/lexer.hpp"
#include "aqbrdb/sql/parser.hpp"
#include "aqbrdb/sql/plan_builder.hpp"
#include "aqbrdb/tree/btree_index.hpp"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>

using namespace aqbrdb;
using namespace aqbrdb::core;
using namespace aqbrdb::io;
using namespace aqbrdb::cache;
using namespace aqbrdb::tree;
using namespace aqbrdb::exec;
using namespace aqbrdb::sql;

namespace {

// ----- legacy helpers (existing CLI commands) -----

struct Paths {
    std::filesystem::path dir{ "data" };
    std::filesystem::path tablePath() const { return dir / "aqbrdb_cli_table.db"; }
    std::filesystem::path indexPath() const { return dir / "aqbrdb_cli_index.db"; }
};

Paths pathsFromArgs(int argc, char** argv, int index) {
    Paths paths;
    if (argc > index) paths.dir = argv[index];
    return paths;
}

int32_t parseI32(const char* text, const std::string& name) {
    try {
        size_t consumed = 0;
        int value = std::stoi(text, &consumed);
        if (text[consumed] != '\0') throw std::invalid_argument("trailing");
        return static_cast<int32_t>(value);
    } catch (const std::exception&) {
        throw std::runtime_error("invalid argument for " + name + ": " + text);
    }
}

size_t parseSize(const char* text, const std::string& name) {
    try {
        size_t consumed = 0;
        unsigned long value = std::stoul(text, &consumed);
        if (text[consumed] != '\0') throw std::invalid_argument("trailing");
        return static_cast<size_t>(value);
    } catch (const std::exception&) {
        throw std::runtime_error("invalid argument for " + name + ": " + text);
    }
}

void printRow(const DataRow& row) {
    std::cout << "(";
    for (size_t i = 0; i < row.values.size(); ++i) {
        if (i > 0) std::cout << ", ";
        std::cout << row.values[i];
    }
    std::cout << ")";
}

void ensureDir(const Paths& paths) {
    std::filesystem::create_directories(paths.dir);
}

int cmdInit(const Paths& paths) {
    ensureDir(paths);
    std::filesystem::remove(paths.tablePath());
    std::filesystem::remove(paths.indexPath());

    StorageEngine tableDisk(paths.tablePath().string());
    StorageEngine indexDisk(paths.indexPath().string());
    PagePool pool(64, &indexDisk, std::make_unique<LRUEvictor>(64));
    BTreeIndex index(&pool);
    pool.flushAll();
    tableDisk.flush();

    std::cout << "Initialized AqbrDB CLI\n"
              << "table=" << paths.tablePath() << "\n"
              << "index=" << paths.indexPath() << "\n"
              << "bplus_root=" << index.rootPageId() << " height=" << index.height() << "\n";
    return 0;
}

int cmdInsert(const Paths& paths, int32_t key, int32_t value) {
    ensureDir(paths);
    StorageEngine tableDisk(paths.tablePath().string());
    StorageEngine indexDisk(paths.indexPath().string());
    DiskBackedTable table(&tableDisk);
    PagePool pool(64, &indexDisk, std::make_unique<LRUEvictor>(64));
    BTreeIndex index(&pool);

    RecordAddr rid = table.insert(DataRow{{key, value}});
    index.insert(key, rid);
    tableDisk.flush();
    pool.flushAll();

    std::cout << "insert key=" << key << " value=" << value
              << " rid=(page=" << rid.pageId << ", slot=" << rid.slotId << ")\n";
    return 0;
}

int cmdInsertBulk(const Paths& paths, size_t count) {
    ensureDir(paths);
    StorageEngine tableDisk(paths.tablePath().string());
    StorageEngine indexDisk(paths.indexPath().string());
    DiskBackedTable table(&tableDisk);
    PagePool pool(128, &indexDisk, std::make_unique<LRUEvictor>(128));
    BTreeIndex index(&pool);

    for (size_t i = 0; i < count; ++i) {
        int32_t k = static_cast<int32_t>(i);
        int32_t v = static_cast<int32_t>(i * 10);
        RecordAddr rid = table.insert(DataRow{{k, v}});
        index.insert(k, rid);
    }
    tableDisk.flush();
    pool.flushAll();

    std::cout << "insert-bulk rows=" << count
              << " table_pages=" << tableDisk.pageCount()
              << " index_pages=" << indexDisk.pageCount()
              << " bplus_height=" << index.height() << "\n";
    return 0;
}

int cmdFind(const Paths& paths, int32_t key) {
    StorageEngine tableDisk(paths.tablePath().string());
    StorageEngine indexDisk(paths.indexPath().string());
    DiskBackedTable table(&tableDisk);
    PagePool pool(64, &indexDisk, std::make_unique<LRUEvictor>(64));
    BTreeIndex index(&pool);
    pool.resetMetrics();

    IndexProbe probe(index, table, key);
    probe.open();
    auto row = probe.next();
    probe.close();

    auto rid = index.search(key);
    if (!row.has_value() || !rid.has_value()) {
        std::cout << "not-found key=" << key << "\n";
        return 1;
    }

    std::cout << "found key=" << key << " rid=(page=" << rid->pageId << ", slot=" << rid->slotId << ") tuple=";
    printRow(*row);
    std::cout << " buffer_hits=" << pool.cacheHits()
              << " buffer_misses=" << pool.cacheMisses()
              << " hit_rate=" << pool.hitRate() << "\n";
    return 0;
}

int cmdRange(const Paths& paths, int32_t start, int32_t end) {
    StorageEngine tableDisk(paths.tablePath().string());
    StorageEngine indexDisk(paths.indexPath().string());
    DiskBackedTable table(&tableDisk);
    PagePool pool(64, &indexDisk, std::make_unique<LRUEvictor>(64));
    BTreeIndex index(&pool);
    pool.resetMetrics();

    IndexProbe probe(index, table, start, end);
    probe.open();
    size_t printed = 0;
    while (auto row = probe.next()) {
        std::cout << "row tuple=";
        printRow(*row);
        std::cout << "\n";
        ++printed;
    }
    probe.close();

    std::cout << "range start=" << start << " end=" << end
              << " rows=" << printed
              << " buffer_hits=" << pool.cacheHits()
              << " buffer_misses=" << pool.cacheMisses()
              << " hit_rate=" << pool.hitRate() << "\n";
    return 0;
}

int cmdStats(const Paths& paths) {
    StorageEngine tableDisk(paths.tablePath().string());
    StorageEngine indexDisk(paths.indexPath().string());
    DiskBackedTable table(&tableDisk);
    PagePool pool(64, &indexDisk, std::make_unique<LRUEvictor>(64));
    BTreeIndex index(&pool);

    size_t rows = 0;
    std::optional<int32_t> sampleKey;
    DiskBackedTable::RowCursor cursor;
    while (auto row = table.next(cursor)) {
        if (!sampleKey.has_value() && row->size() > 0) {
            sampleKey = row->get(0);
        }
        ++rows;
    }

    pool.resetMetrics();
    if (sampleKey.has_value()) {
        index.search(*sampleKey);
        index.search(*sampleKey);
    }

    std::cout << "stats rows=" << rows
              << " table_pages=" << tableDisk.pageCount()
              << " index_pages=" << indexDisk.pageCount()
              << " bplus_root=" << index.rootPageId()
              << " bplus_height=" << index.height()
              << " sample_key=" << (sampleKey.has_value() ? std::to_string(*sampleKey) : "none")
              << " buffer_hits=" << pool.cacheHits()
              << " buffer_misses=" << pool.cacheMisses()
              << " hit_rate=" << pool.hitRate() << "\n";
    return 0;
}

int cmdReopenCheck(const Paths& paths, int32_t key) {
    std::optional<RecordAddr> first;
    std::optional<DataRow> firstRow;
    {
        StorageEngine tableDisk(paths.tablePath().string());
        StorageEngine indexDisk(paths.indexPath().string());
        DiskBackedTable table(&tableDisk);
        PagePool pool(16, &indexDisk, std::make_unique<LRUEvictor>(16));
        BTreeIndex index(&pool);
        first = index.search(key);
        if (first.has_value()) firstRow = table.read(*first);
    }

    std::optional<RecordAddr> second;
    std::optional<DataRow> secondRow;
    {
        StorageEngine tableDisk(paths.tablePath().string());
        StorageEngine indexDisk(paths.indexPath().string());
        DiskBackedTable table(&tableDisk);
        PagePool pool(16, &indexDisk, std::make_unique<LRUEvictor>(16));
        BTreeIndex index(&pool);
        second = index.search(key);
        if (second.has_value()) secondRow = table.read(*second);
    }

    bool ok = first.has_value() && second.has_value() && firstRow.has_value() && secondRow.has_value() &&
              *first == *second && firstRow->values == secondRow->values;

    std::cout << "reopen-check key=" << key << " status=" << (ok ? "ok" : "failed");
    if (ok) {
        std::cout << " rid=(page=" << first->pageId << ", slot=" << first->slotId << ") tuple=";
        printRow(*firstRow);
    }
    std::cout << "\n";
    return ok ? 0 : 1;
}

// ----- SQL helpers -----

void printAsciiTable(const std::vector<std::string>& colNames,
                     const std::vector<DataRow>& rows)
{
    if (colNames.empty() || rows.empty()) {
        std::cout << "0 row(s)\n";
        return;
    }

    size_t ncols = std::min(colNames.size(), rows[0].values.size());
    auto colWidth = [&](size_t ci) -> size_t {
        size_t w = colNames[ci].size();
        for (const auto& r : rows) {
            if (ci < r.values.size()) {
                std::string val = std::to_string(r.get(ci));
                w = std::max(w, val.size());
            }
        }
        return w + 2;
    };

    std::vector<size_t> widths;
    for (size_t i = 0; i < ncols; ++i) {
        widths.push_back(colWidth(i));
    }

    auto printSep = [&]() {
        std::cout << "+";
        for (size_t w : widths) {
            for (size_t i = 0; i < w + 2; ++i) std::cout << "-";
            std::cout << "+";
        }
        std::cout << "\n";
    };

    printSep();
    std::cout << "|";
    for (size_t i = 0; i < ncols; ++i) {
        std::cout << " " << colNames[i];
        for (size_t p = colNames[i].size(); p < widths[i] + 1; ++p) std::cout << " ";
        std::cout << "|";
    }
    std::cout << "\n";
    printSep();

    for (const auto& row : rows) {
        std::cout << "|";
        for (size_t i = 0; i < ncols; ++i) {
            std::string val = std::to_string(row.get(i));
            std::cout << " " << val;
            for (size_t p = val.size(); p < widths[i] + 1; ++p) std::cout << " ";
            std::cout << "|";
        }
        std::cout << "\n";
    }
    printSep();

    std::cout << rows.size() << " row(s)\n";
}

int execSql(const std::string& sql, sql::Catalog& catalog) {
    try {
        sql::Lexer lexer(sql);
        auto tokens = lexer.tokenize();
        sql::Parser parser(std::move(tokens));
        auto stmt = parser.parseStatement();

        sql::PlanBuilder builder(&catalog);
        auto result = builder.execute(stmt);

        if (result.plan) {
            std::vector<DataRow> rows;
            result.plan->open();
            while (auto row = result.plan->next()) {
                rows.push_back(std::move(*row));
            }
            result.plan->close();
            printAsciiTable(result.columnNames, rows);
        } else if (!result.message.empty()) {
            std::cout << result.message << "\n";
        }
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
}

int cmdSql(int argc, char** argv) {
    std::string dataDir = "data";
    std::string sql;
    if (argc > 2) sql = argv[2];
    if (argc > 3) dataDir = argv[3];

    sql::Catalog catalog(dataDir);
    return execSql(sql, catalog);
}

int cmdRepl(int argc, char** argv) {
    std::string dataDir = "data";
    if (argc > 2) dataDir = argv[2];

    sql::Catalog catalog(dataDir);

    std::cout << "AqbrDB SQL REPL\n"
              << "Enter SQL; terminate with ;\n"
              << ".tables  .schema <table>  .quit\n\n";

    std::string line;
    std::string buffer;
    while (true) {
        if (buffer.empty()) {
            std::cout << "sql> " << std::flush;
        } else {
            std::cout << "  -> " << std::flush;
        }

        if (!std::getline(std::cin, line)) break;

        if (line == ".quit" || line == ".exit") break;
        if (line == ".tables") {
            auto names = catalog.tableNames();
            if (names.empty()) {
                std::cout << "No tables\n";
            } else {
                for (const auto& n : names) std::cout << n << "\n";
            }
            buffer.clear();
            continue;
        }
        if (line.rfind(".schema", 0) == 0) {
            std::string tname = line.size() > 7 ? line.substr(8) : "";
            if (!tname.empty() && catalog.hasTable(tname)) {
                auto cols = catalog.getColumns(tname);
                std::cout << "CREATE TABLE " << tname << " (";
                for (size_t i = 0; i < cols.size(); ++i) {
                    if (i > 0) std::cout << ", ";
                    std::cout << cols[i].name << " INT";
                }
                std::cout << ")\n";
                if (catalog.hasIndex(tname)) {
                    std::cout << "Index on column 0\n";
                }
            } else {
                std::cout << "Table not found: " << tname << "\n";
            }
            buffer.clear();
            continue;
        }

        buffer += line + " ";

        size_t semi = buffer.find(';');
        if (semi != std::string::npos) {
            std::string sql = buffer.substr(0, semi + 1);
            buffer = buffer.substr(semi + 1);
            execSql(sql, catalog);
        }
    }

    catalog.flushAll();
    return 0;
}

void printUsage() {
    std::cout << "AqbrDB CLI\n"
              << "\nSQL commands:\n"
              << "  aqbrdb_cli sql \"<query>\" [data_dir]   Execute one SQL statement\n"
              << "  aqbrdb_cli repl [data_dir]            Interactive SQL REPL\n"
              << "\nLegacy commands:\n"
              << "  aqbrdb_cli init [data_dir]\n"
              << "  aqbrdb_cli insert <key> <value> [data_dir]\n"
              << "  aqbrdb_cli insert-bulk <n> [data_dir]\n"
              << "  aqbrdb_cli find <key> [data_dir]\n"
              << "  aqbrdb_cli range <start> <end> [data_dir]\n"
              << "  aqbrdb_cli stats [data_dir]\n"
              << "  aqbrdb_cli reopen-check <key> [data_dir]\n";
}

} // anonymous namespace

int main(int argc, char** argv) {
    try {
        if (argc < 2) {
            printUsage();
            return 1;
        }

        std::string command = argv[1];
        if (command == "help" || command == "--help" || command == "-h") {
            printUsage();
            return 0;
        }
        if (command == "sql") return cmdSql(argc, argv);
        if (command == "repl") return cmdRepl(argc, argv);

        // Legacy commands
        Paths paths = pathsFromArgs(argc, argv, 3);
        if (command == "init") return cmdInit(paths);
        if (command == "insert") {
            if (argc < 4) { printUsage(); return 1; }
            return cmdInsert(paths, parseI32(argv[2], "key"), parseI32(argv[3], "value"));
        }
        if (command == "insert-bulk") {
            if (argc < 3) { printUsage(); return 1; }
            return cmdInsertBulk(paths, parseSize(argv[2], "n"));
        }
        if (command == "find") {
            if (argc < 3) { printUsage(); return 1; }
            return cmdFind(paths, parseI32(argv[2], "key"));
        }
        if (command == "range") {
            if (argc < 4) { printUsage(); return 1; }
            return cmdRange(paths, parseI32(argv[2], "start"), parseI32(argv[3], "end"));
        }
        if (command == "stats") return cmdStats(paths);
        if (command == "reopen-check") {
            if (argc < 3) { printUsage(); return 1; }
            return cmdReopenCheck(paths, parseI32(argv[2], "key"));
        }

        std::cerr << "Unknown command: " << command << "\n";
        printUsage();
        return 1;
    } catch (const std::exception& ex) {
        std::cerr << "error: " << ex.what() << "\n";
        return 1;
    }
}
