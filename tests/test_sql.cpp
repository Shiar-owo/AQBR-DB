#include <gtest/gtest.h>
#include "aqbrdb/sql/lexer.hpp"
#include "aqbrdb/sql/parser.hpp"
#include "aqbrdb/sql/catalog.hpp"
#include "aqbrdb/sql/plan_builder.hpp"
#include "aqbrdb/exec/query_step.hpp"
#include <atomic>
#include <filesystem>

using namespace aqbrdb::sql;
using namespace aqbrdb::exec;

namespace {

std::string testDir() {
    static std::atomic<size_t> counter{0};
    size_t id = counter++;
    return (std::filesystem::temp_directory_path() / ("aqbrdb_sql_test_" + std::to_string(id))).string();
}

std::vector<DataRow> collectRows(QueryStep& plan) {
    std::vector<DataRow> rows;
    plan.open();
    while (auto row = plan.next()) {
        rows.push_back(std::move(*row));
    }
    plan.close();
    return rows;
}

} // anonymous namespace

TEST(SQLLexerTest, TokenizesCreateTable) {
    Lexer lexer("CREATE TABLE t (a INT, b INT);");
    auto tokens = lexer.tokenize();
    ASSERT_GE(tokens.size(), 9u);
    EXPECT_EQ(tokens[0].type, TokenType::CREATE);
    EXPECT_EQ(tokens[1].type, TokenType::TABLE);
    EXPECT_EQ(tokens[2].type, TokenType::IDENTIFIER);
    EXPECT_EQ(tokens[2].text, "t");
    EXPECT_EQ(tokens[3].type, TokenType::LPAREN);
    EXPECT_EQ(tokens[4].type, TokenType::IDENTIFIER);
    EXPECT_EQ(tokens[4].text, "a");
    EXPECT_EQ(tokens[5].type, TokenType::INT);
    EXPECT_EQ(tokens[6].type, TokenType::COMMA);
    EXPECT_EQ(tokens[7].type, TokenType::IDENTIFIER);
    EXPECT_EQ(tokens[7].text, "b");
    EXPECT_EQ(tokens[8].type, TokenType::INT);
}

TEST(SQLLexerTest, TokenizesInsert) {
    Lexer lexer("INSERT INTO t VALUES (1, 2);");
    auto tokens = lexer.tokenize();
    EXPECT_EQ(tokens[0].type, TokenType::INSERT);
    EXPECT_EQ(tokens[3].type, TokenType::VALUES);
    EXPECT_EQ(tokens[5].type, TokenType::INTEGER_LITERAL);
    EXPECT_EQ(tokens[7].type, TokenType::INTEGER_LITERAL);
}

TEST(SQLLexerTest, TokenizesSelect) {
    Lexer lexer("SELECT a, b FROM t WHERE a > 10 ORDER BY b;");
    auto tokens = lexer.tokenize();
    EXPECT_EQ(tokens[0].type, TokenType::SELECT);
    EXPECT_EQ(tokens[4].type, TokenType::FROM);
    EXPECT_EQ(tokens[6].type, TokenType::WHERE);
    EXPECT_EQ(tokens[8].type, TokenType::GT);
    EXPECT_EQ(tokens[10].type, TokenType::ORDER);
    EXPECT_EQ(tokens[11].type, TokenType::BY);
}

TEST(SQLLexerTest, TokenizesOperators) {
    Lexer lexer("a = b <> c < d > e <= f >= g");
    auto tokens = lexer.tokenize();
    EXPECT_EQ(tokens[1].type, TokenType::EQ);
    EXPECT_EQ(tokens[3].type, TokenType::NEQ);
    EXPECT_EQ(tokens[5].type, TokenType::LT);
    EXPECT_EQ(tokens[7].type, TokenType::GT);
    EXPECT_EQ(tokens[9].type, TokenType::LE);
    EXPECT_EQ(tokens[11].type, TokenType::GE);
}

