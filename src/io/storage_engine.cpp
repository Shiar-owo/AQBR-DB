#include "aqbrdb/io/storage_engine.hpp"
#include "aqbrdb/io/disk_access.hpp"

namespace aqbrdb::io {

StorageEngine::StorageEngine(const std::string& dbPath)
    : m_access(std::make_unique<DiskAccess>(dbPath))
{
}

StorageEngine::~StorageEngine() = default;

DataPage StorageEngine::readPage(core::PageId pageId) const {
    if (pageId >= pageCount()) {
        throw std::runtime_error("StorageEngine: invalid page id");
    }
    char buffer[core::kPageSize];
    m_access->readAt(static_cast<uint64_t>(pageId) * core::kPageSize, buffer, core::kPageSize);
    return DataPage::fromBytes(buffer);
}

void StorageEngine::writePage(core::PageId pageId, const DataPage& page) {
    char buffer[core::kPageSize];
    page.toBytes(buffer);
    m_access->writeAt(static_cast<uint64_t>(pageId) * core::kPageSize, buffer, core::kPageSize);
}

core::PageId StorageEngine::allocatePage() {
    core::PageId newId = pageCount();
    DataPage page(newId);
    char buffer[core::kPageSize];
    page.toBytes(buffer);
    m_access->writeAt(static_cast<uint64_t>(newId) * core::kPageSize, buffer, core::kPageSize);
    return newId;
}

void StorageEngine::flush() {
    m_access->flush();
}

core::PageId StorageEngine::pageCount() const {
    uint64_t size = m_access->fileSize();
    return static_cast<core::PageId>(size / core::kPageSize);
}

} // namespace aqbrdb::io
