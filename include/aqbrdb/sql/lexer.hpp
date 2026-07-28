#ifndef AQBRDB_SQL_LEXER_HPP
#define AQBRDB_SQL_LEXER_HPP

#include <string>
#include <vector>
#include <optional>

namespace aqbrdb::sql {

enum class TokenType {
    CREATE, TABLE, INSERT, INTO, VALUES, SELECT, FROM, WHERE,
    ORDER, BY, SET, AND, OR, NOT, IN, ON, JOIN, INDEX, DROP,
    DELETE_, UPDATE,
    INT, AS, DISTINCT, ALL, TRUE, FALSE, NULL_, STAR,
    COMMA, LPAREN, RPAREN, SEMICOLON, DOT,
    EQ, NEQ, LT, GT, LE, GE,
    PLUS, MINUS,
    IDENTIFIER, INTEGER_LITERAL, STRING_LITERAL,
    END, INVALID
};

struct Token {
    TokenType type;
    std::string text;
    int line = 1;
    int column = 1;
};

class Lexer {
public:
    explicit Lexer(std::string input);

    Token next();
    const Token& peek();
    std::vector<Token> tokenize();

private:
    char advance();
    char peekChar(int offset = 0) const;
    void skipWhitespace();
    Token readIdentifierOrKeyword();
    Token readNumber();
    Token readString();
    Token readOperator();

    std::string m_input;
    size_t m_pos = 0;
    int m_line = 1;
    int m_column = 1;
    Token m_peeked;
    bool m_hasPeeked = false;
};

std::string tokenTypeName(TokenType type);

} // namespace aqbrdb::sql

#endif
