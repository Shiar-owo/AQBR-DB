#include "aqbrdb/io/disk_access.hpp"
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <stdexcept>
#include <sys/stat.h>
#include <unistd.h>

namespace aqbrdb::io {

DiskAccess::DiskAccess(const std::string& path)
    : m_path(path)
{
    m_fd = ::open(path.c_str(), O_RDWR | O_CREAT, 0666);
    if (m_fd < 0) {
        throw std::runtime_error("DiskAccess: cannot open " + path + ": " + std::strerror(errno));
    }
}

DiskAccess::~DiskAccess() {
    if (m_fd >= 0) {
        ::close(m_fd);
    }
}

void DiskAccess::writeAt(uint64_t offset, const char* data, size_t size) {
    ssize_t written = ::pwrite(m_fd, data, size, static_cast<off_t>(offset));
    if (written < 0 || static_cast<size_t>(written) != size) {
        throw std::runtime_error("DiskAccess: write failed at " + m_path + ": " + std::strerror(errno));
    }
}

void DiskAccess::readAt(uint64_t offset, char* data, size_t size) const {
    ssize_t readBytes = ::pread(m_fd, data, size, static_cast<off_t>(offset));
    if (readBytes < 0 || static_cast<size_t>(readBytes) != size) {
        throw std::runtime_error("DiskAccess: read failed at " + m_path + ": " + std::strerror(errno));
    }
}

void DiskAccess::flush() {
    if (::fsync(m_fd) < 0) {
        throw std::runtime_error("DiskAccess: fsync failed at " + m_path + ": " + std::strerror(errno));
    }
}

uint64_t DiskAccess::fileSize() const {
    struct stat st;
    if (::fstat(m_fd, &st) < 0) {
        throw std::runtime_error("DiskAccess: fstat failed at " + m_path + ": " + std::strerror(errno));
    }
    return static_cast<uint64_t>(st.st_size);
}

} // namespace aqbrdb::io
