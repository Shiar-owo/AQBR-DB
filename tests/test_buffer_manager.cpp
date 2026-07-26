#include <gtest/gtest.h>
#include "aqbrdb/cache/page_pool.hpp"
#include "aqbrdb/cache/lru_evictor.hpp"
#include <filesystem>
#include <string>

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

std::string readString(const DataPage& page, SlotId slotId) {
    Offset len = 0;
    const char* data = page.read(slotId, len);
    return std::string(data, len);
}

} // anonymous namespace

TEST(LRUReplacerTest, VictimEnPoolVacio) {
    LRUEvictor evictor(3);
    EXPECT_FALSE(evictor.hasVictim());
}

TEST(LRUReplacerTest, UnpinYVictim) {
    LRUEvictor evictor(3);
    evictor.frameAdded(0);
    evictor.frameAdded(1);
    evictor.frameAdded(2);
    EXPECT_EQ(evictor.chooseVictim(), 0);
}

TEST(LRUReplacerTest, PinNoEsVictima) {
    LRUEvictor evictor(3);
    evictor.frameAdded(0);
    evictor.frameAdded(1);
    evictor.pageAccess(0);
    EXPECT_EQ(evictor.chooseVictim(), 1);
    EXPECT_FALSE(evictor.hasVictim());
}

TEST(LRUReplacerTest, UnpinActualizaOrden) {
    LRUEvictor evictor(3);
    evictor.frameAdded(0);
    evictor.frameAdded(1);
    evictor.frameAdded(0);
    EXPECT_EQ(evictor.chooseVictim(), 1);
}

TEST(LRUReplacerTest, SizeCorrecto) {
    LRUEvictor evictor(3);
    evictor.frameAdded(0);
    evictor.frameAdded(1);
    evictor.pageAccess(0);
    EXPECT_EQ(evictor.size(), 1u);
}

TEST(BufferManagerTest, NewPageAsignaId) {
    auto path = testPath("aqbrdb_buffer_new.db");
    cleanup(path);
    StorageEngine disk(path.string());
    PagePool pool(2, &disk, std::make_unique<LRUEvictor>(2));
    PageId pageId = kInvalidPageId;
    DataPage* page = pool.newPage(pageId);
    ASSERT_NE(page, nullptr);
    EXPECT_EQ(pageId, 0u);
    EXPECT_EQ(page->pageId(), 0u);
    cleanup(path);
}

TEST(BufferManagerTest, FetchPaginaExistente) {
    auto path = testPath("aqbrdb_buffer_fetch.db");
    cleanup(path);
    StorageEngine disk(path.string());
    PageId pageId = disk.allocatePage();
    PagePool pool(2, &disk, std::make_unique<LRUEvictor>(2));
    DataPage* page = pool.fetchPage(pageId);
    ASSERT_NE(page, nullptr);
    EXPECT_TRUE(pool.inPool(pageId));
    cleanup(path);
}

TEST(BufferManagerTest, EscrituraPersistente) {
    auto path = testPath("aqbrdb_buffer_persist.db");
    cleanup(path);
    StorageEngine disk(path.string());
    PagePool pool(1, &disk, std::make_unique<LRUEvictor>(1));
    PageId pageId = kInvalidPageId;
    DataPage* page = pool.newPage(pageId);
    SlotId slot = page->insert("buffer", 6);
    pool.unpinPage(pageId, true);
    pool.flushPage(pageId);
    StorageEngine reopened(path.string());
    DataPage restored = reopened.readPage(pageId);
    EXPECT_EQ(readString(restored, slot), "buffer");
    cleanup(path);
}

TEST(BufferManagerTest, FramesLibresIniciales) {
    auto path = testPath("aqbrdb_buffer_free.db");
    cleanup(path);
    StorageEngine disk(path.string());
    PagePool pool(3, &disk, std::make_unique<LRUEvictor>(3));
    EXPECT_EQ(pool.freeFrames(), 3u);
    PageId pageId = kInvalidPageId;
    pool.newPage(pageId);
    EXPECT_EQ(pool.freeFrames(), 2u);
    cleanup(path);
}

