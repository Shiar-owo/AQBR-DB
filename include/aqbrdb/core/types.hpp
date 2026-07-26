#ifndef AQBRDB_CORE_TYPES_HPP
#define AQBRDB_CORE_TYPES_HPP

#include <cstddef>
#include <cstdint>
#include <limits>

namespace aqbrdb::core {

static constexpr size_t kPageSize = 4096;
static constexpr uint32_t kInvalidPageId = std::numeric_limits<uint32_t>::max();
static constexpr int32_t kInvalidFrameId = -1;

using PageId = uint32_t;
using FrameId = int32_t;
using SlotId = uint16_t;
using Offset = uint16_t;

struct RecordAddr {
    PageId pageId = kInvalidPageId;
    SlotId slotId = 0;

    bool isValid() const { return pageId != kInvalidPageId; }
    bool operator==(const RecordAddr& o) const { return pageId == o.pageId && slotId == o.slotId; }
    bool operator!=(const RecordAddr& o) const { return !(*this == o); }
};

} // namespace aqbrdb::core
#endif
