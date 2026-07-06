#include "parser.h"
#include <stdexcept>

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
    switch (current().type) {
        case TokenType::CREATE: advance(); return parseCreate();
        case TokenType::DROP:   advance(); return parseDrop();
        case TokenType::INSERT: advance(); return parseInsert();
        case TokenType::SELECT: advance(); return parseSelect();
        case TokenType::UPDATE: advance(); return parseUpdate();
        case TokenType::DELETE: advance(); return parseDelete();
        case TokenType::SHOW:   advance(); return parseShow();
        default:
            throw std::runtime_error(
                "expected a command keyword (CREATE, INSERT, SELECT, UPDATE, "
                "DELETE, DROP, SHOW), got '" + current().value + "'");
    }
}

// Return the token the cursor is currently pointing at (without consuming it).
Token& Parser::current() {
    return m_tokens[m_pos];
}

// Return the current token and move the cursor forward by one. This is how we
// consume tokens as we recognise them. We never step past END_OF_INPUT so the
// cursor always points at a valid token.
Token& Parser::advance() {
    Token& tok = m_tokens[m_pos];
    if (!check(TokenType::END_OF_INPUT)) m_pos++;
    return tok;
}

// A quick yes/no test: is the current token of this type? Used to peek before
// deciding what to do (e.g. "is there a WHERE clause next?").
bool Parser::check(TokenType t) const {
    return m_tokens[m_pos].type == t;
}

// Like check(), but stricter: we *require* the current token to be type t.
// If it matches, consume and return it. If not, the input is malformed, so
// throw an error with the given message. Use this for tokens that must appear
// (e.g. the '(' after a table name in CREATE TABLE).
Token& Parser::expect(TokenType t, const std::string& msg) {
    if (!check(t)) {
        throw std::runtime_error(msg + " (got '" + current().value + "')");
    }
    return advance();
}

// Parse:  CREATE TABLE <name> (<col> <TYPE>, <col> <TYPE>, ...)
// Read the table name, then the parenthesised list of column definitions,
// filling stmt.tableName and stmt.columns.
Statement Parser::parseCreate() {
    Statement stmt;
    stmt.kind = StatementKind::CREATE_TABLE;

    expect(TokenType::TABLE, "expected TABLE after CREATE");
    stmt.tableName = expect(TokenType::IDENT, "expected table name").value;
    expect(TokenType::LPAREN, "expected '(' before column list");

    // Read one or more "<name> <TYPE>" pairs separated by commas.
    while (true) {
        ColumnDef col;
        col.name = expect(TokenType::IDENT, "expected column name").value;

        if (check(TokenType::TYPE_INT)) {
            col.type = "INT";
            advance();
        } else if (check(TokenType::TYPE_TEXT)) {
            col.type = "TEXT";
            advance();
        } else {
            throw std::runtime_error(
                "expected column type INT or TEXT (got '" + current().value + "')");
        }
        stmt.columns.push_back(col);

        if (check(TokenType::COMMA)) { advance(); continue; }
        break;
    }

    expect(TokenType::RPAREN, "expected ')' after column list");
    return stmt;
}

// Parse:  DROP TABLE <name>
// Just read the table name into stmt.tableName.
Statement Parser::parseDrop() {
    Statement stmt;
    stmt.kind = StatementKind::DROP_TABLE;

    expect(TokenType::TABLE, "expected TABLE after DROP");
    stmt.tableName = expect(TokenType::IDENT, "expected table name").value;
    return stmt;
}

// Parse:  INSERT INTO <name> VALUES (<v1>, <v2>, ...)
// Read the table name and the parenthesised list of values into stmt.values.
Statement Parser::parseInsert() {
    Statement stmt;
    stmt.kind = StatementKind::INSERT;

    expect(TokenType::INTO, "expected INTO after INSERT");
    stmt.tableName = expect(TokenType::IDENT, "expected table name").value;
    expect(TokenType::VALUES, "expected VALUES");
    expect(TokenType::LPAREN, "expected '(' before value list");

    // Read one or more literal values separated by commas.
    while (true) {
        if (check(TokenType::INT_LITERAL) || check(TokenType::TEXT_LITERAL)) {
            stmt.values.push_back(current().value);
            advance();
        } else {
            throw std::runtime_error(
                "expected a value (number or 'text'), got '" + current().value + "'");
        }

        if (check(TokenType::COMMA)) { advance(); continue; }
        break;
    }

    expect(TokenType::RPAREN, "expected ')' after value list");
    return stmt;
}

