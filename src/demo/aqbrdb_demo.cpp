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

void loadTableAndIndex(DiskBackedTable& table, BTreeIndex& index, size_t rows) {
    for (size_t i = 0; i < rows; ++i) {
        int32_t key = static_cast<int32_t>((i * 37) % rows);
        RecordAddr rid = table.insert(DataRow{{key, static_cast<int32_t>(i), static_cast<int32_t>(key * 10)}});
        index.insert(key, rid);
    }
}

std::optional<DataRow> sequentialFind(const DiskBackedTable& table, int32_t key) {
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

int main() {
    constexpr size_t rows = 10000;
    constexpr int32_t targetKey = 7777;
    const std::filesystem::path dataDir = "data";
    const std::filesystem::path tablePath = dataDir / "aqbrdb_demo_table.db";
    const std::filesystem::path indexPath = dataDir / "aqbrdb_demo_index.db";
    std::filesystem::create_directories(dataDir);
    std::filesystem::remove(tablePath);
    std::filesystem::remove(indexPath);

    StorageEngine tableDisk(tablePath.string());
    StorageEngine indexDisk(indexPath.string());
    DiskBackedTable table(&tableDisk);
    PagePool pool(128, &indexDisk, std::make_unique<LRUEvictor>(128));
    BTreeIndex index(&pool);
    loadTableAndIndex(table, index, rows);
    tableDisk.flush();
    pool.flushAll();

    auto scanStart = std::chrono::steady_clock::now();
    auto scanRow = sequentialFind(table, targetKey);
    auto scanEnd = std::chrono::steady_clock::now();

    pool.resetMetrics();
    auto indexStart = std::chrono::steady_clock::now();
    IndexProbe indexProbe(index, table, targetKey);
    indexProbe.open();
    auto indexRow = indexProbe.next();
    indexProbe.close();
    auto indexEnd = std::chrono::steady_clock::now();

    IndexProbe rangeProbe(index, table, 100, 109);
    rangeProbe.open();
    size_t rangeCount = 0;
    while (rangeProbe.next()) ++rangeCount;
    rangeProbe.close();

    auto scanUs = std::chrono::duration_cast<std::chrono::microseconds>(scanEnd - scanStart).count();
    auto indexUs = std::chrono::duration_cast<std::chrono::microseconds>(indexEnd - indexStart).count();

    std::cout << "AqbrDB demo final\n";
    std::cout << "Registros cargados: " << rows << "\n";
    std::cout << "Altura B+ Tree: " << index.height() << "\n";
    std::cout << "Busqueda secuencial key=" << targetKey << ": "
              << (scanRow ? "encontrado" : "no encontrado") << " en " << scanUs << " us\n";
    std::cout << "Busqueda por indice key=" << targetKey << ": "
              << (indexRow ? "encontrado" : "no encontrado") << " en " << indexUs << " us\n";
    std::cout << "Buffer hits: " << pool.cacheHits()
              << ", misses: " << pool.cacheMisses()
              << ", hit_rate: " << pool.hitRate() << "\n";
    std::cout << "Range IndexProbe [100,109]: " << rangeCount << " tuplas\n";

    return (scanRow && indexRow && scanRow->values == indexRow->values && rangeCount == 10) ? 0 : 1;
}
