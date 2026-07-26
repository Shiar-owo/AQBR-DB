#ifndef AQBRDB_IO_DISK_ACCESS_HPP
#define AQBRDB_IO_DISK_ACCESS_HPP

#include <cstddef>
#include <cstdint>
#include <string>

namespace aqbrdb::io {

class DiskAccess {
public:
    explicit DiskAccess(const std::string& path);
    ~DiskAccess();
    DiskAccess(const DiskAccess&) = delete;
    DiskAccess& operator=(const DiskAccess&) = delete;

    void writeAt(uint64_t offset, const char* data, size_t size);
    void readAt(uint64_t offset, char* data, size_t size) const;
    void flush();
    uint64_t fileSize() const;

private:
    int m_fd = -1;
    std::string m_path;
};

} // namespace aqbrdb::io
#endif
