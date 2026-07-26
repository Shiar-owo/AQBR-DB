#include "aqbrdb/exec/filter_step.hpp"

namespace aqbrdb::exec {

FilterStep::FilterStep(std::unique_ptr<QueryStep> child, std::function<bool(const DataRow&)> predicate)
    : m_child(std::move(child))
    , m_predicate(std::move(predicate))
{
}

void FilterStep::open() {
    m_child->open();
}

std::optional<DataRow> FilterStep::next() {
    while (auto row = m_child->next()) {
        if (m_predicate(*row)) {
            return row;
        }
    }
    return std::nullopt;
}

void FilterStep::close() {
    m_child->close();
}

} // namespace aqbrdb::exec
