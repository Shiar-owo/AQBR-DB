#ifndef AQBRDB_EXEC_COLUMN_PICKER_HPP
#define AQBRDB_EXEC_COLUMN_PICKER_HPP

#include "aqbrdb/exec/query_step.hpp"
#include <memory>
#include <vector>

namespace aqbrdb::exec {

class ColumnPicker : public QueryStep {
public:
    ColumnPicker(std::unique_ptr<QueryStep> child, std::vector<size_t> columns);

    void open() override;
    std::optional<DataRow> next() override;
    void close() override;

private:
    std::unique_ptr<QueryStep> m_child;
    std::vector<size_t> m_columns;
};

} // namespace aqbrdb::exec
#endif
