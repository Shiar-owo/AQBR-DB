#include "aqbrdb/exec/column_picker.hpp"

namespace aqbrdb::exec {

ColumnPicker::ColumnPicker(std::unique_ptr<QueryStep> child, std::vector<size_t> columns)
    : m_child(std::move(child))
    , m_columns(std::move(columns))
{
}

void ColumnPicker::open() {
    m_child->open();
}

std::optional<DataRow> ColumnPicker::next() {
    auto row = m_child->next();
    if (!row) return std::nullopt;
    DataRow projected;
    projected.values.reserve(m_columns.size());
    for (size_t col : m_columns) {
        projected.values.push_back(row->get(col));
    }
    return projected;
}

void ColumnPicker::close() {
    m_child->close();
}

} // namespace aqbrdb::exec
