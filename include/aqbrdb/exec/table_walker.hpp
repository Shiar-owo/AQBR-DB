#ifndef AQBRDB_EXEC_TABLE_WALKER_HPP
#define AQBRDB_EXEC_TABLE_WALKER_HPP

#include "aqbrdb/exec/data_row.hpp"
#include "aqbrdb/exec/disk_table.hpp"
#include "aqbrdb/exec/query_step.hpp"

namespace aqbrdb::exec {

class TableWalker : public QueryStep {
public:
    explicit TableWalker(const RowCollection& table);
    explicit TableWalker(const DiskBackedTable& table);

    void open() override;
    std::optional<DataRow> next() override;
    void close() override;

private:
    const RowCollection* m_table = nullptr;
    const DiskBackedTable* m_diskTable = nullptr;
    size_t m_cursor = 0;
    DiskBackedTable::RowCursor m_diskCursor;
    bool m_opened = false;
};

} // namespace aqbrdb::exec
#endif
