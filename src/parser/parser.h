#pragma once
#include <string>
#include <vector>
#include "lexer/lexer.h"

enum class StatementKind {
    CREATE_TABLE,
    DROP_TABLE,
    INSERT,
    SELECT,
    UPDATE,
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

struct Assignment {
    std::string column;
    std::string value;
};

struct Statement {
    StatementKind            kind;
    std::string              tableName;
    std::vector<ColumnDef>   columns;       // CREATE TABLE
    std::vector<std::string> values;        // INSERT
    std::vector<Assignment>  assignments;   // UPDATE ... SET
    bool                     hasWhere = false;
    Condition                where;
};

class Parser {
public:
    /// Construct a parser over a token stream produced by the Lexer.
    /// @param tokens  Tokens for a single statement, ending in END_OF_INPUT.
    explicit Parser(const std::vector<Token>& tokens);

    /// Parse the token stream into a single statement.
    /// @return  The parsed Statement (kind plus its fields).
    /// @throws  std::runtime_error on a syntax error.
    Statement parse();

private:
    std::vector<Token> m_tokens;
    size_t             m_pos;

    /// Return the current token without consuming it.
    /// @return  Reference to the token at m_pos.
    Token& current();

    /// Consume and return the current token, advancing m_pos by one.
    /// @return  Reference to the token that was at m_pos before advancing.
    Token& advance();

    /// Test whether the current token is of the given type.
    /// @param t  The token type to compare against.
    /// @return  true if current().type == t.
    bool   check(TokenType t) const;

    /// Require the current token to be of type @p t and consume it.
    /// @param t    The expected token type.
    /// @param msg  Error message used if the type does not match.
    /// @return  Reference to the consumed token.
    /// @throws  std::runtime_error with @p msg if the type does not match.
    Token& expect(TokenType t, const std::string& msg);

    /// Parse a CREATE TABLE statement (after the CREATE keyword).
    /// @return  A Statement with kind CREATE_TABLE.
    Statement parseCreate();

    /// Parse a DROP TABLE statement (after the DROP keyword).
    /// @return  A Statement with kind DROP_TABLE.
    Statement parseDrop();

    /// Parse an INSERT INTO ... VALUES statement (after the INSERT keyword).
    /// @return  A Statement with kind INSERT.
    Statement parseInsert();

    /// Parse a SELECT statement, including an optional WHERE clause.
    /// @return  A Statement with kind SELECT.
    Statement parseSelect();

    /// Parse an UPDATE ... SET statement, including an optional WHERE clause.
    /// @return  A Statement with kind UPDATE.
    Statement parseUpdate();

    /// Parse a DELETE statement, including an optional WHERE clause.
    /// @return  A Statement with kind DELETE.
    Statement parseDelete();

    /// Parse a SHOW TABLES statement (after the SHOW keyword).
    /// @return  A Statement with kind SHOW_TABLES.
    Statement parseShow();

    /// Parse a WHERE condition: <column> <op> <value>.
    /// @return  A Condition with the column name, operator and value filled in.
    /// @throws  std::runtime_error on a malformed condition.
    Condition parseCondition();
};
