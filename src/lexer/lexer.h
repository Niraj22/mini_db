#pragma once
#include <string>
#include <vector>

enum class TokenType {
    // Keywords
    CREATE, DROP, INSERT, INTO, VALUES,
    SELECT, FROM, WHERE, DELETE, SHOW, TABLES, TABLE,
    UPDATE, SET,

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
    /// Construct a lexer over a single SQL input line.
    /// @param input  The raw query string to tokenize.
    explicit Lexer(const std::string& input);

    /// Scan the entire input and produce the token stream.
    /// @return  Tokens in order, terminated by an END_OF_INPUT token.
    std::vector<Token> tokenize();

private:
    std::string m_input;
    size_t      m_pos;

    /// Return the current character without consuming it.
    /// @return  The char at m_pos, or '\0' if at end of input.
    char  peek() const;

    /// Consume and return the current character, advancing m_pos by one.
    /// @return  The char that was at m_pos before advancing.
    char  advance();

    /// Test whether all input has been consumed.
    /// @return  true if m_pos is at or past the end of the input.
    bool  isAtEnd() const;

    /// Advance past any run of whitespace characters.
    void  skipWhitespace();

    /// Read an identifier or reserved keyword starting at m_pos.
    /// @return  A keyword token (e.g. SELECT) if the word is reserved,
    ///          otherwise an IDENT token holding the word.
    Token readIdentifierOrKeyword();

    /// Read a run of digits starting at m_pos.
    /// @return  An INT_LITERAL token holding the digit string.
    Token readIntLiteral();

    /// Read a single-quoted string literal starting at m_pos.
    /// @return  A TEXT_LITERAL token holding the unquoted contents.
    Token readTextLiteral();
};
