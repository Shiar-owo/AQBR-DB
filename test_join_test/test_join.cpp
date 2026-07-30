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

std::vector<std::vector<int32_t>> query(std::unique_ptr<Catalog>& catalog, const std::string& sql) {
    Lexer lexer(sql);
    Parser parser(lexer.tokenize());
    auto stmt = parser.parseStatement();
    PlanBuilder builder(catalog.get());
    auto result = builder.execute(stmt);
    std::vector<std::vector<int32_t>> out;
    if (result.plan) {
        auto rows = [&]() {
            std::vector<DataRow> result;
            result.plan->open();
            while (auto row = result.plan->next()) {
                result.push_back(*row);
            }
            result.plan->close();
            return result;
        }();
        for (auto& r : rows) {
            out.push_back(r.values);
        }
    }
    return out;
}

void exec(std::unique_ptr<Catalog>& catalog, const std::string& sql) {
    Lexer lexer(sql);
    Parser parser(lexer.tokenize());
    auto stmt = parser.parseStatement();
    PlanBuilder builder(catalog.get());
    auto result = builder.execute(stmt);
    // Just execute, don't need results
}

} // anonymous namespace

TEST(JointTest, BasicJoin) {
    auto catalog = std::make_unique<Catalog>(testDir());

    // Create tables as described in the issue
    exec(catalog, "CREATE TABLE estudiantes (id INT, nombre INT, edad INT);");
    exec(catalog, "CREATE TABLE cursos (id INT, nombre INT);");

    // Insert data as described
    exec(catalog, "INSERT INTO estudiantes VALUES (1, 100, 20);");
    exec(catalog, "INSERT INTO estudiantes VALUES (2, 101, 22);");
    exec(catalog, "INSERT INTO estudiantes VALUES (3, 102, 23);");
    exec(catalog, "INSERT INTO estudiantes VALUES (4, 103, 25);");

    exec(catalog, "INSERT INTO cursos VALUES (1, 200);");
    exec(catalog, "INSERT INTO cursos VALUES (2, 201);");

    // Test the JOIN query
    auto rows = query(catalog, "SELECT * FROM estudiantes JOIN cursos ON estudiantes.id = cursos.id;");

    // Should have 2 rows (matching IDs 1 and 2)
    ASSERT_EQ(rows.size(), 2u);

    // First row: estudiante id=1, nombre=100, edad=20, curso id=1, nombre=200
    EXPECT_EQ(rows[0], std::vector<int32_t>({1, 100, 20, 1, 200}));

    // Second row: estudiante id=2, nombre=101, edad=22, curso id=2, nombre=201
    EXPECT_EQ(rows[1], std::vector<int32_t>({2, 101, 22, 2, 201}));
}

TEST(JointTest, SelectSpecificColumnsJoin) {
    auto catalog = std::make_unique<Catalog>(testDir());

    // Create tables as described in the issue
    exec(catalog, "CREATE TABLE estudiantes (id INT, nombre INT, edad INT);");
    exec(catalog, "CREATE TABLE cursos (id INT, nombre INT);");

    // Insert data as described
    exec(catalog, "INSERT INTO estudiantes VALUES (1, 100, 20);");
    exec(catalog, "INSERT INTO estudiantes VALUES (2, 101, 22);");
    exec(catalog, "INSERT INTO estudiantes VALUES (3, 102, 23);");
    exec(catalog, "INSERT INTO estudiantes VALUES (4, 103, 25);");

    exec(catalog, "INSERT INTO cursos VALUES (1, 200);");
    exec(catalog, "INSERT INTO cursos VALUES (2, 201);");

    // Test selecting specific columns
    auto rows = query(catalog, "SELECT estudiantes.id, estudiantes.nombre, cursos.nombre FROM estudiantes JOIN cursos ON estudiantes.id = cursos.id;");

    // Should have 2 rows
    ASSERT_EQ(rows.size(), 2u);

    // First row: estudiante id=1, nombre=100, curso nombre=200
    EXPECT_EQ(rows[0], std::vector<int32_t>({1, 100, 200}));

    // Second row: estudiante id=2, nombre=101, curso nombre=201
    EXPECT_EQ(rows[1], std::vector<int32_t>({2, 101, 201}));
}

TEST(JointTest, JoinWithWhere) {
    auto catalog = std::make_unique<Catalog>(testDir());

    // Create tables as described in the issue
    exec(catalog, "CREATE TABLE estudiantes (id INT, nombre INT, edad INT);");
    exec(catalog, "CREATE TABLE cursos (id INT, nombre INT);");

    // Insert data as described
    exec(catalog, "INSERT INTO estudiantes VALUES (1, 100, 20);");
    exec(catalog, "INSERT INTO estudiantes VALUES (2, 101, 22);");
    exec(catalog, "INSERT INTO estudiantes VALUES (3, 102, 23);");
    exec(catalog, "INSERT INTO estudiantes VALUES (4, 103, 25);");

    exec(catalog, "INSERT INTO cursos VALUES (1, 200);");
    exec(catalog, "INSERT INTO cursos VALUES (2, 201);");

    // Test JOIN with WHERE clause
    auto rows = query(catalog, "SELECT * FROM estudiantes JOIN cursos ON estudiantes.id = cursos.id WHERE estudiantes.edad > 20;");

    // Should have 2 rows (estudiantes with id 2,3,4 but only 2 has matching curso)
    ASSERT_EQ(rows.size(), 2u);

    // First row: estudiante id=2, nombre=101, edad=22, curso id=1, nombre=200
    EXPECT_EQ(rows[0], std::vector<int32_t>({2, 101, 22, 1, 200}));

    // Second row: estudiante id=3, nombre=102, edad=23, curso id=2, nombre=201
    EXPECT_EQ(rows[1], std::vector<int32_t>({3, 102, 23, 2, 201}));
}