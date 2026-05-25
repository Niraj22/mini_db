#include "lexer.h"

Lexer::Lexer(const std::string& input) : m_input(input), m_pos(0) {}

std::vector<Token> Lexer::tokenize() {
    // TODO: implement
    return {};
}

char Lexer::peek() const {
    // TODO: implement
    return '\0';
}

char Lexer::advance() {
    // TODO: implement
    return '\0';
}

bool Lexer::isAtEnd() const {
    // TODO: implement
    return true;
}

void Lexer::skipWhitespace() {
    // TODO: implement
}

Token Lexer::readIdentifierOrKeyword() {
    // TODO: implement
    return {TokenType::END_OF_INPUT, ""};
}

Token Lexer::readIntLiteral() {
    // TODO: implement
    return {TokenType::END_OF_INPUT, ""};
}

Token Lexer::readTextLiteral() {
    // TODO: implement
    return {TokenType::END_OF_INPUT, ""};
}
