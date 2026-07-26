#include <gtest/gtest.h>
#include "aqbrdb/exec/join_matcher.hpp"
#include "aqbrdb/exec/table_walker.hpp"
#include <memory>

using namespace aqbrdb::exec;

namespace {

std::vector<DataRow> collect(QueryStep& op) {
    std::vector<DataRow> rows;
    op.open();
    while (auto tuple = op.next()) {
        rows.push_back(*tuple);
    }
    op.close();
    return rows;
}

} // namespace

TEST(QueryWeek12Test, NestedLoopJoin) {
    RowCollection employees {
        DataRow {{ 1, 10 }},
        DataRow {{ 2, 20 }},
        DataRow {{ 3, 10 }}
    };
    RowCollection departments {
        DataRow {{ 10, 1000 }},
        DataRow {{ 30, 3000 }}
    };

    auto left = std::make_unique<TableWalker>(employees);
    auto right = std::make_unique<TableWalker>(departments);
    JoinMatcher join(std::move(left), std::move(right), [](const DataRow& l, const DataRow& r) {
        return l.get(1) == r.get(0);
    });

    auto rows = collect(join);

    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(rows[0].values, std::vector<int32_t>({ 1, 10, 10, 1000 }));
    EXPECT_EQ(rows[1].values, std::vector<int32_t>({ 3, 10, 10, 1000 }));
}
