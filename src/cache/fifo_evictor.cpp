#include "aqbrdb/cache/fifo_evictor.hpp"
#include <algorithm>
#include <utility>

namespace aqbrdb::cache {

FIFOEvictor::FIFOEvictor(size_t capacity) {
    (void)capacity;
}

void FIFOEvictor::pageAccess(core::FrameId frameId) {
    auto it = std::find(m_queue.begin(), m_queue.end(), frameId);
    if (it != m_queue.end()) {
        m_queue.erase(it);
    }
    m_pinned.insert(frameId);
}

core::FrameId FIFOEvictor::chooseVictim() {
    if (m_queue.empty()) return core::kInvalidFrameId;
    core::FrameId victim = m_queue.front();
    m_queue.pop_front();
    m_pinned.erase(victim);
    return victim;
}

void FIFOEvictor::frameAdded(core::FrameId frameId) {
    m_pinned.erase(frameId);
    m_queue.push_back(frameId);
}

void FIFOEvictor::frameRemoved(core::FrameId frameId) {
    auto it = std::find(m_queue.begin(), m_queue.end(), frameId);
    if (it != m_queue.end()) {
        m_queue.erase(it);
    }
    m_pinned.erase(frameId);
}

std::string FIFOEvictor::name() const {
    return "FIFO";
}

} // namespace aqbrdb::cache
