#include <gtest/gtest.h>
#include "aqbrdb/cache/page_pool.hpp"
#include "aqbrdb/cache/lru_evictor.hpp"
#include <filesystem>

using namespace aqbrdb::core;
using namespace aqbrdb::io;
using namespace aqbrdb::cache;

namespace {

std::filesystem::path testPath(const std::string& name) {
    return std::filesystem::temp_directory_path() / name;
}

void cleanup(const std::filesystem::path& path) {
    if (std::filesystem::exists(path)) {
        std::filesystem::remove(path);
    }
}

} // anonymous namespace

TEST(BufferMetricsWeek09Test, CalculaHitRate) {
    auto path = testPath("aqbrdb_buffer_metrics.db");
    cleanup(path);
    StorageEngine disk(path.string());
    PageId pageId = disk.allocatePage();
    PagePool pool(2, &disk, std::make_unique<LRUEvictor>(2));

    pool.fetchPage(pageId);
    pool.unpinPage(pageId, false);
    pool.fetchPage(pageId);
    pool.unpinPage(pageId, false);

    EXPECT_EQ(pool.cacheMisses(), 1u);
    EXPECT_EQ(pool.cacheHits(), 1u);
    EXPECT_DOUBLE_EQ(pool.hitRate(), 0.5);
    cleanup(path);
}

TEST(BufferMetricsWeek09Test, ReiniciaMetricas) {
    auto path = testPath("aqbrdb_buffer_metrics_reset.db");
    cleanup(path);
    StorageEngine disk(path.string());
    PageId pageId = disk.allocatePage();
    PagePool pool(2, &disk, std::make_unique<LRUEvictor>(2));

    pool.fetchPage(pageId);
    pool.unpinPage(pageId, false);
    pool.fetchPage(pageId);
    pool.unpinPage(pageId, false);
    pool.resetMetrics();

    EXPECT_EQ(pool.cacheMisses(), 0u);
    EXPECT_EQ(pool.cacheHits(), 0u);
    EXPECT_DOUBLE_EQ(pool.hitRate(), 0.0);
    cleanup(path);
}
