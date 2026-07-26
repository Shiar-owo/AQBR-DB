#ifndef AQBRDB_EXEC_INDEX_PROBE_HPP
#define AQBRDB_EXEC_INDEX_PROBE_HPP

#include "aqbrdb/exec/data_row.hpp"
#include "aqbrdb/exec/disk_table.hpp"
#include "aqbrdb/exec/query_step.hpp"
#include "aqbrdb/tree/btree_index.hpp"
#include <optional>
#include <vector>

namespace aqbrdb::exec {

class IndexProbe : public QueryStep {
public:
    IndexProbe(tree::BTreeIndex& index, const RowCollection& table, int32_t key);
    IndexProbe(tree::BTreeIndex& index, const RowCollection& table, int32_t startKey, int32_t endKey);
    IndexProbe(tree::BTreeIndex& index, const DiskBackedTable& table, int32_t key);
    IndexProbe(tree::BTreeIndex& index, const DiskBackedTable& table, int32_t startKey, int32_t endKey);

    void open() override;
    std::optional<DataRow> next() override;
    void close() override;

private:
    tree::BTreeIndex& m_index;
    const RowCollection* m_table = nullptr;
    const DiskBackedTable* m_diskTable = nullptr;
    int32_t m_startKey = 0;
    int32_t m_endKey = 0;
    bool m_pointLookup = true;
    std::vector<core::RecordAddr> m_matches;
    size_t m_cursor = 0;
    bool m_opened = false;
};

} // namespace aqbrdb::exec
#endif
