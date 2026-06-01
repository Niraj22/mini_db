#include "parser.h"

// The Parser is the second stage. It takes the flat list of tokens from the
// Lexer and figures out the *meaning*: which command this is and what its
// parts are. The result is a single Statement struct that the Executor runs.
// It reads tokens left-to-right using a small cursor (m_pos).

// Store the tokens and start the cursor at the first one.
Parser::Parser(const std::vector<Token>& tokens) : m_tokens(tokens), m_pos(0) {}

// Main entry point. Look at the first token to decide which kind of statement
// this is (CREATE, INSERT, SELECT, ...) and hand off to the matching helper.
// If the first token isn't a command keyword, that's a syntax error.
Statement Parser::parse() {
    // TODO: implement — dispatch to parseCreate, parseInsert, etc.
    return {};
}

// Return the token the cursor is currently pointing at (without consuming it).
Token& Parser::current() {
    // TODO: implement
    return m_tokens[m_pos];
}

// Return the current token and move the cursor forward by one. This is how we
// consume tokens as we recognise them.
Token& Parser::advance() {
    // TODO: implement
    return m_tokens[m_pos];
}

// A quick yes/no test: is the current token of this type? Used to peek before
// deciding what to do (e.g. "is there a WHERE clause next?").
bool Parser::check(TokenType t) const {
    // TODO: implement
    return false;
}

// Like check(), but stricter: we *require* the current token to be type t.
// If it matches, consume and return it. If not, the input is malformed, so
// throw an error with the given message. Use this for tokens that must appear
// (e.g. the '(' after a table name in CREATE TABLE).
Token& Parser::expect(TokenType t, const std::string& msg) {
    // TODO: implement
    return m_tokens[m_pos];
}

// Parse:  CREATE TABLE <name> (<col> <TYPE>, <col> <TYPE>, ...)
// Read the table name, then the parenthesised list of column definitions,
// filling stmt.tableName and stmt.columns.
Statement Parser::parseCreate() {
    // TODO: implement
    return {};
}

// Parse:  DROP TABLE <name>
// Just read the table name into stmt.tableName.
Statement Parser::parseDrop() {
    // TODO: implement
    return {};
}

// Parse:  INSERT INTO <name> VALUES (<v1>, <v2>, ...)
// Read the table name and the parenthesised list of values into stmt.values.
Statement Parser::parseInsert() {
    // TODO: implement
    return {};
}

// Parse:  SELECT * FROM <name> [WHERE <col> <op> <value>]
// Read the table name; if a WHERE keyword follows, set stmt.hasWhere and fill
// stmt.where with the column, operator and value.
Statement Parser::parseSelect() {
    // TODO: implement
    return {};
}

// Parse:  DELETE FROM <name> WHERE <col> <op> <value>
// Read the table name and the WHERE condition into stmt.where.
Statement Parser::parseDelete() {
    // TODO: implement
    return {};
}

// Parse:  SHOW TABLES
// No extra parts to read — just produce a SHOW_TABLES statement.
Statement Parser::parseShow() {
    // TODO: implement
    return {};
}