// Parse:  SELECT * FROM <name> [WHERE <col> <op> <value>]
// Read the table name; if a WHERE keyword follows, set stmt.hasWhere and fill
// stmt.where with the column, operator and value.
Statement Parser::parseSelect() {
    Statement stmt;
    stmt.kind = StatementKind::SELECT;

    expect(TokenType::STAR, "expected '*' after SELECT");
    expect(TokenType::FROM, "expected FROM");
    stmt.tableName = expect(TokenType::IDENT, "expected table name").value;

    if (check(TokenType::WHERE)) {
        advance();
        stmt.hasWhere = true;
        stmt.where = parseCondition();
    }
    return stmt;
}

// Parse:  UPDATE <name> SET <col> = <value> [, <col> = <value> ...] [WHERE ...]
// Read the table name, then one or more comma-separated column=value pairs into
// stmt.assignments. A WHERE clause is optional; without it, every row is updated.
Statement Parser::parseUpdate() {
    Statement stmt;
    stmt.kind = StatementKind::UPDATE;

    stmt.tableName = expect(TokenType::IDENT, "expected table name after UPDATE").value;
    expect(TokenType::SET, "expected SET after table name");

    // Read one or more "<column> = <value>" assignments separated by commas.
    while (true) {
        Assignment a;
        a.column = expect(TokenType::IDENT, "expected column name in SET").value;
        expect(TokenType::EQ, "expected '=' after column name in SET");

        if (check(TokenType::INT_LITERAL) || check(TokenType::TEXT_LITERAL)) {
            a.value = current().value;
            advance();
        } else {
            throw std::runtime_error(
                "expected a value (number or 'text') in SET, got '" + current().value + "'");
        }
        stmt.assignments.push_back(a);

        if (check(TokenType::COMMA)) { advance(); continue; }
        break;
    }

    // Optional WHERE: if absent, the executor updates all rows.
    if (check(TokenType::WHERE)) {
        advance();
        stmt.hasWhere = true;
        stmt.where = parseCondition();
    }
    return stmt;
}

// Parse:  DELETE FROM <name> WHERE <col> <op> <value>
// Read the table name and the WHERE condition into stmt.where.
Statement Parser::parseDelete() {
    Statement stmt;
    stmt.kind = StatementKind::DELETE;

    expect(TokenType::FROM, "expected FROM after DELETE");
    stmt.tableName = expect(TokenType::IDENT, "expected table name").value;
    expect(TokenType::WHERE, "DELETE requires a WHERE clause");
    stmt.hasWhere = true;
    stmt.where = parseCondition();
    return stmt;
}

// Parse:  SHOW TABLES
// No extra parts to read — just produce a SHOW_TABLES statement.
Statement Parser::parseShow() {
    Statement stmt;
    stmt.kind = StatementKind::SHOW_TABLES;

    expect(TokenType::TABLES, "expected TABLES after SHOW");
    return stmt;
}

// Parse a single WHERE condition: <column> <op> <value>.
// The operator is one of = != < > and the value is a literal.
Condition Parser::parseCondition() {
    Condition cond;
    cond.column = expect(TokenType::IDENT, "expected column name in WHERE").value;

    switch (current().type) {
        case TokenType::EQ:  cond.op = "=";  break;
        case TokenType::NEQ: cond.op = "!="; break;
        case TokenType::LT:  cond.op = "<";  break;
        case TokenType::GT:  cond.op = ">";  break;
        default:
            throw std::runtime_error(
                "expected a comparison operator (= != < >), got '" + current().value + "'");
    }
    advance();

    if (check(TokenType::INT_LITERAL) || check(TokenType::TEXT_LITERAL)) {
        cond.value = current().value;
        advance();
    } else {
        throw std::runtime_error(
            "expected a value after the operator, got '" + current().value + "'");
    }
    return cond;
}
