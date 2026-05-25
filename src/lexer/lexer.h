#pragma once
#include <string>
#include <vector>

enum class TokenType {
    // Keywords
    CREATE, DROP, INSERT, INTO, VALUES,
    SELECT, FROM, WHERE, DELETE, SHOW, TABLES, TABLE,

    // Types
    TYPE_INT, TYPE_TEXT,

    // Operators
    EQ, NEQ, LT, GT,

    // Punctuation
    LPAREN, RPAREN, COMMA, STAR,

    // Literals / names
    IDENT, INT_LITERAL, TEXT_LITERAL,

    END_OF_INPUT
};

struct Token {
    TokenType   type;
    std::string value;
};

class Lexer {
public:
    explicit Lexer(const std::string& input);
    std::vector<Token> tokenize();

private:
    std::string m_input;
    size_t      m_pos;

    char  peek() const;
    char  advance();
    bool  isAtEnd() const;
    void  skipWhitespace();

    Token readIdentifierOrKeyword();
    Token readIntLiteral();
    Token readTextLiteral();
};
