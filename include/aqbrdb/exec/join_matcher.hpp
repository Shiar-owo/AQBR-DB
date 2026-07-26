#ifndef AQBRDB_EXEC_JOIN_MATCHER_HPP
#define AQBRDB_EXEC_JOIN_MATCHER_HPP

#include "aqbrdb/exec/query_step.hpp"
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace aqbrdb::exec {

class JoinMatcher : public QueryStep {
public:
    JoinMatcher(std::unique_ptr<QueryStep> left, std::unique_ptr<QueryStep> right,
                std::function<bool(const DataRow&, const DataRow&)> predicate);

    void open() override;
    std::optional<DataRow> next() override;
    void close() override;

private:
    std::unique_ptr<QueryStep> m_left;
    std::unique_ptr<QueryStep> m_right;
    std::function<bool(const DataRow&, const DataRow&)> m_predicate;
    std::vector<DataRow> m_rightRows;
    std::optional<DataRow> m_currentLeft;
    size_t m_rightIndex = 0;
};

} // namespace aqbrdb::exec
#endif
