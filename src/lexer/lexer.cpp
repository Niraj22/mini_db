#include "lexer.h"

// The Lexer is the first stage of the pipeline. It walks the input string one
// character at a time and groups the characters into Tokens (a keyword, a
// number, a name, a symbol, ...). The parser then works with these tokens
// instead of raw text.

// Store the query and start the read position at the first character.
Lexer::Lexer(const std::string& input) : m_input(input), m_pos(0) {}

// Main entry point: scan the whole input and build the list of tokens.
// Loop until the end: skip whitespace, look at the current character, and
// decide which kind of token starts here (a letter -> identifier/keyword,
// a digit -> number, a quote -> text, otherwise an operator/punctuation).
// Finish by appending an END_OF_INPUT token so the parser knows where to stop.
std::vector<Token> Lexer::tokenize() {
    // TODO: implement
    return {};
}

// Return the current character without moving forward, so we can "look ahead"
// and decide what to do. Return '\0' if there is nothing left to read.
char Lexer::peek() const {
    // TODO: implement
    return '\0';
}

// Return the current character AND step the position forward by one, so the
// next call sees the following character. This is how we consume input.
char Lexer::advance() {
    // TODO: implement
    return '\0';
}

// Have we read past the end of the input? Used to stop the scanning loops.
bool Lexer::isAtEnd() const {
    // TODO: implement
    return true;
}

// Spaces, tabs and newlines have no meaning in SQL, so skip over any run of
// them until we reach the next real character.
void Lexer::skipWhitespace() {
    // TODO: implement
}

// Called when the current character is a letter. Keep reading letters/digits
// to collect the whole word, then check if that word is a reserved keyword
// (SELECT, FROM, ...). If it is, return that keyword token; otherwise it's the
// name of a table or column, so return an IDENT token.
Token Lexer::readIdentifierOrKeyword() {
    // TODO: implement
    return {TokenType::END_OF_INPUT, ""};
}

// Called when the current character is a digit. Read all the digits in a row
// and return them as one INT_LITERAL token (e.g. the 42 in "VALUES (42)").
Token Lexer::readIntLiteral() {
    // TODO: implement
    return {TokenType::END_OF_INPUT, ""};
}

// Called when the current character is a single quote. Read everything up to
// the closing quote and return it as a TEXT_LITERAL (e.g. 'Ada'). The quotes
// themselves are not kept in the token's value.
Token Lexer::readTextLiteral() {
    // TODO: implement
    return {TokenType::END_OF_INPUT, ""};
}
