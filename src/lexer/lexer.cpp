#include "lexer.h"

#include <cctype>
#include <stdexcept>
#include <unordered_map>

// The Lexer is the first stage of the pipeline. It walks the input string one
// character at a time and groups the characters into Tokens (a keyword, a
// number, a name, a symbol, ...). The parser then works with these tokens
// instead of raw text.

namespace {

// The reserved words, mapped to their token types. SQL keywords are matched
// case-insensitively, so we look words up after upper-casing them. Anything not
// in this table is an ordinary identifier (a table or column name).
const std::unordered_map<std::string, TokenType>& keywords() {
    static const std::unordered_map<std::string, TokenType> kw = {
        {"CREATE", TokenType::CREATE}, {"DROP",   TokenType::DROP},
        {"INSERT", TokenType::INSERT}, {"INTO",   TokenType::INTO},
        {"VALUES", TokenType::VALUES}, {"SELECT", TokenType::SELECT},
        {"FROM",   TokenType::FROM},   {"WHERE",  TokenType::WHERE},
        {"DELETE", TokenType::DELETE}, {"SHOW",   TokenType::SHOW},
        {"TABLES", TokenType::TABLES}, {"TABLE",  TokenType::TABLE},
        {"UPDATE", TokenType::UPDATE}, {"SET",    TokenType::SET},
        {"INT",    TokenType::TYPE_INT},
        {"TEXT",   TokenType::TYPE_TEXT},
    };
    return kw;
}

// Identifiers and keywords are made of letters, digits and underscores, and
// must start with a letter or underscore.
bool isIdentStart(char c) { return std::isalpha(static_cast<unsigned char>(c)) || c == '_'; }
bool isIdentPart (char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

}  // namespace

// Store the query and start the read position at the first character.
Lexer::Lexer(const std::string& input) : m_input(input), m_pos(0) {}

// Main entry point: scan the whole input and build the list of tokens.
// Loop until the end: skip whitespace, look at the current character, and
// decide which kind of token starts here (a letter -> identifier/keyword,
// a digit -> number, a quote -> text, otherwise an operator/punctuation).
// Finish by appending an END_OF_INPUT token so the parser knows where to stop.
std::vector<Token> Lexer::tokenize() {
    std::vector<Token> tokens;

    while (true) {
        skipWhitespace();
        if (isAtEnd()) break;

        char c = peek();

        // Words: identifiers and keywords.
        if (isIdentStart(c)) {
            tokens.push_back(readIdentifierOrKeyword());
            continue;
        }

        // Numbers.
        if (std::isdigit(static_cast<unsigned char>(c))) {
            tokens.push_back(readIntLiteral());
            continue;
        }

        // Single-quoted text.
        if (c == '\'') {
            tokens.push_back(readTextLiteral());
            continue;
        }

        // Operators and punctuation. Consume the character(s) and emit the
        // matching token.
        switch (c) {
            case '(': advance(); tokens.push_back({TokenType::LPAREN, "("}); break;
            case ')': advance(); tokens.push_back({TokenType::RPAREN, ")"}); break;
            case ',': advance(); tokens.push_back({TokenType::COMMA,  ","}); break;
            case '*': advance(); tokens.push_back({TokenType::STAR,   "*"}); break;
            case '=': advance(); tokens.push_back({TokenType::EQ,     "="}); break;
            case '<': advance(); tokens.push_back({TokenType::LT,     "<"}); break;
            case '>': advance(); tokens.push_back({TokenType::GT,     ">"}); break;
            case '!':
                advance();
                if (peek() != '=') {
                    throw std::runtime_error(
                        std::string("unexpected character '!' (did you mean '!='?)"));
                }
                advance();
                tokens.push_back({TokenType::NEQ, "!="});
                break;
            default:
                throw std::runtime_error(
                    std::string("unexpected character '") + c + "'");
        }
    }

    tokens.push_back({TokenType::END_OF_INPUT, ""});
    return tokens;
}

// Return the current character without moving forward, so we can "look ahead"
// and decide what to do. Return '\0' if there is nothing left to read.
char Lexer::peek() const {
    if (isAtEnd()) return '\0';
    return m_input[m_pos];
}

// Return the current character AND step the position forward by one, so the
// next call sees the following character. This is how we consume input.
char Lexer::advance() {
    return m_input[m_pos++];
}

// Have we read past the end of the input? Used to stop the scanning loops.
bool Lexer::isAtEnd() const {
    return m_pos >= m_input.size();
}

// Spaces, tabs and newlines have no meaning in SQL, so skip over any run of
// them until we reach the next real character.
void Lexer::skipWhitespace() {
    while (!isAtEnd() && std::isspace(static_cast<unsigned char>(peek()))) {
        advance();
    }
}

// Called when the current character is a letter. Keep reading letters/digits
// to collect the whole word, then check if that word is a reserved keyword
// (SELECT, FROM, ...). If it is, return that keyword token; otherwise it's the
// name of a table or column, so return an IDENT token.
Token Lexer::readIdentifierOrKeyword() {
    std::string word;
    while (!isAtEnd() && isIdentPart(peek())) {
        word += advance();
    }

    // Keywords are case-insensitive: match on an upper-cased copy, but keep the
    // original spelling for identifiers (table/column names are case-sensitive).
    std::string upper = word;
    for (char& ch : upper) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));

    auto it = keywords().find(upper);
    if (it != keywords().end()) {
        return {it->second, upper};
    }
    return {TokenType::IDENT, word};
}

// Called when the current character is a digit. Read all the digits in a row
// and return them as one INT_LITERAL token (e.g. the 42 in "VALUES (42)").
Token Lexer::readIntLiteral() {
    std::string number;
    while (!isAtEnd() && std::isdigit(static_cast<unsigned char>(peek()))) {
        number += advance();
    }
    return {TokenType::INT_LITERAL, number};
}

// Called when the current character is a single quote. Read everything up to
// the closing quote and return it as a TEXT_LITERAL (e.g. 'Ada'). The quotes
// themselves are not kept in the token's value.
Token Lexer::readTextLiteral() {
    advance();  // consume the opening quote

    std::string text;
    while (!isAtEnd() && peek() != '\'') {
        text += advance();
    }

    if (isAtEnd()) {
        throw std::runtime_error("unterminated text literal (missing closing quote)");
    }
    advance();  // consume the closing quote

    return {TokenType::TEXT_LITERAL, text};
}
