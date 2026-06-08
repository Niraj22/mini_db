// ---------------------------------------------------------------------------
// parser_demo — a standalone driver for the PARSER stage only.
//
// In the real program the parser gets its tokens from the Lexer and hands its
// Statement to the Executor. Both of those are still stubs, so to demo *just*
// the parser we build token streams by hand (exactly what the Lexer will
// eventually produce) and print the Statement the parser builds from them.
//
// Build:  see CMakeLists.txt (target `parser_demo`).
// Run:    ./parser_demo
// ---------------------------------------------------------------------------
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "lexer/lexer.h"   // for the Token / TokenType definitions
#include "parser/parser.h"

// Short aliases so the hand-written token lists below stay readable.
using TT = TokenType;
static Token T(TT type, std::string value = "") { return Token{type, std::move(value)}; }

// --- pretty-printing the parsed Statement ---------------------------------

static const char* kindName(StatementKind k) {
    switch (k) {
        case StatementKind::CREATE_TABLE: return "CREATE_TABLE";
        case StatementKind::DROP_TABLE:   return "DROP_TABLE";
        case StatementKind::INSERT:       return "INSERT";
        case StatementKind::SELECT:       return "SELECT";
        case StatementKind::DELETE:       return "DELETE";
        case StatementKind::SHOW_TABLES:  return "SHOW_TABLES";
    }
    return "?";
}

static void printStatement(const Statement& s) {
    std::cout << "  kind      : " << kindName(s.kind) << "\n";
    if (!s.tableName.empty())
        std::cout << "  table     : " << s.tableName << "\n";

    if (!s.columns.empty()) {
        std::cout << "  columns   : ";
        for (size_t i = 0; i < s.columns.size(); ++i)
            std::cout << (i ? ", " : "") << s.columns[i].name << ' ' << s.columns[i].type;
        std::cout << "\n";
    }
    if (!s.values.empty()) {
        std::cout << "  values    : ";
        for (size_t i = 0; i < s.values.size(); ++i)
            std::cout << (i ? ", " : "") << s.values[i];
        std::cout << "\n";
    }
    if (s.hasWhere) {
        std::cout << "  where     : " << s.where.column << ' '
                  << s.where.op << ' ' << s.where.value << "\n";
    }
}

// Run one token stream through the parser and show the result (or the error).
static void run(const std::string& label, const std::vector<Token>& tokens) {
    std::cout << "=== " << label << " ===\n";
    try {
        Parser parser(tokens);
        Statement stmt = parser.parse();
        printStatement(stmt);
    } catch (const std::exception& e) {
        std::cout << "  SYNTAX ERROR: " << e.what() << "\n";
    }
    std::cout << "\n";
}

int main() {
    // CREATE TABLE users (id INT, name TEXT)
    run("CREATE TABLE users (id INT, name TEXT)", {
        T(TT::CREATE, "CREATE"), T(TT::TABLE, "TABLE"), T(TT::IDENT, "users"),
        T(TT::LPAREN, "("),
        T(TT::IDENT, "id"),   T(TT::TYPE_INT, "INT"),  T(TT::COMMA, ","),
        T(TT::IDENT, "name"), T(TT::TYPE_TEXT, "TEXT"),
        T(TT::RPAREN, ")"),
        T(TT::END_OF_INPUT, ""),
    });

    // INSERT INTO users VALUES (1, 'Ada')
    run("INSERT INTO users VALUES (1, 'Ada')", {
        T(TT::INSERT, "INSERT"), T(TT::INTO, "INTO"), T(TT::IDENT, "users"),
        T(TT::VALUES, "VALUES"), T(TT::LPAREN, "("),
        T(TT::INT_LITERAL, "1"), T(TT::COMMA, ","), T(TT::TEXT_LITERAL, "Ada"),
        T(TT::RPAREN, ")"),
        T(TT::END_OF_INPUT, ""),
    });

    // SELECT * FROM users
    run("SELECT * FROM users", {
        T(TT::SELECT, "SELECT"), T(TT::STAR, "*"), T(TT::FROM, "FROM"),
        T(TT::IDENT, "users"),
        T(TT::END_OF_INPUT, ""),
    });

    // SELECT * FROM users WHERE id = 1
    run("SELECT * FROM users WHERE id = 1", {
        T(TT::SELECT, "SELECT"), T(TT::STAR, "*"), T(TT::FROM, "FROM"),
        T(TT::IDENT, "users"),
        T(TT::WHERE, "WHERE"), T(TT::IDENT, "id"), T(TT::EQ, "="),
        T(TT::INT_LITERAL, "1"),
        T(TT::END_OF_INPUT, ""),
    });

    // DELETE FROM users WHERE name = 'Linus'
    run("DELETE FROM users WHERE name = 'Linus'", {
        T(TT::DELETE, "DELETE"), T(TT::FROM, "FROM"), T(TT::IDENT, "users"),
        T(TT::WHERE, "WHERE"), T(TT::IDENT, "name"), T(TT::EQ, "="),
        T(TT::TEXT_LITERAL, "Linus"),
        T(TT::END_OF_INPUT, ""),
    });

    // SHOW TABLES
    run("SHOW TABLES", {
        T(TT::SHOW, "SHOW"), T(TT::TABLES, "TABLES"),
        T(TT::END_OF_INPUT, ""),
    });

    // --- an intentionally broken query, to show error handling ---
    // CREATE TABLE users (id INT,   <-- missing ')'
    run("CREATE TABLE users (id INT   [broken: missing ')']", {
        T(TT::CREATE, "CREATE"), T(TT::TABLE, "TABLE"), T(TT::IDENT, "users"),
        T(TT::LPAREN, "("),
        T(TT::IDENT, "id"), T(TT::TYPE_INT, "INT"),
        T(TT::END_OF_INPUT, ""),
    });

    return 0;
}
