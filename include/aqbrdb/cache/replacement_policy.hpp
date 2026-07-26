#ifndef AQBRDB_CACHE_REPLACEMENT_POLICY_HPP
#define AQBRDB_CACHE_REPLACEMENT_POLICY_HPP

#include "aqbrdb/core/types.hpp"
#include <string>

namespace aqbrdb::cache {

class ReplacementPolicy {
public:
    virtual ~ReplacementPolicy() = default;

    virtual void pageAccess(core::FrameId frameId) = 0;
    virtual core::FrameId chooseVictim() = 0;
    virtual void frameAdded(core::FrameId frameId) = 0;
    virtual void frameRemoved(core::FrameId frameId) = 0;
    virtual std::string name() const = 0;
};

} // namespace aqbrdb::cache
#endif
