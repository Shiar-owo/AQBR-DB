#include "aqbrdb/sql/lexer.hpp"
#include <cctype>
#include <stdexcept>
#include <unordered_map>

namespace aqbrdb::sql {

static const std::unordered_map<std::string, TokenType> kKeywords = {
    {"CREATE", TokenType::CREATE},
    {"TABLE", TokenType::TABLE},
    {"INSERT", TokenType::INSERT},
    {"INTO", TokenType::INTO},
    {"VALUES", TokenType::VALUES},
    {"SELECT", TokenType::SELECT},
    {"FROM", TokenType::FROM},
    {"WHERE", TokenType::WHERE},
    {"ORDER", TokenType::ORDER},
    {"BY", TokenType::BY},
    {"SET", TokenType::SET},
    {"AND", TokenType::AND},
    {"OR", TokenType::OR},
    {"NOT", TokenType::NOT},
    {"IN", TokenType::IN},
    {"ON", TokenType::ON},
    {"JOIN", TokenType::JOIN},
    {"INDEX", TokenType::INDEX},
    {"DROP", TokenType::DROP},
    {"DELETE", TokenType::DELETE_},
    {"UPDATE", TokenType::UPDATE},
    {"INT", TokenType::INT},
    {"AS", TokenType::AS},
    {"DISTINCT", TokenType::DISTINCT},
    {"ALL", TokenType::ALL},
    {"TRUE", TokenType::TRUE},
    {"FALSE", TokenType::FALSE},
    {"NULL", TokenType::NULL_},
};

Lexer::Lexer(std::string input)
    : m_input(std::move(input))
{
}

char Lexer::advance() {
    if (m_pos >= m_input.size()) return '\0';
    char c = m_input[m_pos++];
    if (c == '\n') {
        m_line++;
        m_column = 1;
    } else {
        m_column++;
    }
    return c;
}

char Lexer::peekChar(int offset) const {
    size_t idx = m_pos + offset;
    return (idx < m_input.size()) ? m_input[idx] : '\0';
}

void Lexer::skipWhitespace() {
    while (m_pos < m_input.size()) {
        char c = m_input[m_pos];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            advance();
        } else if (c == '-' && peekChar(1) == '-') {
            while (m_pos < m_input.size() && m_input[m_pos] != '\n') advance();
        } else {
            break;
        }
    }
}

Token Lexer::readIdentifierOrKeyword() {
    size_t startCol = m_column;
    std::string text;
    while (m_pos < m_input.size() && (std::isalnum(peekChar()) || peekChar() == '_')) {
        text += advance();
    }
    auto it = kKeywords.find(text);
    TokenType type = (it != kKeywords.end()) ? it->second : TokenType::IDENTIFIER;
    return {type, text, m_line, startCol};
}

Token Lexer::readNumber() {
    size_t startCol = m_column;
    std::string text;
    while (m_pos < m_input.size() && std::isdigit(peekChar())) {
        text += advance();
    }
    return {TokenType::INTEGER_LITERAL, text, m_line, startCol};
}

Token Lexer::readString() {
    size_t startCol = m_column;
    advance();
    std::string text;
    while (m_pos < m_input.size() && peekChar() != '\'') {
        text += advance();
    }
    if (m_pos < m_input.size()) advance();
    return {TokenType::STRING_LITERAL, text, m_line, startCol};
}

Token Lexer::readOperator() {
    char c = advance();
    size_t startCol = m_column - 1;
    std::string text(1, c);

    if (c == '<' && peekChar() == '=') { advance(); text += '='; return {TokenType::LE, text, m_line, startCol}; }
    if (c == '<' && peekChar() == '>') { advance(); text += '>'; return {TokenType::NEQ, text, m_line, startCol}; }
    if (c == '>' && peekChar() == '=') { advance(); text += '='; return {TokenType::GE, text, m_line, startCol}; }
    if (c == '!' && peekChar() == '=') { advance(); text += '='; return {TokenType::NEQ, text, m_line, startCol}; }

    switch (c) {
        case '=': return {TokenType::EQ, text, m_line, startCol};
        case '<': return {TokenType::LT, text, m_line, startCol};
        case '>': return {TokenType::GT, text, m_line, startCol};
        case '+': return {TokenType::PLUS, text, m_line, startCol};
        case '-': return {TokenType::MINUS, text, m_line, startCol};
        case ',': return {TokenType::COMMA, text, m_line, startCol};
        case '(': return {TokenType::LPAREN, text, m_line, startCol};
        case ')': return {TokenType::RPAREN, text, m_line, startCol};
        case ';': return {TokenType::SEMICOLON, text, m_line, startCol};
        case '.': return {TokenType::DOT, text, m_line, startCol};
        case '*': return {TokenType::STAR, text, m_line, startCol};
        default: return {TokenType::INVALID, text, m_line, startCol};
    }
}

Token Lexer::next() {
    if (m_hasPeeked) {
        m_hasPeeked = false;
        return m_peeked;
    }
    skipWhitespace();
    if (m_pos >= m_input.size()) {
        return {TokenType::END, "", m_line, m_column};
    }
    char c = peekChar();
    if (std::isalpha(c) || c == '_') return readIdentifierOrKeyword();
    if (std::isdigit(c)) return readNumber();
    if (c == '\'') return readString();
    return readOperator();
}

const Token& Lexer::peek() {
    if (!m_hasPeeked) {
        m_peeked = next();
        m_hasPeeked = true;
    }
    return m_peeked;
}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> tokens;
    while (true) {
        Token t = next();
        tokens.push_back(t);
        if (t.type == TokenType::END) break;
    }
    return tokens;
}

std::string tokenTypeName(TokenType type) {
    switch (type) {
        case TokenType::CREATE: return "CREATE";
        case TokenType::TABLE: return "TABLE";
        case TokenType::INSERT: return "INSERT";
        case TokenType::INTO: return "INTO";
        case TokenType::VALUES: return "VALUES";
        case TokenType::SELECT: return "SELECT";
        case TokenType::FROM: return "FROM";
        case TokenType::WHERE: return "WHERE";
        case TokenType::ORDER: return "ORDER";
        case TokenType::BY: return "BY";
        case TokenType::SET: return "SET";
        case TokenType::AND: return "AND";
        case TokenType::OR: return "OR";
        case TokenType::NOT: return "NOT";
        case TokenType::IN: return "IN";
        case TokenType::ON: return "ON";
        case TokenType::JOIN: return "JOIN";
        case TokenType::INDEX: return "INDEX";
        case TokenType::DROP: return "DROP";
        case TokenType::DELETE_: return "DELETE";
        case TokenType::UPDATE: return "UPDATE";
        case TokenType::INT: return "INT";
        case TokenType::AS: return "AS";
        case TokenType::STAR: return "*";
        case TokenType::COMMA: return ",";
        case TokenType::LPAREN: return "(";
        case TokenType::RPAREN: return ")";
        case TokenType::SEMICOLON: return ";";
        case TokenType::DOT: return ".";
        case TokenType::EQ: return "=";
        case TokenType::NEQ: return "<>";
        case TokenType::LT: return "<";
        case TokenType::GT: return ">";
        case TokenType::LE: return "<=";
        case TokenType::GE: return ">=";
        case TokenType::IDENTIFIER: return "IDENTIFIER";
        case TokenType::INTEGER_LITERAL: return "INTEGER";
        case TokenType::STRING_LITERAL: return "STRING";
        case TokenType::END: return "EOF";
        default: return "INVALID";
    }
}

} // namespace aqbrdb::sql
