#include "aqbrdb/cache/lru_evictor.hpp"
#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

namespace aqbrdb::cache {

LRUEvictor::LRUEvictor(size_t capacity)
    : m_capacity(capacity)
{
}

void LRUEvictor::pageAccess(core::FrameId frameId) {
    m_timestamps.erase(frameId);
    m_pinned.insert(frameId);
}

core::FrameId LRUEvictor::chooseVictim() {
    core::FrameId victim = core::kInvalidFrameId;
    uint64_t minTime = std::numeric_limits<uint64_t>::max();
    for (const auto& entry : m_timestamps) {
        if (m_pinned.find(entry.first) == m_pinned.end() && entry.second < minTime) {
            minTime = entry.second;
            victim = entry.first;
        }
    }
    if (victim != core::kInvalidFrameId) {
        m_timestamps.erase(victim);
    }
    return victim;
}

void LRUEvictor::frameAdded(core::FrameId frameId) {
    m_pinned.erase(frameId);
    m_timestamps[frameId] = m_clock++;
}

void LRUEvictor::frameRemoved(core::FrameId frameId) {
    m_timestamps.erase(frameId);
    m_pinned.erase(frameId);
}

std::string LRUEvictor::name() const {
    return "LRU";
}

bool LRUEvictor::hasVictim() const {
    for (const auto& entry : m_timestamps) {
        if (m_pinned.find(entry.first) == m_pinned.end()) {
            return true;
        }
    }
    return false;
}

size_t LRUEvictor::size() const {
    return m_timestamps.size();
}

bool LRUEvictor::contains(core::FrameId id) const {
    return m_timestamps.find(id) != m_timestamps.end() || m_pinned.find(id) != m_pinned.end();
}

} // namespace aqbrdb::cache
