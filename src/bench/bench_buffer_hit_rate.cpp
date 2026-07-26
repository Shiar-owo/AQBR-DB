#include "aqbrdb/cache/page_pool.hpp"
#include "aqbrdb/cache/lru_evictor.hpp"
#include "aqbrdb/io/storage_engine.hpp"
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <vector>

using namespace aqbrdb::core;
using namespace aqbrdb::io;
using namespace aqbrdb::cache;

int main(int argc, char** argv) {
    size_t pages = argc > 1 ? static_cast<size_t>(std::stoul(argv[1])) : 256;
    std::vector<size_t> poolSizes { 4, 16, 64 };
    if (std::find(poolSizes.begin(), poolSizes.end(), pages) == poolSizes.end()) {
        poolSizes.push_back(pages);
    }

    std::filesystem::create_directories("data");
    std::filesystem::path dbPath = "data/bench_buffer_hit_rate.db";
    std::filesystem::remove(dbPath);

    {
        StorageEngine disk(dbPath.string());
        for (size_t i = 0; i < pages; ++i) {
            PageId pageId = disk.allocatePage();
            DataPage page = disk.readPage(pageId);
            int32_t value = static_cast<int32_t>(i);
            page.insert(reinterpret_cast<const char*>(&value), sizeof(value));
            disk.writePage(pageId, page);
        }
        disk.flush();
    }

    std::cout << "benchmark,pool_size,pages,hits,misses,hit_rate\n";
    for (size_t poolSize : poolSizes) {
        StorageEngine disk(dbPath.string());
        PagePool pool(poolSize, &disk, std::make_unique<LRUEvictor>(poolSize));

        for (int pass = 0; pass < 2; ++pass) {
            for (PageId pageId = 0; pageId < pages; ++pageId) {
                DataPage* page = pool.fetchPage(pageId);
                (void)page;
                pool.unpinPage(pageId, false);
            }
        }

        std::cout << "buffer_hit_rate," << poolSize << ',' << pages << ','
                  << pool.cacheHits() << ',' << pool.cacheMisses() << ',' << pool.hitRate() << "\n";
    }

    return 0;
}