TEST(SQLParserTest, ParsesCreateTable) {
    Lexer lexer("CREATE TABLE t (a INT, b INT, c INT);");
    Parser parser(lexer.tokenize());
    auto stmt = parser.parseStatement();
    auto* create = std::get_if<CreateTableStmt>(&stmt.stmt);
    ASSERT_NE(create, nullptr);
    EXPECT_EQ(create->tableName, "t");
    ASSERT_EQ(create->columns.size(), 3u);
    EXPECT_EQ(create->columns[0], "a");
    EXPECT_EQ(create->columns[1], "b");
    EXPECT_EQ(create->columns[2], "c");
}

TEST(SQLParserTest, ParsesInsert) {
    Lexer lexer("INSERT INTO t VALUES (10, 20, 30);");
    Parser parser(lexer.tokenize());
    auto stmt = parser.parseStatement();
    auto* insert = std::get_if<InsertStmt>(&stmt.stmt);
    ASSERT_NE(insert, nullptr);
    EXPECT_EQ(insert->tableName, "t");
    ASSERT_EQ(insert->values.size(), 3u);
    EXPECT_EQ(insert->values[0], 10);
    EXPECT_EQ(insert->values[1], 20);
    EXPECT_EQ(insert->values[2], 30);
}

TEST(SQLParserTest, ParsesSelectAll) {
    Lexer lexer("SELECT * FROM t;");
    Parser parser(lexer.tokenize());
    auto stmt = parser.parseStatement();
    auto* sel = std::get_if<SelectStmt>(&stmt.stmt);
    ASSERT_NE(sel, nullptr);
    EXPECT_TRUE(sel->allColumns);
    ASSERT_EQ(sel->tables.size(), 1u);
    EXPECT_EQ(sel->tables[0], "t");
}

TEST(SQLParserTest, ParsesSelectWithWhere) {
    Lexer lexer("SELECT a, b FROM t WHERE a >= 5;");
    Parser parser(lexer.tokenize());
    auto stmt = parser.parseStatement();
    auto* sel = std::get_if<SelectStmt>(&stmt.stmt);
    ASSERT_NE(sel, nullptr);
    EXPECT_FALSE(sel->allColumns);
    ASSERT_EQ(sel->columns.size(), 2u);
    ASSERT_EQ(sel->conditions.size(), 1u);
    EXPECT_EQ(sel->conditions[0].leftColumn, "a");
    EXPECT_EQ(sel->conditions[0].op, WhereCondition::GE);
    EXPECT_TRUE(sel->conditions[0].isValue);
    EXPECT_EQ(sel->conditions[0].value, 5);
}

TEST(SQLParserTest, ParsesSelectWithOrderBy) {
    Lexer lexer("SELECT * FROM t ORDER BY a DESC;");
    Parser parser(lexer.tokenize());
    auto stmt = parser.parseStatement();
    auto* sel = std::get_if<SelectStmt>(&stmt.stmt);
    ASSERT_NE(sel, nullptr);
    ASSERT_TRUE(sel->orderByColumn.has_value());
    EXPECT_EQ(*sel->orderByColumn, "a");
    EXPECT_FALSE(sel->orderAsc);
}

TEST(SQLParserTest, ParsesJoin) {
    Lexer lexer("SELECT t1.a, t2.b FROM t1, t2 WHERE t1.k = t2.k;");
    Parser parser(lexer.tokenize());
    auto stmt = parser.parseStatement();
    auto* sel = std::get_if<SelectStmt>(&stmt.stmt);
    ASSERT_NE(sel, nullptr);
    ASSERT_EQ(sel->tables.size(), 2u);
    ASSERT_EQ(sel->conditions.size(), 1u);
    EXPECT_TRUE(sel->conditions[0].hasRightTable());
}

TEST(SQLParserTest, ParsesDelete) {
    Lexer lexer("DELETE FROM t WHERE a = 5;");
    Parser parser(lexer.tokenize());
    auto stmt = parser.parseStatement();
    auto* del = std::get_if<DeleteStmt>(&stmt.stmt);
    ASSERT_NE(del, nullptr);
    EXPECT_EQ(del->tableName, "t");
    ASSERT_EQ(del->conditions.size(), 1u);
}

TEST(SQLParserTest, ParsesUpdate) {
    Lexer lexer("UPDATE t SET b = 10 WHERE a = 5;");
    Parser parser(lexer.tokenize());
    auto stmt = parser.parseStatement();
    auto* upd = std::get_if<UpdateStmt>(&stmt.stmt);
    ASSERT_NE(upd, nullptr);
    EXPECT_EQ(upd->tableName, "t");
    EXPECT_EQ(upd->setColumn, "b");
    EXPECT_EQ(upd->setValue, 10);
}

