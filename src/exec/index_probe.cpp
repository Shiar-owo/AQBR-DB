#include "aqbrdb/exec/index_probe.hpp"

namespace aqbrdb::exec {

IndexProbe::IndexProbe(tree::BTreeIndex& index, const RowCollection& table, int32_t key)
    : m_index(index), m_table(&table), m_startKey(key), m_endKey(key), m_pointLookup(true)
{
}

IndexProbe::IndexProbe(tree::BTreeIndex& index, const RowCollection& table, int32_t startKey, int32_t endKey)
    : m_index(index), m_table(&table), m_startKey(startKey), m_endKey(endKey), m_pointLookup(false)
{
}

IndexProbe::IndexProbe(tree::BTreeIndex& index, const DiskBackedTable& table, int32_t key)
    : m_index(index), m_diskTable(&table), m_startKey(key), m_endKey(key), m_pointLookup(true)
{
}

IndexProbe::IndexProbe(tree::BTreeIndex& index, const DiskBackedTable& table, int32_t startKey, int32_t endKey)
    : m_index(index), m_diskTable(&table), m_startKey(startKey), m_endKey(endKey), m_pointLookup(false)
{
}

void IndexProbe::open() {
    m_cursor = 0;
    m_opened = true;
    if (m_pointLookup) {
        auto rid = m_index.search(m_startKey);
        if (rid.has_value()) {
            m_matches.push_back(*rid);
        }
    } else {
        m_matches = m_index.rangeScan(m_startKey, m_endKey);
    }
}

std::optional<DataRow> IndexProbe::next() {
    if (!m_opened || m_cursor >= m_matches.size()) return std::nullopt;
    core::RecordAddr rid = m_matches[m_cursor++];
    if (m_table) {
        if (rid.pageId < m_table->size()) {
            return (*m_table)[rid.pageId];
        }
        return std::nullopt;
    }
    if (m_diskTable) {
        return m_diskTable->read(rid);
    }
    return std::nullopt;
}

void IndexProbe::close() {
    m_opened = false;
}

} // namespace aqbrdb::exec
