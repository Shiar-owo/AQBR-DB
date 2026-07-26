#include <gtest/gtest.h>
#include "aqbrdb/exec/column_picker.hpp"
#include "aqbrdb/exec/filter_step.hpp"
#include "aqbrdb/exec/table_walker.hpp"
#include "aqbrdb/exec/disk_table.hpp"
#include "aqbrdb/io/storage_engine.hpp"
#include <filesystem>
#include <memory>

using namespace aqbrdb::exec;
using namespace aqbrdb::io;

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

TEST(QueryWeek11Test, SelectionProjectionVolcano) {
    RowCollection table {
        DataRow {{ 1, 10, 100 }},
        DataRow {{ 2, 20, 200 }},
        DataRow {{ 3, 30, 300 }}
    };

    auto scan = std::make_unique<TableWalker>(table);
    auto select = std::make_unique<FilterStep>(std::move(scan), [](const DataRow& row) {
        return row.get(1) >= 20;
    });
    ColumnPicker project(std::move(select), { 0, 2 });

    auto rows = collect(project);

    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(rows[0].values, std::vector<int32_t>({ 2, 200 }));
    EXPECT_EQ(rows[1].values, std::vector<int32_t>({ 3, 300 }));
}

TEST(QueryWeek11Test, SeqScanLeeDesdePaginasPersistentes) {
    auto path = std::filesystem::temp_directory_path() / "aqbrdb_seqscan_persistent.db";
    if (std::filesystem::exists(path)) {
        std::filesystem::remove(path);
    }

    StorageEngine disk(path.string());
    DiskBackedTable table(&disk);
    table.insert(DataRow {{ 1, 10 }});
    table.insert(DataRow {{ 2, 20 }});
    table.insert(DataRow {{ 3, 30 }});
    disk.flush();

    TableWalker scan(table);
    auto rows = collect(scan);

    ASSERT_EQ(rows.size(), 3u);
    EXPECT_EQ(rows[0].values, std::vector<int32_t>({ 1, 10 }));
    EXPECT_EQ(rows[2].values, std::vector<int32_t>({ 3, 30 }));

    std::filesystem::remove(path);
}
