#include "aqbrdb/io/data_page.hpp"
#include <cstring>

namespace aqbrdb::io {

DataPage::DataPage(core::PageId pid)
    : m_data(core::kPageSize, 0)
{
    header() = PageMeta{};
    header().pageId = pid;
}

DataPage DataPage::fromBytes(const char* raw) {
    DataPage page;
    std::memcpy(page.m_data.data(), raw, core::kPageSize);
    return page;
}

void DataPage::toBytes(char* dest) const {
    std::memcpy(dest, m_data.data(), core::kPageSize);
}

size_t DataPage::freeSpace() const {
    return slotDirStart() - header().freeSpaceEnd;
}

bool DataPage::canFit(core::Offset length) const {
    size_t overhead = header().freeSlotCount > 0 ? 0 : sizeof(SlotDescriptor);
    return freeSpace() >= static_cast<size_t>(length) + overhead;
}

core::SlotId DataPage::insert(const char* data, core::Offset length) {
    if (!canFit(length)) {
        throw std::runtime_error("DataPage: not enough free space");
    }

    auto& hdr = header();
    core::Offset dataOffset = hdr.freeSpaceEnd;
    std::memcpy(m_data.data() + dataOffset, data, length);
    hdr.freeSpaceEnd += length;

    if (hdr.freeSlotCount > 0) {
        SlotDescriptor* dir = reinterpret_cast<SlotDescriptor*>(m_data.data() + core::kPageSize) - hdr.slotCount;
        for (core::SlotId sid = 0; sid < hdr.slotCount; ++sid) {
            core::SlotId idx = hdr.slotCount - 1 - sid;
            if (dir[idx].offset == 0) {
                dir[idx].offset = dataOffset;
                dir[idx].length = length;
                --hdr.freeSlotCount;
                return idx;
            }
        }
    }

    core::SlotId newSid = hdr.slotCount;
    ++hdr.slotCount;
    SlotDescriptor* dir = reinterpret_cast<SlotDescriptor*>(m_data.data() + core::kPageSize) - hdr.slotCount;
    dir[0].offset = dataOffset;
    dir[0].length = length;
    return newSid;
}

const char* DataPage::read(core::SlotId slotId, core::Offset& outLen) const {
    const auto& hdr = header();
    if (slotId >= hdr.slotCount) {
        throw std::runtime_error("DataPage: slot out of range");
    }
    const SlotDescriptor* dir = reinterpret_cast<const SlotDescriptor*>(m_data.data() + core::kPageSize) - hdr.slotCount;
    core::SlotId idx = hdr.slotCount - 1 - slotId;
    const auto& entry = dir[idx];
    if (entry.offset == 0) {
        throw std::runtime_error("DataPage: slot is a tombstone");
    }
    outLen = entry.length;
    return m_data.data() + entry.offset;
}

void DataPage::remove(core::SlotId slotId) {
    auto& hdr = header();
    if (slotId >= hdr.slotCount) {
        throw std::runtime_error("DataPage: slot out of range");
    }
    SlotDescriptor* dir = reinterpret_cast<SlotDescriptor*>(m_data.data() + core::kPageSize) - hdr.slotCount;
    core::SlotId idx = hdr.slotCount - 1 - slotId;
    auto& entry = dir[idx];
    if (entry.offset == 0) {
        throw std::runtime_error("DataPage: slot already removed");
    }
    entry.offset = 0;
    entry.length = 0;
    ++hdr.freeSlotCount;
}

void DataPage::compact() {
    char temp[core::kPageSize];
    std::memset(temp, 0, core::kPageSize);

    auto* newHdr = reinterpret_cast<PageMeta*>(temp);
    auto& oldHdr = header();
    newHdr->pageId = oldHdr.pageId;
    newHdr->freeSpaceEnd = sizeof(PageMeta);
    newHdr->slotCount = 0;
    newHdr->freeSlotCount = 0;

    const SlotDescriptor* oldDir = reinterpret_cast<const SlotDescriptor*>(m_data.data() + core::kPageSize) - oldHdr.slotCount;

    for (core::SlotId i = 0; i < oldHdr.slotCount; ++i) {
        core::SlotId idx = oldHdr.slotCount - 1 - i;
        if (oldDir[idx].offset == 0) continue;

        core::Offset newOffset = newHdr->freeSpaceEnd;
        std::memcpy(temp + newOffset, m_data.data() + oldDir[idx].offset, oldDir[idx].length);
        newHdr->freeSpaceEnd += oldDir[idx].length;

        ++newHdr->slotCount;
        SlotDescriptor* newDir = reinterpret_cast<SlotDescriptor*>(temp + core::kPageSize) - newHdr->slotCount;
        newDir[newHdr->slotCount - 1].offset = newOffset;
        newDir[newHdr->slotCount - 1].length = oldDir[idx].length;
    }

    std::memcpy(m_data.data(), temp, core::kPageSize);
}

size_t DataPage::slotDirStart() const {
    return core::kPageSize - static_cast<size_t>(header().slotCount) * sizeof(SlotDescriptor);
}

} // namespace aqbrdb::io
