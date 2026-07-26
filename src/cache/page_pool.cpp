#include "aqbrdb/cache/page_pool.hpp"
#include <algorithm>
#include <stdexcept>

namespace aqbrdb::cache {

PagePool::PagePool(size_t poolSize, io::StorageEngine* disk)
    : m_poolSize(poolSize)
    , m_disk(disk)
    , m_frames(poolSize)
    , m_evictor(poolSize)
{
}

io::DataPage* PagePool::fetchPage(core::PageId pageId) {
    auto it = m_pageTable.find(pageId);
    if (it != m_pageTable.end()) {
        m_cacheHits++;
        m_evictor.pin(it->second);
        return &m_frames[it->second].page;
    }
    m_cacheMisses++;
    core::FrameId frameId = findFreeFrame();
    if (frameId == core::kInvalidFrameId) {
        frameId = findVictimFrame();
        if (frameId == core::kInvalidFrameId) {
            throw std::runtime_error("PagePool: no free frames");
        }
    }
    auto& slot = m_frames[frameId];
    slot.page = m_disk->readPage(pageId);
    slot.pageId = pageId;
    slot.pinCount = 1;
    slot.isDirty = false;
    m_pageTable[pageId] = frameId;
    m_evictor.pin(frameId);
    return &slot.page;
}

bool PagePool::unpinPage(core::PageId pageId, bool dirty) {
    auto it = m_pageTable.find(pageId);
    if (it == m_pageTable.end()) {
        throw std::runtime_error("PagePool: page not in pool");
    }
    auto& slot = m_frames[it->second];
    if (slot.pinCount > 0) slot.pinCount--;
    if (dirty) slot.isDirty = true;
    if (slot.pinCount == 0) {
        m_evictor.unpin(it->second);
    }
    return true;
}

io::DataPage* PagePool::newPage(core::PageId& outPageId) {
    core::PageId pageId = m_disk->allocatePage();
    core::FrameId frameId = findFreeFrame();
    if (frameId == core::kInvalidFrameId) {
        frameId = findVictimFrame();
        if (frameId == core::kInvalidFrameId) {
            throw std::runtime_error("PagePool: no free frames");
        }
    }
    auto& slot = m_frames[frameId];
    slot.page = io::DataPage(pageId);
    slot.pageId = pageId;
    slot.pinCount = 1;
    slot.isDirty = false;
    m_pageTable[pageId] = frameId;
    m_evictor.pin(frameId);
    outPageId = pageId;
    return &slot.page;
}

bool PagePool::flushPage(core::PageId pageId) {
    auto it = m_pageTable.find(pageId);
    if (it == m_pageTable.end()) return false;
    auto& slot = m_frames[it->second];
    m_disk->writePage(pageId, slot.page);
    slot.isDirty = false;
    return true;
}

void PagePool::flushAll() {
    for (size_t i = 0; i < m_poolSize; ++i) {
        if (m_frames[i].pageId != core::kInvalidPageId && m_frames[i].isDirty) {
            m_disk->writePage(m_frames[i].pageId, m_frames[i].page);
            m_frames[i].isDirty = false;
        }
    }
}

bool PagePool::deletePage(core::PageId pageId) {
    auto it = m_pageTable.find(pageId);
    if (it == m_pageTable.end()) return false;
    auto& slot = m_frames[it->second];
    slot.pageId = core::kInvalidPageId;
    slot.pinCount = 0;
    slot.isDirty = false;
    m_evictor = LRUEvictor(m_poolSize);
    for (auto& [pid, fid] : m_pageTable) {
        if (pid != pageId && m_frames[fid].pinCount == 0) {
            m_evictor.unpin(fid);
        }
    }
    m_pageTable.erase(it);
    return true;
}

core::PageId PagePool::diskPageCount() const {
    return m_disk->pageCount();
}

size_t PagePool::freeFrames() const {
    return m_poolSize - m_pageTable.size();
}

bool PagePool::inPool(core::PageId pageId) const {
    return m_pageTable.find(pageId) != m_pageTable.end();
}

double PagePool::hitRate() const {
    size_t total = m_cacheHits + m_cacheMisses;
    return (total == 0) ? 0.0 : static_cast<double>(m_cacheHits) / total;
}

void PagePool::resetMetrics() {
    m_cacheHits = 0;
    m_cacheMisses = 0;
}

void PagePool::setEvictionPolicy(std::unique_ptr<LRUEvictor> policy) {
    if (policy) {
        m_evictor = std::move(*policy);
    }
}

core::FrameId PagePool::findFreeFrame() const {
    for (core::FrameId i = 0; i < static_cast<core::FrameId>(m_poolSize); ++i) {
        if (m_frames[i].pageId == core::kInvalidPageId) return i;
    }
    return core::kInvalidFrameId;
}

core::FrameId PagePool::findVictimFrame() {
    core::FrameId victim = m_evictor.chooseVictim();
    if (victim == core::kInvalidFrameId) return core::kInvalidFrameId;
    evictFrame(victim);
    return victim;
}

void PagePool::evictFrame(core::FrameId frameId) {
    auto& slot = m_frames[frameId];
    if (slot.pageId == core::kInvalidPageId) return;
    if (slot.isDirty) {
        m_disk->writePage(slot.pageId, slot.page);
    }
    m_pageTable.erase(slot.pageId);
    slot.pageId = core::kInvalidPageId;
    slot.pinCount = 0;
    slot.isDirty = false;
}

} // namespace aqbrdb::cache
