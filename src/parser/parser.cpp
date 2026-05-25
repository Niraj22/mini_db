#include "parser.h"

Parser::Parser(const std::vector<Token>& tokens) : m_tokens(tokens), m_pos(0) {}

Statement Parser::parse() {
    // TODO: implement — dispatch to parseCreate, parseInsert, etc.
    return {};
}

Token& Parser::current() {
    // TODO: implement
    return m_tokens[m_pos];
}

Token& Parser::advance() {
    // TODO: implement
    return m_tokens[m_pos];
}

bool Parser::check(TokenType t) const {
    // TODO: implement
    return false;
}

Token& Parser::expect(TokenType t, const std::string& msg) {
    // TODO: implement
    return m_tokens[m_pos];
}

Statement Parser::parseCreate() {
    // TODO: implement
    return {};
}

Statement Parser::parseDrop() {
    // TODO: implement
    return {};
}

Statement Parser::parseInsert() {
    // TODO: implement
    return {};
}

Statement Parser::parseSelect() {
    // TODO: implement
    return {};
}

Statement Parser::parseDelete() {
    // TODO: implement
    return {};
}

Statement Parser::parseShow() {
    // TODO: implement
    return {};
}
