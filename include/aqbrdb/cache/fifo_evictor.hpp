#ifndef AQBRDB_CACHE_FIFO_EVICTOR_HPP
#define AQBRDB_CACHE_FIFO_EVICTOR_HPP

#include "aqbrdb/core/types.hpp"
#include "aqbrdb/cache/replacement_policy.hpp"
#include <deque>
#include <string>
#include <unordered_set>

namespace aqbrdb::cache {

class FIFOEvictor : public ReplacementPolicy {
public:
    explicit FIFOEvictor(size_t capacity);

    void pageAccess(core::FrameId frameId) override;
    core::FrameId chooseVictim() override;
    void frameAdded(core::FrameId frameId) override;
    void frameRemoved(core::FrameId frameId) override;
    std::string name() const override;

private:
    std::deque<core::FrameId> m_queue;
    std::unordered_set<core::FrameId> m_pinned;
};

} // namespace aqbrdb::cache
#endif
