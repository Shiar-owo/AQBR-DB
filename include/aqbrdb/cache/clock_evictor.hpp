#ifndef AQBRDB_CACHE_CLOCK_EVICTOR_HPP
#define AQBRDB_CACHE_CLOCK_EVICTOR_HPP

#include "aqbrdb/core/types.hpp"
#include "aqbrdb/cache/replacement_policy.hpp"
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace aqbrdb::cache {

class ClockEvictor : public ReplacementPolicy {
public:
    explicit ClockEvictor(size_t capacity);

    void pageAccess(core::FrameId frameId) override;
    core::FrameId chooseVictim() override;
    void frameAdded(core::FrameId frameId) override;
    void frameRemoved(core::FrameId frameId) override;
    std::string name() const override;

private:
    std::vector<core::FrameId> m_buffer;
    std::unordered_map<core::FrameId, bool> m_refBits;
    std::unordered_set<core::FrameId> m_pinned;
    size_t m_hand = 0;
};

} // namespace aqbrdb::cache
#endif