TEST(SQLParserTest, ParsesCreateIndex) {
    Lexer lexer("CREATE INDEX ON t (k);");
    Parser parser(lexer.tokenize());
    auto stmt = parser.parseStatement();
    auto* idx = std::get_if<CreateIndexStmt>(&stmt.stmt);
    ASSERT_NE(idx, nullptr);
    EXPECT_EQ(idx->tableName, "t");
    EXPECT_EQ(idx->columnName, "k");
}

TEST(SQLParserTest, ParsesDropTable) {
    Lexer lexer("DROP TABLE t;");
    Parser parser(lexer.tokenize());
    auto stmt = parser.parseStatement();
    auto* drop = std::get_if<DropTableStmt>(&stmt.stmt);
    ASSERT_NE(drop, nullptr);
    EXPECT_EQ(drop->tableName, "t");
}

class SQLExecutionTest : public ::testing::Test {
protected:
    void SetUp() override {
        m_dir = testDir();
        catalog = std::make_unique<Catalog>(m_dir);
    }

    void TearDown() override {
        catalog.reset();
        std::error_code ec;
        std::filesystem::remove_all(m_dir, ec);
    }

    std::string m_dir;

    void exec(const std::string& sql) {
        Lexer lexer(sql);
        Parser parser(lexer.tokenize());
        auto stmt = parser.parseStatement();
        PlanBuilder builder(catalog.get());
        auto result = builder.execute(stmt);
        if (result.plan) {
            result.plan->open();
            while (result.plan->next()) {}
            result.plan->close();
        }
    }

    std::vector<std::vector<int32_t>> query(const std::string& sql) {
        Lexer lexer(sql);
        Parser parser(lexer.tokenize());
        auto stmt = parser.parseStatement();
        PlanBuilder builder(catalog.get());
        auto result = builder.execute(stmt);
        std::vector<std::vector<int32_t>> out;
        if (result.plan) {
            auto rows = collectRows(*result.plan);
            for (auto& r : rows) {
                out.push_back(r.values);
            }
        }
        return out;
    }

    std::unique_ptr<Catalog> catalog;
};

TEST_F(SQLExecutionTest, CreateTableAndInsert) {
    exec("CREATE TABLE t (a INT, b INT);");
    exec("INSERT INTO t VALUES (1, 10);");
    exec("INSERT INTO t VALUES (2, 20);");
    auto rows = query("SELECT * FROM t;");
    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(rows[0], std::vector<int32_t>({1, 10}));
    EXPECT_EQ(rows[1], std::vector<int32_t>({2, 20}));
}

TEST_F(SQLExecutionTest, SelectWithWhere) {
    exec("CREATE TABLE t (a INT, b INT);");
    exec("INSERT INTO t VALUES (1, 10);");
    exec("INSERT INTO t VALUES (2, 20);");
    exec("INSERT INTO t VALUES (3, 30);");
    auto rows = query("SELECT * FROM t WHERE a >= 2;");
    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(rows[0][0], 2);
    EXPECT_EQ(rows[1][0], 3);
}

TEST_F(SQLExecutionTest, SelectWithOrderBy) {
    exec("CREATE TABLE t (a INT, b INT);");
    exec("INSERT INTO t VALUES (3, 30);");
    exec("INSERT INTO t VALUES (1, 10);");
    exec("INSERT INTO t VALUES (2, 20);");
    auto rows = query("SELECT * FROM t ORDER BY a;");
    ASSERT_EQ(rows.size(), 3u);
    EXPECT_EQ(rows[0][0], 1);
    EXPECT_EQ(rows[1][0], 2);
    EXPECT_EQ(rows[2][0], 3);
}

TEST_F(SQLExecutionTest, SelectWithColumnProjection) {
    exec("CREATE TABLE t (a INT, b INT, c INT);");
    exec("INSERT INTO t VALUES (1, 10, 100);");
    exec("INSERT INTO t VALUES (2, 20, 200);");
    auto rows = query("SELECT a, c FROM t;");
    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(rows[0], std::vector<int32_t>({1, 100}));
    EXPECT_EQ(rows[1], std::vector<int32_t>({2, 200}));
}

