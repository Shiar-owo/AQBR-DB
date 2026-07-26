#ifndef AQBRDB_EXEC_QUERY_STEP_HPP
#define AQBRDB_EXEC_QUERY_STEP_HPP

#include "aqbrdb/exec/data_row.hpp"
#include <optional>

namespace aqbrdb::exec {

class QueryStep {
public:
    virtual ~QueryStep() = default;
    virtual void open() = 0;
    virtual std::optional<DataRow> next() = 0;
    virtual void close() = 0;
};

} // namespace aqbrdb::exec
#endif
