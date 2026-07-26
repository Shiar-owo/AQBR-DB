#include <gtest/gtest.h>
#include "aqbrdb/cache/page_pool.hpp"
#include "aqbrdb/cache/lru_evictor.hpp"
#include "aqbrdb/tree/btree_index.hpp"
#include <filesystem>

using namespace aqbrdb::core;
using namespace aqbrdb::io;
using namespace aqbrdb::cache;
using namespace aqbrdb::tree;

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

TEST(BPlusTreeWeek07Test, InsertaYBuscaClaveEnHojaRaiz) {
    auto path = testPath("aqbrdb_btree_search.db");
    cleanup(path);
    StorageEngine disk(path.string());
    PagePool pool(4, &disk, std::make_unique<LRUEvictor>(4));
    BTreeIndex tree(&pool);

    tree.insert(10, RecordAddr{1, 2});
    tree.insert(4, RecordAddr{3, 1});

    auto found = tree.search(10);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found->pageId, 1u);
    EXPECT_EQ(found->slotId, 2u);
    EXPECT_FALSE(tree.search(99).has_value());
    cleanup(path);
}

TEST(BPlusTreeWeek07Test, ActualizaRidCuandoLaClaveExiste) {
    auto path = testPath("aqbrdb_btree_update.db");
    cleanup(path);
    StorageEngine disk(path.string());
    PagePool pool(4, &disk, std::make_unique<LRUEvictor>(4));
    BTreeIndex tree(&pool);

    tree.insert(7, RecordAddr{1, 1});
    tree.insert(7, RecordAddr{2, 5});

    auto found = tree.search(7);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found->pageId, 2u);
    EXPECT_EQ(found->slotId, 5u);
    cleanup(path);
}

TEST(BPlusTreeWeek08Test, SplitDeHojaYRango) {
    auto path = testPath("aqbrdb_btree_range.db");
    cleanup(path);
    StorageEngine disk(path.string());
    PagePool pool(16, &disk, std::make_unique<LRUEvictor>(16));
    BTreeIndex tree(&pool);

    for (int i = 0; i < 50; ++i) {
        tree.insert(i, RecordAddr{static_cast<PageId>(i + 100), static_cast<SlotId>(i)});
    }

    auto found = tree.search(42);
    auto range = tree.rangeScan(10, 19);

    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found->pageId, 142u);
    ASSERT_EQ(range.size(), 10u);
    EXPECT_EQ(range.front().pageId, 110u);
    EXPECT_EQ(range.back().pageId, 119u);
    EXPECT_GE(tree.height(), 2u);
    cleanup(path);
}

TEST(BPlusTreeWeek10Test, RangoInvertidoRetornaVacio) {
    auto path = testPath("aqbrdb_btree_empty_range.db");
    cleanup(path);
    StorageEngine disk(path.string());
    PagePool pool(8, &disk, std::make_unique<LRUEvictor>(8));
    BTreeIndex tree(&pool);

    for (int i = 0; i < 10; ++i) {
        tree.insert(i, RecordAddr{static_cast<PageId>(i), 0});
    }

    auto range = tree.rangeScan(8, 3);
    EXPECT_TRUE(range.empty());
    EXPECT_FALSE(tree.search(99).has_value());
    cleanup(path);
}

TEST(BPlusTreeFinalTest, SplitInternoAlturaMayorADosYPersistencia) {
    auto path = testPath("aqbrdb_btree_persistent.db");
    cleanup(path);

    {
        StorageEngine disk(path.string());
        PagePool pool(32, &disk, std::make_unique<LRUEvictor>(32));
        BTreeIndex tree(&pool);

        for (int i = 0; i < 3000; ++i) {
            tree.insert(i, RecordAddr{static_cast<PageId>(i + 5000), static_cast<SlotId>(i % 100)});
        }

        EXPECT_GT(tree.height(), 2u);
        pool.flushAll();
    }

    {
        StorageEngine disk(path.string());
        PagePool pool(16, &disk, std::make_unique<LRUEvictor>(16));
        BTreeIndex reopened(&pool);

        EXPECT_GT(reopened.height(), 2u);
        auto found = reopened.search(2048);
        ASSERT_TRUE(found.has_value());
        EXPECT_EQ(found->pageId, 7048u);
        EXPECT_EQ(found->slotId, 48u);

        auto range = reopened.rangeScan(2990, 2999);
        ASSERT_EQ(range.size(), 10u);
        EXPECT_EQ(range.front().pageId, 7990u);
        EXPECT_EQ(range.back().pageId, 7999u);
    }

    cleanup(path);
}
