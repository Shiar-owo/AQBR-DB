#include "aqbrdb/cache/page_pool.hpp"
#include "aqbrdb/cache/lru_evictor.hpp"
#include "aqbrdb/exec/disk_table.hpp"
#include "aqbrdb/exec/index_probe.hpp"
#include "aqbrdb/tree/btree_index.hpp"
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>

using namespace aqbrdb;
using namespace aqbrdb::core;
using namespace aqbrdb::io;
using namespace aqbrdb::cache;
using namespace aqbrdb::tree;
using namespace aqbrdb::exec;

namespace {

struct Paths {
    std::filesystem::path dir { "data" };
    std::filesystem::path tablePath() const { return dir / "aqbrdb_cli_table.db"; }
    std::filesystem::path indexPath() const { return dir / "aqbrdb_cli_index.db"; }
};

Paths pathsFromArgs(int argc, char** argv, int index) {
    Paths paths;
    if (argc > index) {
        paths.dir = argv[index];
    }
    return paths;
}

int32_t parseI32(const char* text, const std::string& name) {
    try {
        size_t consumed = 0;
        int value = std::stoi(text, &consumed);
        if (text[consumed] != '\0') {
            throw std::invalid_argument("trailing");
        }
        return static_cast<int32_t>(value);
    } catch (const std::exception&) {
        throw std::runtime_error("argumento invalido para " + name + ": " + text);
    }
}

size_t parseSize(const char* text, const std::string& name) {
    try {
        size_t consumed = 0;
        unsigned long value = std::stoul(text, &consumed);
        if (text[consumed] != '\0') {
            throw std::invalid_argument("trailing");
        }
        return static_cast<size_t>(value);
    } catch (const std::exception&) {
        throw std::runtime_error("argumento invalido para " + name + ": " + text);
    }
}

void printUsage() {
    std::cout << "AqbrDB CLI\n"
              << "Demo de Storage + Buffer + B+ Tree persistente\n\n"
              << "Uso:\n"
              << "  aqbrdb_cli init [data_dir]\n"
              << "  aqbrdb_cli insert <key> <value> [data_dir]\n"
              << "  aqbrdb_cli insert-bulk <n> [data_dir]\n"
              << "  aqbrdb_cli find <key> [data_dir]\n"
              << "  aqbrdb_cli range <start> <end> [data_dir]\n"
              << "  aqbrdb_cli stats [data_dir]\n"
              << "  aqbrdb_cli reopen-check <key> [data_dir]\n\n"
              << "Por defecto usa data/aqbrdb_cli_table.db y data/aqbrdb_cli_index.db.\n";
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

    std::cout << "Inicializado AqbrDB CLI\n"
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
        if (first.has_value()) {
            firstRow = table.read(*first);
        }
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
        if (second.has_value()) {
            secondRow = table.read(*second);
        }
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
        if (command == "init") {
            return cmdInit(pathsFromArgs(argc, argv, 2));
        }
        if (command == "insert") {
            if (argc < 4) { printUsage(); return 1; }
            return cmdInsert(pathsFromArgs(argc, argv, 4), parseI32(argv[2], "key"), parseI32(argv[3], "value"));
        }
        if (command == "insert-bulk") {
            if (argc < 3) { printUsage(); return 1; }
            return cmdInsertBulk(pathsFromArgs(argc, argv, 3), parseSize(argv[2], "n"));
        }
        if (command == "find") {
            if (argc < 3) { printUsage(); return 1; }
            return cmdFind(pathsFromArgs(argc, argv, 3), parseI32(argv[2], "key"));
        }
        if (command == "range") {
            if (argc < 4) { printUsage(); return 1; }
            return cmdRange(pathsFromArgs(argc, argv, 4), parseI32(argv[2], "start"), parseI32(argv[3], "end"));
        }
        if (command == "stats") {
            return cmdStats(pathsFromArgs(argc, argv, 2));
        }
        if (command == "reopen-check") {
            if (argc < 3) { printUsage(); return 1; }
            return cmdReopenCheck(pathsFromArgs(argc, argv, 3), parseI32(argv[2], "key"));
        }

        std::cerr << "Comando desconocido: " << command << "\n";
        printUsage();
        return 1;
    } catch (const std::exception& ex) {
        std::cerr << "error: " << ex.what() << "\n";
        return 1;
    }
}
