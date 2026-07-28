#ifndef AQBRDB_SQL_PLAN_BUILDER_HPP
#define AQBRDB_SQL_PLAN_BUILDER_HPP

#include "aqbrdb/exec/query_step.hpp"
#include "aqbrdb/sql/catalog.hpp"
#include "aqbrdb/sql/parser.hpp"
#include <memory>
#include <string>

namespace aqbrdb::sql {

class PlanBuilder {
public:
    explicit PlanBuilder(Catalog* catalog);

    struct Result {
        std::unique_ptr<exec::QueryStep> plan;
        std::vector<std::string> columnNames;
        std::string message;
        int64_t rowsAffected = 0;
    };

    Result execute(const Statement& stmt);

private:
    std::unique_ptr<exec::QueryStep> buildSelect(const SelectStmt& stmt,
                                                  std::vector<std::string>& outColNames);
    Result executeCreateTable(const CreateTableStmt& stmt);
    Result executeDropTable(const DropTableStmt& stmt);
    Result executeInsert(const InsertStmt& stmt);
    Result executeDelete(const DeleteStmt& stmt);
    Result executeUpdate(const UpdateStmt& stmt);
    Result executeCreateIndex(const CreateIndexStmt& stmt);

    struct ColumnOffset {
        size_t tableIndex;
        size_t columnIndex;
        size_t globalIndex;
    };
    std::vector<ColumnOffset> resolveColumns(const SelectStmt& stmt);

    Catalog* m_catalog;
};

} // namespace aqbrdb::sql

#endif
