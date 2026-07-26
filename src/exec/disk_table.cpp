#include "aqbrdb/exec/disk_table.hpp"
#include <cstring>

namespace aqbrdb::exec {

namespace {
struct RowCodec {
    static void writeU16(std::string& buf, uint16_t val) {
        buf.append(reinterpret_cast<const char*>(&val), sizeof(val));
    }
    static void writeI32(std::string& buf, int32_t val) {
        buf.append(reinterpret_cast<const char*>(&val), sizeof(val));
    }
    static uint16_t readU16(const char*& data) {
        uint16_t val;
        std::memcpy(&val, data, sizeof(val));
        data += sizeof(val);
        return val;
    }
    static int32_t readI32(const char*& data) {
        int32_t val;
        std::memcpy(&val, data, sizeof(val));
        data += sizeof(val);
        return val;
    }
};
} // anonymous namespace

DiskBackedTable::DiskBackedTable(io::StorageEngine* disk)
    : m_disk(disk)
{
}

core::RecordAddr DiskBackedTable::insert(const DataRow& row) {
    std::string raw = serialize(row);
    core::PageId pid = m_disk->pageCount() - 1;
    bool needNewPage = true;
    if (pid != core::kInvalidPageId) {
        io::DataPage page = m_disk->readPage(pid);
        if (page.canFit(static_cast<core::Offset>(raw.size()))) {
            needNewPage = false;
        }
    }
    if (needNewPage) {
        pid = m_disk->allocatePage();
        pid = m_disk->pageCount() - 1;
    }
    io::DataPage page = m_disk->readPage(pid);
    core::SlotId slot = page.insert(raw.data(), static_cast<core::Offset>(raw.size()));
    m_disk->writePage(pid, page);
    return {pid, slot};
}

std::optional<DataRow> DiskBackedTable::read(core::RecordAddr rid) const {
    if (rid.pageId >= m_disk->pageCount()) return std::nullopt;
    io::DataPage page = m_disk->readPage(rid.pageId);
    core::Offset len = 0;
    const char* data = page.read(rid.slotId, len);
    return deserialize(data, len);
}

std::optional<DataRow> DiskBackedTable::next(RowCursor& cursor) const {
    while (cursor.pageId < m_disk->pageCount()) {
        io::DataPage page = m_disk->readPage(cursor.pageId);
        while (cursor.slotId < page.slotCount()) {
            core::SlotId currentSlot = cursor.slotId++;
            core::Offset len = 0;
            try {
                const char* data = page.read(currentSlot, len);
                return deserialize(data, len);
            } catch (...) {
                continue;
            }
        }
        cursor.pageId++;
        cursor.slotId = 0;
    }
    return std::nullopt;
}

core::PageId DiskBackedTable::pageCount() const {
    return m_disk->pageCount();
}

std::string DiskBackedTable::serialize(const DataRow& row) {
    std::string buf;
    RowCodec::writeU16(buf, static_cast<uint16_t>(row.values.size()));
    for (int32_t val : row.values) {
        RowCodec::writeI32(buf, val);
    }
    return buf;
}

DataRow DiskBackedTable::deserialize(const char* data, core::Offset length) {
    DataRow row;
    const char* ptr = data;
    uint16_t cols = RowCodec::readU16(ptr);
    row.values.reserve(cols);
    for (uint16_t i = 0; i < cols; ++i) {
        row.values.push_back(RowCodec::readI32(ptr));
    }
    return row;
}

} // namespace aqbrdb::exec
