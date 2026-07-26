#ifndef AQBRDB_CACHE_PAGE_POOL_HPP
#define AQBRDB_CACHE_PAGE_POOL_HPP

#include "aqbrdb/core/types.hpp"
#include "aqbrdb/io/data_page.hpp"
#include "aqbrdb/io/storage_engine.hpp"
#include "aqbrdb/cache/replacement_policy.hpp"
#include <memory>
#include <unordered_map>
#include <vector>

namespace aqbrdb::cache {

struct BufferSlot {
    io::DataPage page;
    core::PageId pageId = core::kInvalidPageId;
    int pinCount = 0;
    bool isDirty = false;
};

class PagePool {
public:
    PagePool(size_t poolSize, io::StorageEngine* disk, std::unique_ptr<ReplacementPolicy> policy);
    ~PagePool() = default;
    PagePool(const PagePool&) = delete;
    PagePool& operator=(const PagePool&) = delete;

    io::DataPage* fetchPage(core::PageId pageId);
    bool unpinPage(core::PageId pageId, bool dirty);
    io::DataPage* newPage(core::PageId& outPageId);
    bool flushPage(core::PageId pageId);
    void flushAll();
    bool deletePage(core::PageId pageId);
    core::PageId diskPageCount() const;
    size_t freeFrames() const;
    bool inPool(core::PageId pageId) const;

    size_t cacheHits() const { return m_cacheHits; }
    size_t cacheMisses() const { return m_cacheMisses; }
    double hitRate() const;
    void resetMetrics();

    void setEvictionPolicy(std::unique_ptr<ReplacementPolicy> policy);

private:
    core::FrameId findFreeFrame() const;
    core::FrameId findVictimFrame();
    void evictFrame(core::FrameId frameId);

    size_t m_poolSize;
    io::StorageEngine* m_disk;
    std::vector<BufferSlot> m_frames;
    std::unordered_map<core::PageId, core::FrameId> m_pageTable;
    std::unique_ptr<ReplacementPolicy> m_policy;
    size_t m_cacheHits = 0;
    size_t m_cacheMisses = 0;
};

} // namespace aqbrdb::cache
#endif
