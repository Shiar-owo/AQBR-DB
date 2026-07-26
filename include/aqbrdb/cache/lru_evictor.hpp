#ifndef AQBRDB_CACHE_LRU_EVICTOR_HPP
#define AQBRDB_CACHE_LRU_EVICTOR_HPP

#include "aqbrdb/core/types.hpp"
#include <cstdint>
#include <unordered_map>
#include <unordered_set>

namespace aqbrdb::cache {

class LRUEvictor {
public:
    explicit LRUEvictor(size_t capacity);
    void pin(core::FrameId id);
    void unpin(core::FrameId id);
    bool hasVictim() const;
    core::FrameId chooseVictim();
    size_t size() const;
    bool contains(core::FrameId id) const;

private:
    size_t m_capacity;
    uint64_t m_clock = 0;
    std::unordered_map<core::FrameId, uint64_t> m_timestamps;
    std::unordered_set<core::FrameId> m_pinned;
};

} // namespace aqbrdb::cache
#endif
