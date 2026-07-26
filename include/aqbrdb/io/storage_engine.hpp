#ifndef AQBRDB_IO_STORAGE_ENGINE_HPP
#define AQBRDB_IO_STORAGE_ENGINE_HPP

#include "aqbrdb/core/types.hpp"
#include "aqbrdb/io/data_page.hpp"
#include <memory>
#include <string>

namespace aqbrdb::io {

class DiskAccess;

class StorageEngine {
public:
    explicit StorageEngine(const std::string& dbPath);
    ~StorageEngine();
    StorageEngine(const StorageEngine&) = delete;
    StorageEngine& operator=(const StorageEngine&) = delete;

    DataPage readPage(core::PageId pageId) const;
    void writePage(core::PageId pageId, const DataPage& page);
    core::PageId allocatePage();
    void flush();
    core::PageId pageCount() const;

private:
    std::unique_ptr<DiskAccess> m_access;
};

} // namespace aqbrdb::io
#endif
