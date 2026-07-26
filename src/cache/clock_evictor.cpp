#include "aqbrdb/cache/clock_evictor.hpp"
#include <algorithm>
#include <utility>

namespace aqbrdb::cache {

ClockEvictor::ClockEvictor(size_t capacity) {
    (void)capacity;
}

void ClockEvictor::pageAccess(core::FrameId frameId) {
    m_refBits[frameId] = true;
    m_pinned.insert(frameId);
}

core::FrameId ClockEvictor::chooseVictim() {
    size_t checked = 0;
    while (checked < m_buffer.size()) {
        if (m_hand >= m_buffer.size()) {
            m_hand = 0;
        }
        core::FrameId fid = m_buffer[m_hand];
        if (m_pinned.find(fid) != m_pinned.end()) {
            m_hand++;
            checked++;
            continue;
        }
        if (m_refBits[fid]) {
            m_refBits[fid] = false;
            m_hand++;
        } else {
            m_buffer.erase(m_buffer.begin() + static_cast<ptrdiff_t>(m_hand));
            m_refBits.erase(fid);
            m_pinned.erase(fid);
            return fid;
        }
        checked++;
    }
    return core::kInvalidFrameId;
}

void ClockEvictor::frameAdded(core::FrameId frameId) {
    m_pinned.erase(frameId);
    if (std::find(m_buffer.begin(), m_buffer.end(), frameId) == m_buffer.end()) {
        m_buffer.push_back(frameId);
        m_refBits[frameId] = false;
    }
}

void ClockEvictor::frameRemoved(core::FrameId frameId) {
    auto it = std::find(m_buffer.begin(), m_buffer.end(), frameId);
    if (it != m_buffer.end()) {
        size_t idx = static_cast<size_t>(it - m_buffer.begin());
        m_buffer.erase(it);
        if (idx < m_hand && m_hand > 0) {
            m_hand--;
        }
        if (m_hand >= m_buffer.size() && !m_buffer.empty()) {
            m_hand = 0;
        }
    }
    m_refBits.erase(frameId);
    m_pinned.erase(frameId);
}

std::string ClockEvictor::name() const {
    return "CLOCK";
}

} // namespace aqbrdb::cache
