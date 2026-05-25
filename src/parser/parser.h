#pragma once
#include <string>
#include <vector>
#include "lexer/lexer.h"

enum class StatementKind {
    CREATE_TABLE,
    DROP_TABLE,
    INSERT,
    SELECT,
    DELETE,
    SHOW_TABLES
};

struct ColumnDef {
    std::string name;
    std::string type;   // "INT" or "TEXT"
};

struct Condition {
    std::string column;
    std::string op;     // "=", "!=", "<", ">"
    std::string value;
};

struct Statement {
    StatementKind            kind;
    std::string              tableName;
    std::vector<ColumnDef>   columns;   // CREATE TABLE
    std::vector<std::string> values;    // INSERT
    bool                     hasWhere = false;
    Condition                where;
};

class Parser {
public:
    explicit Parser(const std::vector<Token>& tokens);
    Statement parse();

private:
    std::vector<Token> m_tokens;
    size_t             m_pos;

    Token& current();
    Token& advance();
    bool   check(TokenType t) const;
    Token& expect(TokenType t, const std::string& msg);

    Statement parseCreate();
    Statement parseDrop();
    Statement parseInsert();
    Statement parseSelect();
    Statement parseDelete();
    Statement parseShow();
};
