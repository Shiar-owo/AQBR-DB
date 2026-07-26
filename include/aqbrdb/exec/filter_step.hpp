#ifndef AQBRDB_EXEC_FILTER_STEP_HPP
#define AQBRDB_EXEC_FILTER_STEP_HPP

#include "aqbrdb/exec/query_step.hpp"
#include <functional>
#include <memory>

namespace aqbrdb::exec {

class FilterStep : public QueryStep {
public:
    FilterStep(std::unique_ptr<QueryStep> child, std::function<bool(const DataRow&)> predicate);

    void open() override;
    std::optional<DataRow> next() override;
    void close() override;

private:
    std::unique_ptr<QueryStep> m_child;
    std::function<bool(const DataRow&)> m_predicate;
};

} // namespace aqbrdb::exec
#endif
