#ifndef AQBRDB_EXEC_DISK_SORTER_HPP
#define AQBRDB_EXEC_DISK_SORTER_HPP

#include "aqbrdb/exec/data_row.hpp"
#include <filesystem>

namespace aqbrdb::exec {

class DiskSorter {
public:
    static RowCollection sort(const RowCollection& input, size_t keyColumn, size_t memoryLimitRows);
    static RowCollection sort(const RowCollection& input, size_t keyColumn,
                              size_t memoryLimitRows, const std::filesystem::path& tempDir);

private:
    DiskSorter() = default;
};

} // namespace aqbrdb::exec
#endif
