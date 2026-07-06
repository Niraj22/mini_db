#pragma once
#include "parser/parser.h"
#include "storage/storage.h"

class Executor {
public:
    /// Construct an executor bound to a storage engine and data directory.
    /// @param storage  Storage engine used to read/write tables.
    /// @param dataDir  Directory where table files are persisted.
    Executor(Storage& storage, const std::string& dataDir);

    /// Run a parsed statement, dispatching to the matching handler.
    /// @param stmt  The statement to execute. Side effects (mutating
    ///              storage, persisting files, printing) depend on its kind.
    void execute(const Statement& stmt);

private:
    Storage&    m_storage;
    std::string m_dataDir;

    /// Handle CREATE TABLE: register the table and persist it.
    /// @param stmt  Statement of kind CREATE_TABLE.
    void execCreateTable(const Statement& stmt);

    /// Handle DROP TABLE: remove the table and delete its file.
    /// @param stmt  Statement of kind DROP_TABLE.
    void execDropTable  (const Statement& stmt);

    /// Handle INSERT: append a row to the target table and persist it.
    /// @param stmt  Statement of kind INSERT.
    void execInsert     (const Statement& stmt);

    /// Handle SELECT: print rows matching the optional WHERE clause.
    /// @param stmt  Statement of kind SELECT.
    void execSelect     (const Statement& stmt);

    /// Handle UPDATE: overwrite columns of matching rows and persist the table.
    /// @param stmt  Statement of kind UPDATE.
    void execUpdate     (const Statement& stmt);

    /// Handle DELETE: remove matching rows and persist the table.
    /// @param stmt  Statement of kind DELETE.
    void execDelete     (const Statement& stmt);

    /// Handle SHOW TABLES: print the names of all tables.
    void execShowTables ();

    /// Test whether a row satisfies a WHERE condition.
    /// @param row    The row to test.
    /// @param table  Table the row belongs to (used to resolve the column).
    /// @param cond   The condition (column, operator, value).
    /// @return  true if the row matches the condition.
    bool matchesWhere(const Row& row, const Table& table, const Condition& cond) const;

    /// Print rows in a formatted table with column headers.
    /// @param table  Table supplying the column headers.
    /// @param rows   The rows to print (e.g. a filtered subset).
    void printTable  (const Table& table, const std::vector<Row>& rows) const;
};