TEST(BufferManagerTest, MultiplesPaginasEnPool) {
    auto path = testPath("aqbrdb_buffer_many.db");
    cleanup(path);
    StorageEngine disk(path.string());
    PagePool pool(4, &disk, std::make_unique<LRUEvictor>(4));
    for (int i = 0; i < 4; ++i) {
        PageId pageId = kInvalidPageId;
        pool.newPage(pageId);
        EXPECT_TRUE(pool.inPool(pageId));
    }
    EXPECT_EQ(pool.freeFrames(), 0u);
    cleanup(path);
}

TEST(BufferManagerTest, DesalojoLRUPoolLleno) {
    auto path = testPath("aqbrdb_buffer_lru.db");
    cleanup(path);
    StorageEngine disk(path.string());
    PagePool pool(2, &disk, std::make_unique<LRUEvictor>(2));
    PageId first = kInvalidPageId;
    PageId second = kInvalidPageId;
    pool.newPage(first);
    pool.unpinPage(first, true);
    pool.newPage(second);
    pool.unpinPage(second, true);
    PageId third = kInvalidPageId;
    pool.newPage(third);
    EXPECT_FALSE(pool.inPool(first));
    EXPECT_TRUE(pool.inPool(second));
    EXPECT_TRUE(pool.inPool(third));
    cleanup(path);
}

TEST(BufferManagerTest, PoolLlenoSinVictimas) {
    auto path = testPath("aqbrdb_buffer_full.db");
    cleanup(path);
    StorageEngine disk(path.string());
    PagePool pool(1, &disk, std::make_unique<LRUEvictor>(1));
    PageId first = kInvalidPageId;
    pool.newPage(first);
    PageId second = kInvalidPageId;
    EXPECT_THROW(pool.newPage(second), std::runtime_error);
    cleanup(path);
}

TEST(BufferManagerTest, FlushPageNoFalla) {
    auto path = testPath("aqbrdb_buffer_flush_page.db");
    cleanup(path);
    StorageEngine disk(path.string());
    PagePool pool(1, &disk, std::make_unique<LRUEvictor>(1));
    PageId pageId = kInvalidPageId;
    DataPage* page = pool.newPage(pageId);
    page->insert("flush", 5);
    pool.unpinPage(pageId, true);
    EXPECT_TRUE(pool.flushPage(pageId));
    cleanup(path);
}

TEST(BufferManagerTest, FlushAllNoFalla) {
    auto path = testPath("aqbrdb_buffer_flush_all.db");
    cleanup(path);
    StorageEngine disk(path.string());
    PagePool pool(2, &disk, std::make_unique<LRUEvictor>(2));
    PageId first = kInvalidPageId;
    PageId second = kInvalidPageId;
    pool.newPage(first)->insert("uno", 3);
    pool.unpinPage(first, true);
    pool.newPage(second)->insert("dos", 3);
    pool.unpinPage(second, true);
    EXPECT_NO_THROW(pool.flushAll());
    cleanup(path);
}

TEST(BufferManagerTest, DeletePaginaLibera) {
    auto path = testPath("aqbrdb_buffer_delete.db");
    cleanup(path);
    StorageEngine disk(path.string());
    PagePool pool(1, &disk, std::make_unique<LRUEvictor>(1));
    PageId pageId = kInvalidPageId;
    pool.newPage(pageId);
    pool.unpinPage(pageId, false);
    EXPECT_TRUE(pool.deletePage(pageId));
    EXPECT_FALSE(pool.inPool(pageId));
    EXPECT_EQ(pool.freeFrames(), 1u);
    cleanup(path);
}

TEST(BufferManagerTest, UnpinNoEnPoolLanza) {
    auto path = testPath("aqbrdb_buffer_unpin_missing.db");
    cleanup(path);
    StorageEngine disk(path.string());
    PagePool pool(1, &disk, std::make_unique<LRUEvictor>(1));
    EXPECT_THROW(pool.unpinPage(99, false), std::runtime_error);
    cleanup(path);
}
