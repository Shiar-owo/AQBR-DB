#ifndef AQBRDB_EXEC_DATA_ROW_HPP
#define AQBRDB_EXEC_DATA_ROW_HPP

#include <cstddef>
#include <cstdint>
#include <vector>

namespace aqbrdb::exec {

struct DataRow {
    std::vector<int32_t> values;
    int32_t get(size_t index) const { return values[index]; }
    size_t size() const { return values.size(); }
};

using RowCollection = std::vector<DataRow>;

} // namespace aqbrdb::exec
#endif
