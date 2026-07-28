#include "aqbrdb/sql/plan_builder.hpp"
#include "aqbrdb/exec/column_picker.hpp"
#include "aqbrdb/exec/disk_sorter.hpp"
#include "aqbrdb/exec/filter_step.hpp"
#include "aqbrdb/exec/index_probe.hpp"
#include "aqbrdb/exec/join_matcher.hpp"
#include "aqbrdb/exec/table_walker.hpp"
#include "aqbrdb/io/data_page.hpp"
#include <algorithm>
#include <cstring>
#include <functional>
#include <sstream>

namespace aqbrdb::sql {

namespace {

class CachedTablePlan : public exec::QueryStep {
public:
    exec::RowCollection data;
    exec::TableWalker walker;

    CachedTablePlan(exec::RowCollection d, size_t sortCol)
        : data(std::move(d))
        , walker(this->data)
    {
        std::sort(this->data.begin(), this->data.end(),
            [sortCol](const exec::DataRow& a, const exec::DataRow& b) {
                return a.get(sortCol) < b.get(sortCol);
            });
    }

    explicit CachedTablePlan(exec::RowCollection d)
        : data(std::move(d))
        , walker(this->data)
    {
    }

    void open() override { walker.open(); }
    std::optional<exec::DataRow> next() override { return walker.next(); }
    void close() override { walker.close(); }
};

std::vector<exec::DataRow> collectRows(exec::QueryStep& step) {
    std::vector<exec::DataRow> rows;
    step.open();
    while (auto row = step.next()) {
        rows.push_back(std::move(*row));
    }
    step.close();
    return rows;
}

std::string serializeRow(const exec::DataRow& row) {
    std::string buf;
    auto writeU16 = [&](uint16_t v) {
        buf.append(reinterpret_cast<const char*>(&v), sizeof(v));
    };
    auto writeI32 = [&](int32_t v) {
        buf.append(reinterpret_cast<const char*>(&v), sizeof(v));
    };
    writeU16(static_cast<uint16_t>(row.values.size()));
    for (int32_t v : row.values) writeI32(v);
    return buf;
}

exec::DataRow deserializeRow(const char* data) {
    exec::DataRow row;
    uint16_t cols;
    std::memcpy(&cols, data, sizeof(cols));
    data += sizeof(cols);
    row.values.reserve(cols);
    for (uint16_t i = 0; i < cols; ++i) {
        int32_t v;
        std::memcpy(&v, data, sizeof(v));
        data += sizeof(v);
        row.values.push_back(v);
    }
    return row;
}

} // anonymous namespace

PlanBuilder::PlanBuilder(Catalog* catalog)
    : m_catalog(catalog)
{
}

PlanBuilder::Result PlanBuilder::execute(const Statement& stmt) {
    return std::visit([this](const auto& s) -> Result {
        using T = std::decay_t<decltype(s)>;
        if constexpr (std::is_same_v<T, CreateTableStmt>) {
            return executeCreateTable(s);
        } else if constexpr (std::is_same_v<T, DropTableStmt>) {
            return executeDropTable(s);
        } else if constexpr (std::is_same_v<T, InsertStmt>) {
            return executeInsert(s);
        } else if constexpr (std::is_same_v<T, SelectStmt>) {
            std::vector<std::string> colNames;
            auto plan = buildSelect(s, colNames);
            return Result{std::move(plan), std::move(colNames), "", 0};
        } else if constexpr (std::is_same_v<T, CreateIndexStmt>) {
            return executeCreateIndex(s);
        } else if constexpr (std::is_same_v<T, DeleteStmt>) {
            return executeDelete(s);
        } else if constexpr (std::is_same_v<T, UpdateStmt>) {
            return executeUpdate(s);
        }
    }, stmt.stmt);
}

PlanBuilder::Result PlanBuilder::executeCreateTable(const CreateTableStmt& stmt) {
    std::vector<ColumnInfo> cols;
    for (const auto& c : stmt.columns) {
        cols.push_back({c, ColumnInfo::Type::INT});
    }
    m_catalog->createTable(stmt.tableName, cols);
    return Result{nullptr, {}, "Table created: " + stmt.tableName, 0};
}

PlanBuilder::Result PlanBuilder::executeDropTable(const DropTableStmt& stmt) {
    m_catalog->dropTable(stmt.tableName);
    return Result{nullptr, {}, "Table dropped: " + stmt.tableName, 0};
}

PlanBuilder::Result PlanBuilder::executeInsert(const InsertStmt& stmt) {
    if (!m_catalog->hasTable(stmt.tableName)) {
        throw std::runtime_error("table not found: " + stmt.tableName);
    }
    const auto& cols = m_catalog->getColumns(stmt.tableName);
    if (stmt.values.size() != cols.size()) {
        throw std::runtime_error("expected " + std::to_string(cols.size()) +
                                 " values, got " + std::to_string(stmt.values.size()));
    }
    exec::DataRow row;
    row.values = stmt.values;
    auto rid = m_catalog->getTable(stmt.tableName)->insert(row);

    if (m_catalog->hasIndex(stmt.tableName)) {
        m_catalog->getIndex(stmt.tableName)->insert(stmt.values[0], rid);
    }
    return Result{nullptr, {}, "1 row inserted", 1};
}

PlanBuilder::Result PlanBuilder::executeCreateIndex(const CreateIndexStmt& stmt) {
    size_t colIdx = m_catalog->getColumnIndex(stmt.tableName, stmt.columnName);
    m_catalog->createIndex(stmt.tableName, colIdx);

    auto* index = m_catalog->getIndex(stmt.tableName);
    auto* storage = m_catalog->getDataStorage(stmt.tableName);

    for (core::PageId pid = 0; pid < storage->pageCount(); ++pid) {
        io::DataPage page = storage->readPage(pid);
        for (core::SlotId sid = 0; sid < page.slotCount(); ++sid) {
            core::Offset len = 0;
            const char* data;
            try {
                data = page.read(sid, len);
            } catch (...) { continue; }
            exec::DataRow row = deserializeRow(data);
            index->insert(row.get(colIdx), core::RecordAddr{pid, sid});
        }
    }

    m_catalog->getPool(stmt.tableName)->flushAll();

    return Result{nullptr, {}, "Index created on " + stmt.tableName + "(" + stmt.columnName + ")", 0};
}

std::vector<PlanBuilder::ColumnOffset> PlanBuilder::resolveColumns(const SelectStmt& stmt) {
    std::vector<ColumnOffset> result;
    if (stmt.allColumns) {
        size_t globalIdx = 0;
        for (size_t ti = 0; ti < stmt.tables.size(); ++ti) {
            const auto& cols = m_catalog->getColumns(stmt.tables[ti]);
            for (size_t ci = 0; ci < cols.size(); ++ci) {
                result.push_back({ti, ci, globalIdx++});
            }
        }
        return result;
    }

    for (const auto& col : stmt.columns) {
        size_t dotPos = col.find('.');
        if (dotPos != std::string::npos) {
            std::string tbl = col.substr(0, dotPos);
            std::string cname = col.substr(dotPos + 1);
            size_t tableIdx = 0;
            for (size_t ti = 0; ti < stmt.tables.size(); ++ti) {
                if (stmt.tables[ti] == tbl) { tableIdx = ti; break; }
            }
            size_t colIdx = m_catalog->getColumnIndex(tbl, cname);
            size_t globalIdx = 0;
            for (size_t ti = 0; ti < tableIdx; ++ti) {
                globalIdx += m_catalog->getColumns(stmt.tables[ti]).size();
            }
            globalIdx += colIdx;
            result.push_back({tableIdx, colIdx, globalIdx});
        } else {
            for (size_t ti = 0; ti < stmt.tables.size(); ++ti) {
                try {
                    size_t ci = m_catalog->getColumnIndex(stmt.tables[ti], col);
                    size_t globalIdx = 0;
                    for (size_t t = 0; t < ti; ++t) {
                        globalIdx += m_catalog->getColumns(stmt.tables[t]).size();
                    }
                    globalIdx += ci;
                    result.push_back({ti, ci, globalIdx});
                    break;
                } catch (...) { continue; }
            }
        }
    }
    return result;
}

std::unique_ptr<exec::QueryStep> PlanBuilder::buildSelect(
    const SelectStmt& stmt, std::vector<std::string>& outColNames)
{
    if (stmt.tables.empty()) {
        throw std::runtime_error("SELECT requires at least one table");
    }

    auto resolved = resolveColumns(stmt);

    if (stmt.allColumns) {
        for (size_t ti = 0; ti < stmt.tables.size(); ++ti) {
            const auto& cols = m_catalog->getColumns(stmt.tables[ti]);
            for (const auto& c : cols) {
                if (stmt.tables.size() > 1) {
                    outColNames.push_back(stmt.tables[ti] + "." + c.name);
                } else {
                    outColNames.push_back(c.name);
                }
            }
        }
    } else {
        for (const auto& r : resolved) {
            const auto& cols = m_catalog->getColumns(stmt.tables[r.tableIndex]);
            if (stmt.tables.size() > 1) {
                outColNames.push_back(stmt.tables[r.tableIndex] + "." + cols[r.columnIndex].name);
            } else {
                outColNames.push_back(cols[r.columnIndex].name);
            }
        }
    }

    std::vector<std::unique_ptr<exec::QueryStep>> tablePlans;
    for (const auto& tname : stmt.tables) {
        tablePlans.push_back(
            std::make_unique<exec::TableWalker>(*m_catalog->getTable(tname)));
    }

    auto makeFilterPred = [this, &stmt](const exec::DataRow& row) -> bool {
        size_t offset = 0;
        for (const auto& cond : stmt.conditions) {
            if (cond.hasRightTable()) continue;
            int32_t val = 0;
            bool found = false;
            for (size_t ti = 0; ti < stmt.tables.size() && !found; ++ti) {
                try {
                    size_t ci = m_catalog->getColumnIndex(stmt.tables[ti], cond.leftColumn);
                    val = row.get(offset + ci);
                    found = true;
                } catch (...) { offset += m_catalog->getColumns(stmt.tables[ti]).size(); }
            }
            if (!found) return false;
            switch (cond.op) {
                case WhereCondition::EQ: if (val != cond.value) return false; break;
                case WhereCondition::NE: if (val == cond.value) return false; break;
                case WhereCondition::LT: if (val >= cond.value) return false; break;
                case WhereCondition::GT: if (val <= cond.value) return false; break;
                case WhereCondition::LE: if (val > cond.value) return false; break;
                case WhereCondition::GE: if (val < cond.value) return false; break;
            }
        }
        return true;
    };

    // Single table
    if (stmt.tables.size() == 1) {
        bool useIndex = false;
        int32_t indexKey = 0;
        if (m_catalog->hasIndex(stmt.tables[0]) && stmt.conditions.size() == 1) {
            const auto& cond = stmt.conditions[0];
            if (cond.op == WhereCondition::EQ && !cond.hasRightTable()) {
                useIndex = true;
                indexKey = cond.value;
            }
        }

        std::unique_ptr<exec::QueryStep> plan;
        if (useIndex) {
            plan = std::make_unique<exec::IndexProbe>(
                *m_catalog->getIndex(stmt.tables[0]),
                *m_catalog->getTable(stmt.tables[0]),
                indexKey);
        } else {
            plan = std::move(tablePlans[0]);
            if (!stmt.conditions.empty()) {
                plan = std::make_unique<exec::FilterStep>(std::move(plan), makeFilterPred);
            }
        }

        if (stmt.orderByColumn.has_value()) {
            size_t sortCol = m_catalog->getColumnIndex(stmt.tables[0], *stmt.orderByColumn);
            plan = std::make_unique<CachedTablePlan>(collectRows(*plan), sortCol);
        }

        if (!stmt.allColumns) {
            std::vector<size_t> indices;
            for (const auto& r : resolved) indices.push_back(r.globalIndex);
            plan = std::make_unique<exec::ColumnPicker>(std::move(plan), indices);
        }
        return plan;
    }

    // Multi-table (JOIN)
    std::unique_ptr<exec::QueryStep> plan = std::move(tablePlans[0]);
    for (size_t ti = 1; ti < stmt.tables.size(); ++ti) {
        std::function<bool(const exec::DataRow&, const exec::DataRow&)> joinPred =
            [](const exec::DataRow& l, const exec::DataRow& r) -> bool {
                (void)l; (void)r; return true;
            };

        for (const auto& cond : stmt.conditions) {
            if (!cond.hasRightTable()) continue;
            bool leftIsLeft = false;
            if (cond.leftTable == stmt.tables[ti - 1] && cond.rightTable == stmt.tables[ti]) {
                leftIsLeft = true;
            } else if (cond.leftTable == stmt.tables[ti] && cond.rightTable == stmt.tables[ti - 1]) {
                leftIsLeft = false;
            } else continue;

            size_t lCol = leftIsLeft
                ? m_catalog->getColumnIndex(stmt.tables[ti - 1], cond.leftColumn)
                : m_catalog->getColumnIndex(stmt.tables[ti], cond.leftColumn);
            size_t rCol = leftIsLeft
                ? m_catalog->getColumnIndex(stmt.tables[ti], cond.rightColumn)
                : m_catalog->getColumnIndex(stmt.tables[ti - 1], cond.rightColumn);

            joinPred = [lCol, rCol](const exec::DataRow& l, const exec::DataRow& r) -> bool {
                return l.get(lCol) == r.get(rCol);
            };
            break;
        }

        plan = std::make_unique<exec::JoinMatcher>(
            std::move(plan), std::move(tablePlans[ti]), joinPred);
    }

    if (!stmt.conditions.empty()) {
        plan = std::make_unique<exec::FilterStep>(std::move(plan), makeFilterPred);
    }

    if (stmt.orderByColumn.has_value()) {
        size_t sortGlobalIdx = 0;
        bool found = false;
        for (size_t ti = 0; ti < stmt.tables.size() && !found; ++ti) {
            size_t offset = 0;
            for (size_t t = 0; t < ti; ++t)
                offset += m_catalog->getColumns(stmt.tables[t]).size();
            try {
                size_t ci = m_catalog->getColumnIndex(stmt.tables[ti], *stmt.orderByColumn);
                sortGlobalIdx = offset + ci;
                found = true;
            } catch (...) {}
        }
        if (found) {
            plan = std::make_unique<CachedTablePlan>(collectRows(*plan), sortGlobalIdx);
        }
    }

    if (!stmt.allColumns) {
        std::vector<size_t> indices;
        for (const auto& r : resolved) indices.push_back(r.globalIndex);
        plan = std::make_unique<exec::ColumnPicker>(std::move(plan), indices);
    }
    return plan;
}

PlanBuilder::Result PlanBuilder::executeDelete(const DeleteStmt& stmt) {
    if (!m_catalog->hasTable(stmt.tableName)) {
        throw std::runtime_error("table not found: " + stmt.tableName);
    }

    auto* storage = m_catalog->getDataStorage(stmt.tableName);
    int64_t deleted = 0;

    for (core::PageId pid = 0; pid < storage->pageCount(); ++pid) {
        io::DataPage page = storage->readPage(pid);
        bool changed = false;

        for (core::SlotId sid = 0; sid < page.slotCount(); ++sid) {
            core::Offset len = 0;
            const char* data;
            try {
                data = page.read(sid, len);
            } catch (...) { continue; }

            exec::DataRow row = deserializeRow(data);
            bool matches = stmt.conditions.empty();
            for (const auto& cond : stmt.conditions) {
                if (cond.hasRightTable()) continue;
                int32_t val = row.get(m_catalog->getColumnIndex(stmt.tableName, cond.leftColumn));
                switch (cond.op) {
                    case WhereCondition::EQ: matches = (val == cond.value); break;
                    case WhereCondition::NE: matches = (val != cond.value); break;
                    case WhereCondition::LT: matches = (val < cond.value); break;
                    case WhereCondition::GT: matches = (val > cond.value); break;
                    case WhereCondition::LE: matches = (val <= cond.value); break;
                    case WhereCondition::GE: matches = (val >= cond.value); break;
                }
                if (!matches) break;
            }

            if (matches) {
                page.remove(sid);
                changed = true;
                deleted++;
            }
        }

        if (changed) {
            page.compact();
            storage->writePage(pid, page);
        }
    }

    return Result{nullptr, {}, std::to_string(deleted) + " rows deleted", deleted};
}

PlanBuilder::Result PlanBuilder::executeUpdate(const UpdateStmt& stmt) {
    if (!m_catalog->hasTable(stmt.tableName)) {
        throw std::runtime_error("table not found: " + stmt.tableName);
    }

    auto* storage = m_catalog->getDataStorage(stmt.tableName);
    size_t setColIdx = m_catalog->getColumnIndex(stmt.tableName, stmt.setColumn);
    int64_t updated = 0;

    for (core::PageId pid = 0; pid < storage->pageCount(); ++pid) {
        io::DataPage page = storage->readPage(pid);
        bool changed = false;

        for (core::SlotId sid = 0; sid < page.slotCount(); ++sid) {
            core::Offset len = 0;
            const char* data;
            try {
                data = page.read(sid, len);
            } catch (...) { continue; }

            exec::DataRow row = deserializeRow(data);
            bool matches = stmt.conditions.empty();
            for (const auto& cond : stmt.conditions) {
                if (cond.hasRightTable()) continue;
                int32_t val = row.get(m_catalog->getColumnIndex(stmt.tableName, cond.leftColumn));
                switch (cond.op) {
                    case WhereCondition::EQ: matches = (val == cond.value); break;
                    case WhereCondition::NE: matches = (val != cond.value); break;
                    case WhereCondition::LT: matches = (val < cond.value); break;
                    case WhereCondition::GT: matches = (val > cond.value); break;
                    case WhereCondition::LE: matches = (val <= cond.value); break;
                    case WhereCondition::GE: matches = (val >= cond.value); break;
                }
                if (!matches) break;
            }

            if (matches) {
                row.values[setColIdx] = stmt.setValue;
                page.remove(sid);
                std::string ser = serializeRow(row);
                page.insert(ser.data(), static_cast<core::Offset>(ser.size()));
                changed = true;
                updated++;
            }
        }

        if (changed) {
            page.compact();
            storage->writePage(pid, page);
        }
    }

    return Result{nullptr, {}, std::to_string(updated) + " rows updated", updated};
}

} // namespace aqbrdb::sql
