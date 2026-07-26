#include "aqbrdb/exec/join_matcher.hpp"

namespace aqbrdb::exec {

JoinMatcher::JoinMatcher(std::unique_ptr<QueryStep> left, std::unique_ptr<QueryStep> right,
                         std::function<bool(const DataRow&, const DataRow&)> predicate)
    : m_left(std::move(left))
    , m_right(std::move(right))
    , m_predicate(std::move(predicate))
{
}

void JoinMatcher::open() {
    m_left->open();
    m_rightRows.clear();
    m_right->open();
    while (auto row = m_right->next()) {
        m_rightRows.push_back(*row);
    }
    m_right->close();
    m_currentLeft = m_left->next();
    m_rightIndex = 0;
}

std::optional<DataRow> JoinMatcher::next() {
    while (m_currentLeft.has_value()) {
        while (m_rightIndex < m_rightRows.size()) {
            const auto& rightRow = m_rightRows[m_rightIndex++];
            if (m_predicate(*m_currentLeft, rightRow)) {
                DataRow joined;
                joined.values.reserve(m_currentLeft->values.size() + rightRow.values.size());
                joined.values.insert(joined.values.end(),
                                     m_currentLeft->values.begin(), m_currentLeft->values.end());
                joined.values.insert(joined.values.end(),
                                     rightRow.values.begin(), rightRow.values.end());
                return joined;
            }
        }
        m_currentLeft = m_left->next();
        m_rightIndex = 0;
    }
    return std::nullopt;
}

void JoinMatcher::close() {
    m_left->close();
    m_rightRows.clear();
}

} // namespace aqbrdb::exec