TEST_F(SQLExecutionTest, DeleteRows) {
    exec("CREATE TABLE t (a INT, b INT);");
    exec("INSERT INTO t VALUES (1, 10);");
    exec("INSERT INTO t VALUES (2, 20);");
    exec("INSERT INTO t VALUES (3, 30);");

    Lexer lexer("DELETE FROM t WHERE a = 2;");
    Parser parser(lexer.tokenize());
    auto stmt = parser.parseStatement();
    PlanBuilder builder(catalog.get());
    auto result = builder.execute(stmt);
    EXPECT_EQ(result.rowsAffected, 1);

    auto rows = query("SELECT * FROM t;");
    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(rows[0][0], 1);
    EXPECT_EQ(rows[1][0], 3);
}

TEST_F(SQLExecutionTest, UpdateRows) {
    exec("CREATE TABLE t (a INT, b INT);");
    exec("INSERT INTO t VALUES (1, 10);");
    exec("INSERT INTO t VALUES (2, 20);");

    Lexer lexer("UPDATE t SET b = 99 WHERE a = 1;");
    Parser parser(lexer.tokenize());
    auto stmt = parser.parseStatement();
    PlanBuilder builder(catalog.get());
    auto result = builder.execute(stmt);
    EXPECT_EQ(result.rowsAffected, 1);

    auto rows = query("SELECT * FROM t WHERE a = 1;");
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows[0][1], 99);
}

TEST_F(SQLExecutionTest, JoinTables) {
    exec("CREATE TABLE t1 (k INT, v INT);");
    exec("CREATE TABLE t2 (k INT, name INT);");
    exec("INSERT INTO t1 VALUES (1, 100);");
    exec("INSERT INTO t1 VALUES (2, 200);");
    exec("INSERT INTO t2 VALUES (2, 999);");
    exec("INSERT INTO t2 VALUES (3, 888);");
    auto rows = query("SELECT t1.k, t1.v, t2.name FROM t1, t2 WHERE t1.k = t2.k;");
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows[0], std::vector<int32_t>({2, 200, 999}));
}

TEST_F(SQLExecutionTest, CreateIndexAndProbe) {
    exec("CREATE TABLE t (k INT, v INT);");
    exec("INSERT INTO t VALUES (1, 100);");
    exec("INSERT INTO t VALUES (2, 200);");
    exec("INSERT INTO t VALUES (3, 300);");
    exec("CREATE INDEX ON t (k);");
    auto rows = query("SELECT * FROM t WHERE k = 2;");
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows[0][0], 2);
    EXPECT_EQ(rows[0][1], 200);
}

TEST_F(SQLExecutionTest, DropTable) {
    exec("CREATE TABLE t (a INT, b INT);");
    exec("INSERT INTO t VALUES (1, 10);");
    exec("DROP TABLE t;");
    EXPECT_FALSE(catalog->hasTable("t"));
}

TEST_F(SQLExecutionTest, WhereWithMultipleConditions) {
    exec("CREATE TABLE t (a INT, b INT);");
    exec("INSERT INTO t VALUES (1, 10);");
    exec("INSERT INTO t VALUES (2, 20);");
    exec("INSERT INTO t VALUES (3, 30);");
    auto rows = query("SELECT * FROM t WHERE a >= 2 AND b <= 20;");
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows[0][0], 2);
}

TEST_F(SQLExecutionTest, SelectSpecificColumnsFromJoin) {
    exec("CREATE TABLE t1 (k INT, v INT);");
    exec("CREATE TABLE t2 (k INT, name INT);");
    exec("INSERT INTO t1 VALUES (1, 100);");
    exec("INSERT INTO t1 VALUES (2, 200);");
    exec("INSERT INTO t2 VALUES (1, 111);");
    exec("INSERT INTO t2 VALUES (2, 222);");
    auto rows = query("SELECT t1.v, t2.name FROM t1, t2 WHERE t1.k = t2.k ORDER BY t1.k;");
    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(rows[0], std::vector<int32_t>({100, 111}));
    EXPECT_EQ(rows[1], std::vector<int32_t>({200, 222}));
}
