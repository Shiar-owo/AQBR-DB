#ifndef AQBRDB_IO_DATA_PAGE_HPP
#define AQBRDB_IO_DATA_PAGE_HPP

#include "aqbrdb/core/types.hpp"
#include <cstring>
#include <stdexcept>
#include <vector>

namespace aqbrdb::io {

#pragma pack(push, 1)
struct PageMeta {
    core::PageId pageId = core::kInvalidPageId;
    core::Offset freeSpaceEnd = sizeof(PageMeta);
    core::SlotId slotCount = 0;
    core::SlotId freeSlotCount = 0;
    uint8_t _pad[6] = {0};
};
static_assert(sizeof(PageMeta) == 16, "PageMeta must be 16 bytes");

struct SlotDescriptor {
    core::Offset offset = 0;
    core::Offset length = 0;
};
static_assert(sizeof(SlotDescriptor) == 4, "SlotDescriptor must be 4 bytes");
#pragma pack(pop)

class DataPage {
public:
    explicit DataPage(core::PageId pid = core::kInvalidPageId);
    static DataPage fromBytes(const char* raw);

    void toBytes(char* dest) const;
    core::SlotId insert(const char* data, core::Offset length);
    const char* read(core::SlotId slotId, core::Offset& outLen) const;
    void remove(core::SlotId slotId);
    size_t freeSpace() const;
    bool canFit(core::Offset length) const;
    void compact();

    core::PageId pageId() const { return header().pageId; }
    core::SlotId slotCount() const { return header().slotCount; }
    char* rawData() { return m_data.data(); }
    const char* rawData() const { return m_data.data(); }

private:
    std::vector<char> m_data;

    PageMeta& header() { return *reinterpret_cast<PageMeta*>(m_data.data()); }
    const PageMeta& header() const { return *reinterpret_cast<const PageMeta*>(m_data.data()); }
    SlotDescriptor* slotDir() { return reinterpret_cast<SlotDescriptor*>(m_data.data() + slotDirStart()); }
    const SlotDescriptor* slotDir() const { return reinterpret_cast<const SlotDescriptor*>(m_data.data() + slotDirStart()); }
    size_t slotDirStart() const;
};

} // namespace aqbrdb::io
#endif
