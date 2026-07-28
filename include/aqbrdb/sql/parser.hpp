#ifndef AQBRDB_SQL_PARSER_HPP
#define AQBRDB_SQL_PARSER_HPP

#include "aqbrdb/sql/lexer.hpp"
#include <memory>
#include <optional>
#include <variant>
#include <vector>

namespace aqbrdb::sql {

struct WhereCondition {
    std::string leftTable;
    std::string leftColumn;
    enum Op { EQ, NE, LT, GT, LE, GE } op = EQ;
    bool isValue = true;
    int32_t value = 0;
    std::string rightTable;
    std::string rightColumn;

    bool hasRightTable() const { return !rightTable.empty(); }
};

struct CreateTableStmt {
    std::string tableName;
    std::vector<std::string> columns;
};

struct DropTableStmt {
    std::string tableName;
};

struct InsertStmt {
    std::string tableName;
    std::vector<int32_t> values;
};

struct SelectStmt {
    bool allColumns = false;
    std::vector<std::string> columns;
    std::vector<std::string> tables;
    std::vector<WhereCondition> conditions;
    std::optional<std::string> orderByColumn;
    bool orderAsc = true;
};

struct CreateIndexStmt {
    std::string tableName;
    std::string columnName;
};

struct DeleteStmt {
    std::string tableName;
    std::vector<WhereCondition> conditions;
};

struct UpdateStmt {
    std::string tableName;
    std::string setColumn;
    int32_t setValue = 0;
    std::vector<WhereCondition> conditions;
};

using StatementVariant = std::variant<
    CreateTableStmt, DropTableStmt, InsertStmt, SelectStmt,
    CreateIndexStmt, DeleteStmt, UpdateStmt
>;

struct Statement {
    StatementVariant stmt;
};

class Parser {
public:
    explicit Parser(std::vector<Token> tokens);

    Statement parseStatement();

private:
    Token advance();
    Token consume(TokenType expected);
    bool match(TokenType type);
    Token expect(TokenType type);
    std::string expectIdentifier();

    Statement parseCreate();
    Statement parseInsert();
    Statement parseSelect();
    Statement parseDrop();
    Statement parseDelete();
    Statement parseUpdate();

    WhereCondition parseWhereCondition();
    std::vector<WhereCondition> parseWhereClause();

    size_t m_pos = 0;
    std::vector<Token> m_tokens;
};

} // namespace aqbrdb::sql

#endif
