#include <gtest/gtest.h>
#include "aqbrdb/cache/page_pool.hpp"
#include "aqbrdb/cache/lru_evictor.hpp"
#include "aqbrdb/tree/btree_index.hpp"
#include "aqbrdb/exec/index_probe.hpp"
#include "aqbrdb/exec/disk_table.hpp"
#include <filesystem>

using namespace aqbrdb::core;
using namespace aqbrdb::io;
using namespace aqbrdb::cache;
using namespace aqbrdb::tree;
using namespace aqbrdb::exec;

namespace {

std::filesystem::path test_path(const std::string& name) {
    return std::filesystem::temp_directory_path() / name;
}

void cleanup(const std::filesystem::path& path) {
    if (std::filesystem::exists(path)) {
        std::filesystem::remove(path);
    }
}

} // namespace

TEST(QueryIndexScanTest, BuscaClavePuntualConBPlusTree) {
    auto path = test_path("aqbrdb_query_index_point.db");
    cleanup(path);

    RowCollection table {
        DataRow {{ 10, 100 }},
        DataRow {{ 20, 200 }},
        DataRow {{ 30, 300 }}
    };

    StorageEngine disk(path.string());
    PagePool buffer(8, &disk, std::make_unique<LRUEvictor>(8));
    BTreeIndex index(&buffer);
    for (size_t i = 0; i < table.size(); ++i) {
        index.insert(table[i].get(0), RecordAddr { static_cast<PageId>(i), 0 });
    }

    IndexProbe scan(index, table, 20);
    scan.open();
    auto row = scan.next();
    auto done = scan.next();
    scan.close();

    ASSERT_TRUE(row.has_value());
    EXPECT_EQ(row->values, std::vector<int32_t>({ 20, 200 }));
    EXPECT_FALSE(done.has_value());

    cleanup(path);
}

TEST(QueryIndexScanTest, RecorreRangoConBPlusTree) {
    auto path = test_path("aqbrdb_query_index_range.db");
    cleanup(path);

    RowCollection table;
    StorageEngine disk(path.string());
    PagePool buffer(8, &disk, std::make_unique<LRUEvictor>(8));
    BTreeIndex index(&buffer);

    for (int i = 0; i < 80; ++i) {
        table.push_back(DataRow {{ i, i * 10 }});
        index.insert(i, RecordAddr { static_cast<PageId>(i), 0 });
    }

    IndexProbe scan(index, table, 25, 34);
    scan.open();
    std::vector<int32_t> keys;
    while (auto row = scan.next()) {
        keys.push_back(row->get(0));
    }
    scan.close();

    ASSERT_EQ(keys.size(), 10u);
    EXPECT_EQ(keys.front(), 25);
    EXPECT_EQ(keys.back(), 34);

    cleanup(path);
}

TEST(QueryIndexScanTest, BuscaClavePuntualEnTablaPersistente) {
    auto table_path = test_path("aqbrdb_index_persistent_table_point.db");
    auto index_path = test_path("aqbrdb_index_persistent_index_point.db");
    cleanup(table_path);
    cleanup(index_path);

    StorageEngine table_disk(table_path.string());
    StorageEngine index_disk(index_path.string());
    DiskBackedTable table(&table_disk);
    PagePool buffer(8, &index_disk, std::make_unique<LRUEvictor>(8));
    BTreeIndex index(&buffer);

    for (int i = 0; i < 40; ++i) {
        RecordAddr rid = table.insert(DataRow {{ i, i * 10, i * 100 }});
        index.insert(i, rid);
    }
    table_disk.flush();
    buffer.flushAll();

    IndexProbe scan(index, table, 27);
    scan.open();
    auto row = scan.next();
    auto done = scan.next();
    scan.close();

    ASSERT_TRUE(row.has_value());
    EXPECT_EQ(row->values, std::vector<int32_t>({ 27, 270, 2700 }));
    EXPECT_FALSE(done.has_value());

    cleanup(table_path);
    cleanup(index_path);
}

TEST(QueryIndexScanTest, RecorreRangoEnTablaPersistenteTrasReabrir) {
    auto table_path = test_path("aqbrdb_index_persistent_table_range.db");
    auto index_path = test_path("aqbrdb_index_persistent_index_range.db");
    cleanup(table_path);
    cleanup(index_path);

    {
        StorageEngine table_disk(table_path.string());
        StorageEngine index_disk(index_path.string());
        DiskBackedTable table(&table_disk);
        PagePool buffer(16, &index_disk, std::make_unique<LRUEvictor>(16));
        BTreeIndex index(&buffer);

        for (int i = 0; i < 120; ++i) {
            RecordAddr rid = table.insert(DataRow {{ i, i + 1000 }});
            index.insert(i, rid);
        }
        table_disk.flush();
        buffer.flushAll();
    }

    StorageEngine table_disk(table_path.string());
    StorageEngine index_disk(index_path.string());
    DiskBackedTable table(&table_disk);
    PagePool buffer(8, &index_disk, std::make_unique<LRUEvictor>(8));
    BTreeIndex index(&buffer);

    IndexProbe scan(index, table, 45, 54);
    scan.open();
    std::vector<int32_t> keys;
    while (auto row = scan.next()) {
        keys.push_back(row->get(0));
    }
    scan.close();

    ASSERT_EQ(keys.size(), 10u);
    EXPECT_EQ(keys.front(), 45);
    EXPECT_EQ(keys.back(), 54);

    cleanup(table_path);
    cleanup(index_path);
}
