#ifndef AQBRDB_CACHE_LRU_EVICTOR_HPP
#define AQBRDB_CACHE_LRU_EVICTOR_HPP

#include "aqbrdb/core/types.hpp"
#include "aqbrdb/cache/replacement_policy.hpp"
#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace aqbrdb::cache {

class LRUEvictor : public ReplacementPolicy {
public:
    explicit LRUEvictor(size_t capacity);

    void pageAccess(core::FrameId frameId) override;
    core::FrameId chooseVictim() override;
    void frameAdded(core::FrameId frameId) override;
    void frameRemoved(core::FrameId frameId) override;
    std::string name() const override;

    bool hasVictim() const;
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
