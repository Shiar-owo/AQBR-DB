#ifndef AQBRDB_EXEC_DISK_TABLE_HPP
#define AQBRDB_EXEC_DISK_TABLE_HPP

#include "aqbrdb/core/types.hpp"
#include "aqbrdb/exec/data_row.hpp"
#include "aqbrdb/io/storage_engine.hpp"
#include <optional>

namespace aqbrdb::exec {

class DiskBackedTable {
public:
    struct RowCursor {
        core::PageId pageId = 0;
        core::SlotId slotId = 0;
    };

    explicit DiskBackedTable(io::StorageEngine* disk);

    core::RecordAddr insert(const DataRow& row);
    std::optional<DataRow> read(core::RecordAddr rid) const;
    std::optional<DataRow> next(RowCursor& cursor) const;
    core::PageId pageCount() const;

private:
    static std::string serialize(const DataRow& row);
    static DataRow deserialize(const char* data, core::Offset length);

    io::StorageEngine* m_disk;
};

} // namespace aqbrdb::exec
#endif
