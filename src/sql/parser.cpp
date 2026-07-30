#include "aqbrdb/sql/parser.hpp"
#include <stdexcept>
#include <unordered_set>

namespace aqbrdb::sql {

Parser::Parser(std::vector<Token> tokens)
    : m_tokens(std::move(tokens))
{
}

Token Parser::advance() {
    return m_tokens[m_pos++];
}

Token Parser::consume(TokenType expected) {
    Token t = advance();
    if (t.type != expected) {
        throw std::runtime_error("expected " + tokenTypeName(expected) +
                                 " but got " + tokenTypeName(t.type) +
                                 " ('" + t.text + "') at line " + std::to_string(t.line));
    }
    return t;
}

bool Parser::match(TokenType type) {
    if (m_pos < m_tokens.size() && m_tokens[m_pos].type == type) {
        advance();
        return true;
    }
    return false;
}

Token Parser::expect(TokenType type) {
    return consume(type);
}

std::string Parser::expectIdentifier() {
    Token t = consume(TokenType::IDENTIFIER);
    return t.text;
}

Statement Parser::parseStatement() {
    if (m_pos >= m_tokens.size()) {
        throw std::runtime_error("unexpected end of input");
    }

    TokenType first = m_tokens[m_pos].type;
    switch (first) {
        case TokenType::CREATE:
            return parseCreate();
        case TokenType::INSERT:
            return parseInsert();
        case TokenType::SELECT:
            return parseSelect();
        case TokenType::DROP:
            return parseDrop();
        case TokenType::DELETE_:
            return parseDelete();
        case TokenType::UPDATE:
            return parseUpdate();
        default:
            throw std::runtime_error("unexpected token: " +
                                     tokenTypeName(first) + " ('" +
                                     m_tokens[m_pos].text + "')");
    }
}

Statement Parser::parseCreate() {
    consume(TokenType::CREATE);

    if (m_pos < m_tokens.size() && m_tokens[m_pos].type == TokenType::TABLE) {
        consume(TokenType::TABLE);
        std::string name = expectIdentifier();
        consume(TokenType::LPAREN);
        std::vector<std::string> columns;
        while (true) {
            std::string col = expectIdentifier();
            consume(TokenType::INT);
            columns.push_back(col);
            if (!match(TokenType::COMMA)) break;
        }
        consume(TokenType::RPAREN);
        return Statement{CreateTableStmt{name, columns}};
    }

    if (m_pos < m_tokens.size() && m_tokens[m_pos].type == TokenType::INDEX) {
        consume(TokenType::INDEX);
        consume(TokenType::ON);
        std::string table = expectIdentifier();
        consume(TokenType::LPAREN);
        std::string column = expectIdentifier();
        consume(TokenType::RPAREN);
        return Statement{CreateIndexStmt{table, column}};
    }

    throw std::runtime_error("expected TABLE or INDEX after CREATE");
}

Statement Parser::parseDrop() {
    consume(TokenType::DROP);
    consume(TokenType::TABLE);
    std::string name = expectIdentifier();
    return Statement{DropTableStmt{name}};
}

Statement Parser::parseInsert() {
    consume(TokenType::INSERT);
    consume(TokenType::INTO);
    std::string table = expectIdentifier();
    consume(TokenType::VALUES);
    consume(TokenType::LPAREN);
    std::vector<int32_t> values;
    while (true) {
        Token t = consume(TokenType::INTEGER_LITERAL);
        values.push_back(std::stoi(t.text));
        if (!match(TokenType::COMMA)) break;
    }
    consume(TokenType::RPAREN);
    return Statement{InsertStmt{table, values}};
}

WhereCondition Parser::parseWhereCondition() {
    Token left = advance();
    std::string leftTable;
    std::string leftCol = left.text;

    if (m_pos < m_tokens.size() && m_tokens[m_pos].type == TokenType::DOT) {
        advance();
        leftTable = leftCol;
        leftCol = expectIdentifier();
    }

    Token opTok = advance();
    WhereCondition::Op op;
    switch (opTok.type) {
        case TokenType::EQ: op = WhereCondition::EQ; break;
        case TokenType::NEQ: op = WhereCondition::NE; break;
        case TokenType::LT: op = WhereCondition::LT; break;
        case TokenType::GT: op = WhereCondition::GT; break;
        case TokenType::LE: op = WhereCondition::LE; break;
        case TokenType::GE: op = WhereCondition::GE; break;
        default:
            throw std::runtime_error("expected comparison operator, got " +
                                     tokenTypeName(opTok.type));
    }

    Token right = advance();
    WhereCondition cond;
    cond.leftTable = leftTable;
    cond.leftColumn = leftCol;
    cond.op = op;

    if (right.type == TokenType::INTEGER_LITERAL) {
        cond.isValue = true;
        cond.value = std::stoi(right.text);
    } else if (right.type == TokenType::IDENTIFIER) {
        cond.isValue = false;
        cond.rightColumn = right.text;
        if (m_pos < m_tokens.size() && m_tokens[m_pos].type == TokenType::DOT) {
            advance();
            cond.rightTable = cond.rightColumn;
            cond.rightColumn = expectIdentifier();
        }
    } else {
        throw std::runtime_error("expected value or column in WHERE, got " +
                                 tokenTypeName(right.type));
    }

    return cond;
}

std::vector<WhereCondition> Parser::parseWhereClause() {
    consume(TokenType::WHERE);
    std::vector<WhereCondition> conditions;
    conditions.push_back(parseWhereCondition());
    while (m_pos < m_tokens.size() && m_tokens[m_pos].type == TokenType::AND) {
        advance();
        conditions.push_back(parseWhereCondition());
    }
    return conditions;
}

Statement Parser::parseSelect() {
    consume(TokenType::SELECT);

    SelectStmt sel;
    if (match(TokenType::STAR)) {
        sel.allColumns = true;
    } else {
        while (true) {
            std::string col = expectIdentifier();
            if (m_pos < m_tokens.size() && m_tokens[m_pos].type == TokenType::DOT) {
                advance();
                std::string tableName = col;
                col = expectIdentifier();
                col = tableName + "." + col;
            }
            sel.columns.push_back(col);
            if (!match(TokenType::COMMA)) break;
        }
    }

    consume(TokenType::FROM);
    // Parse the first table
    sel.tables.push_back(expectIdentifier());

    // Handle zero or more additional tables (either comma-separated or JOIN)
    while (true) {
        if (match(TokenType::COMMA)) {
            // Comma-separated table list (old-style join)
            sel.tables.push_back(expectIdentifier());
        } else if (match(TokenType::JOIN)) {
            // Explicit JOIN
            sel.tables.push_back(expectIdentifier());
            consume(TokenType::ON);
            // Parse the join condition (which is a WhereCondition)
            WhereCondition joinCond = parseWhereCondition();
            sel.conditions.push_back(joinCond);
        } else {
            break;
        }
    }

    // Handle WHERE clause (if any)
    if (m_pos < m_tokens.size() && m_tokens[m_pos].type == TokenType::WHERE) {
        auto whereConditions = parseWhereClause();
        sel.conditions.insert(sel.conditions.end(), whereConditions.begin(), whereConditions.end());
    }

    if (m_pos < m_tokens.size() && m_tokens[m_pos].type == TokenType::ORDER) {
        consume(TokenType::ORDER);
        consume(TokenType::BY);
        sel.orderByColumn = expectIdentifier();
        if (m_pos < m_tokens.size() && m_tokens[m_pos].type == TokenType::IDENTIFIER) {
            std::string dir = advance().text;
            if (dir == "DESC" || dir == "desc") {
                sel.orderAsc = false;
            }
        }
    }

    return Statement{std::move(sel)};
}

Statement Parser::parseDelete() {
    consume(TokenType::DELETE_);
    consume(TokenType::FROM);
    std::string table = expectIdentifier();

    DeleteStmt del;
    del.tableName = table;

    if (m_pos < m_tokens.size() && m_tokens[m_pos].type == TokenType::WHERE) {
        del.conditions = parseWhereClause();
    }

    return Statement{std::move(del)};
}

Statement Parser::parseUpdate() {
    consume(TokenType::UPDATE);
    UpdateStmt upd;
    upd.tableName = expectIdentifier();
    consume(TokenType::SET);
    upd.setColumn = expectIdentifier();
    consume(TokenType::EQ);
    Token val = consume(TokenType::INTEGER_LITERAL);
    upd.setValue = std::stoi(val.text);

    if (m_pos < m_tokens.size() && m_tokens[m_pos].type == TokenType::WHERE) {
        upd.conditions = parseWhereClause();
    }

    return Statement{std::move(upd)};
}

} // namespace aqbrdb::sql
