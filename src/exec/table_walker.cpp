#include "aqbrdb/exec/table_walker.hpp"

namespace aqbrdb::exec {

TableWalker::TableWalker(const RowCollection& table)
    : m_table(&table)
{
}

TableWalker::TableWalker(const DiskBackedTable& table)
    : m_diskTable(&table)
{
}

void TableWalker::open() {
    m_cursor = 0;
    m_diskCursor = DiskBackedTable::RowCursor{};
    m_opened = true;
}

std::optional<DataRow> TableWalker::next() {
    if (!m_opened) return std::nullopt;
    if (m_table) {
        if (m_cursor >= m_table->size()) return std::nullopt;
        return (*m_table)[m_cursor++];
    }
    if (m_diskTable) {
        return m_diskTable->next(m_diskCursor);
    }
    return std::nullopt;
}

void TableWalker::close() {
    m_opened = false;
}

} // namespace aqbrdb::exec
