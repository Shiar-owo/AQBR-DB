#include "aqbrdb/cache/page_pool.hpp"
#include "aqbrdb/cache/lru_evictor.hpp"
#include "aqbrdb/exec/disk_table.hpp"
#include "aqbrdb/exec/index_probe.hpp"
#include "aqbrdb/exec/table_walker.hpp"
#include "aqbrdb/tree/btree_index.hpp"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <optional>

using namespace aqbrdb;
using namespace aqbrdb::core;
using namespace aqbrdb::io;
using namespace aqbrdb::cache;
using namespace aqbrdb::tree;
using namespace aqbrdb::exec;

namespace {

std::optional<DataRow> scanFind(DiskBackedTable& table, int32_t key) {
    TableWalker walker(table);
    walker.open();
    while (auto row = walker.next()) {
        if (row->get(0) == key) {
            walker.close();
            return row;
        }
    }
    walker.close();
    return std::nullopt;
}

} // anonymous namespace

int main(int argc, char** argv) {
    size_t rows = argc > 1 ? static_cast<size_t>(std::stoul(argv[1])) : 10000;
    int32_t target = argc > 2 ? std::stoi(argv[2]) : static_cast<int32_t>(rows * 3 / 4);

    std::filesystem::create_directories("data");
    std::filesystem::path tablePath = "data/bench_scan_vs_index_table.db";
    std::filesystem::path indexPath = "data/bench_scan_vs_index_index.db";
    std::filesystem::remove(tablePath);
    std::filesystem::remove(indexPath);

    StorageEngine tableDisk(tablePath.string());
    StorageEngine indexDisk(indexPath.string());
    DiskBackedTable table(&tableDisk);
    PagePool pool(128, &indexDisk, std::make_unique<LRUEvictor>(128));
    BTreeIndex index(&pool);

    for (size_t i = 0; i < rows; ++i) {
        int32_t key = static_cast<int32_t>(i);
        RecordAddr rid = table.insert(DataRow{{key, static_cast<int32_t>(i * 10)}});
        index.insert(key, rid);
    }
    tableDisk.flush();
    pool.flushAll();

    auto scanStart = std::chrono::steady_clock::now();
    auto scanTuple = scanFind(table, target);
    auto scanEnd = std::chrono::steady_clock::now();

    pool.resetMetrics();
    auto indexStart = std::chrono::steady_clock::now();
    IndexProbe probe(index, table, target);
    probe.open();
    auto indexTuple = probe.next();
    probe.close();
    auto indexEnd = std::chrono::steady_clock::now();

    auto scanUs = std::chrono::duration_cast<std::chrono::microseconds>(scanEnd - scanStart).count();
    auto indexUs = std::chrono::duration_cast<std::chrono::microseconds>(indexEnd - indexStart).count();

    std::cout << "benchmark,rows,target,scan_us,index_us,buffer_hits,buffer_misses,hit_rate\n";
    std::cout << "scan_vs_index," << rows << ',' << target << ',' << scanUs << ',' << indexUs << ','
              << pool.cacheHits() << ',' << pool.cacheMisses() << ',' << pool.hitRate() << "\n";

    return (scanTuple && indexTuple && scanTuple->values == indexTuple->values) ? 0 : 1;
}
