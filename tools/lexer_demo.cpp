// ---------------------------------------------------------------------------
// lexer_demo — a driver for the integrated LEXER -> PARSER stages.
//
// Where parser_demo feeds the parser hand-built token lists, this driver starts
// from raw SQL *text* and runs it through the real pipeline:
//
//     text --[Lexer]--> tokens --[Parser]--> Statement
//
// For each query it prints the token stream the Lexer produced and then the
// Statement the Parser built from it, so you can see both stages working
// together. The Executor stage is still a stub, so we stop at the Statement.
//
// Build:  see CMakeLists.txt (target `lexer_demo`).
// Run:    ./lexer_demo
// ---------------------------------------------------------------------------
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "lexer/lexer.h"
#include "parser/parser.h"

// --- pretty-printing tokens ------------------------------------------------

static const char* tokenName(TokenType t) {
    switch (t) {
        case TokenType::CREATE:        return "CREATE";
        case TokenType::DROP:          return "DROP";
        case TokenType::INSERT:        return "INSERT";
        case TokenType::INTO:          return "INTO";
        case TokenType::VALUES:        return "VALUES";
        case TokenType::SELECT:        return "SELECT";
        case TokenType::FROM:          return "FROM";
        case TokenType::WHERE:         return "WHERE";
        case TokenType::DELETE:        return "DELETE";
        case TokenType::SHOW:          return "SHOW";
        case TokenType::TABLES:        return "TABLES";
        case TokenType::TABLE:         return "TABLE";
        case TokenType::UPDATE:        return "UPDATE";
        case TokenType::SET:           return "SET";
        case TokenType::TYPE_INT:      return "TYPE_INT";
        case TokenType::TYPE_TEXT:     return "TYPE_TEXT";
        case TokenType::EQ:            return "EQ";
        case TokenType::NEQ:           return "NEQ";
        case TokenType::LT:            return "LT";
        case TokenType::GT:            return "GT";
        case TokenType::LPAREN:        return "LPAREN";
        case TokenType::RPAREN:        return "RPAREN";
        case TokenType::COMMA:         return "COMMA";
        case TokenType::STAR:          return "STAR";
        case TokenType::IDENT:         return "IDENT";
        case TokenType::INT_LITERAL:   return "INT_LITERAL";
        case TokenType::TEXT_LITERAL:  return "TEXT_LITERAL";
        case TokenType::END_OF_INPUT:  return "END_OF_INPUT";
    }
    return "?";
}

static void printTokens(const std::vector<Token>& tokens) {
    std::cout << "  tokens    : ";
    for (size_t i = 0; i < tokens.size(); ++i) {
        if (i) std::cout << ' ';
        std::cout << tokenName(tokens[i].type);
        if (!tokens[i].value.empty()) std::cout << "(" << tokens[i].value << ")";
    }
    std::cout << "\n";
}

// --- pretty-printing the parsed Statement ----------------------------------

static const char* kindName(StatementKind k) {
    switch (k) {
        case StatementKind::CREATE_TABLE: return "CREATE_TABLE";
        case StatementKind::DROP_TABLE:   return "DROP_TABLE";
        case StatementKind::INSERT:       return "INSERT";
        case StatementKind::SELECT:       return "SELECT";
        case StatementKind::UPDATE:       return "UPDATE";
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

// Run one SQL string through the whole front-end and show each stage's output
// (or the error, whichever stage it comes from).
static void run(const std::string& sql) {
    std::cout << "=== " << sql << " ===\n";
    try {
        Lexer lexer(sql);
        std::vector<Token> tokens = lexer.tokenize();
        printTokens(tokens);

        Parser parser(tokens);
        Statement stmt = parser.parse();
        printStatement(stmt);
    } catch (const std::exception& e) {
        std::cout << "  ERROR: " << e.what() << "\n";
    }
    std::cout << "\n";
}

int main() {
    run("CREATE TABLE users (id INT, name TEXT)");
    run("INSERT INTO users VALUES (1, 'Ada')");
    run("SELECT * FROM users");
    run("SELECT * FROM users WHERE id = 1");
    run("select * from users where name != 'Linus'");  // case-insensitive keywords
    run("DELETE FROM users WHERE name = 'Linus'");
    run("DROP TABLE users");
    run("SHOW TABLES");

    // Error cases, exercised end-to-end:
    run("SELECT * FROM users WHERE id @ 1");   // bad character (lexer error)
    run("INSERT INTO users VALUES (1, 'Ada");  // unterminated string (lexer error)
    run("CREATE TABLE users (id INT");         // missing ')'  (parser error)

    return 0;
}
