#include "executor.h"

// The Executor is the third stage. It takes a finished Statement from the
// Parser and actually carries it out by talking to Storage: creating tables,
// inserting/deleting rows, and printing query results. It holds a reference to
// the shared Storage and the directory where tables are saved.

// Remember the storage engine and data directory to use for every command.
Executor::Executor(Storage& storage, const std::string& dataDir)
    : m_storage(storage), m_dataDir(dataDir) {}

// Main entry point. Look at stmt.kind and call the matching handler below.
// Think of this as a switch that turns a parsed command into a real action.
void Executor::execute(const Statement& stmt) {
    // TODO: dispatch to the right exec* method based on stmt.kind
}

// CREATE TABLE: ask Storage to create the table from stmt's columns. If it
// already exists, report an error; otherwise save it to disk and confirm.
void Executor::execCreateTable(const Statement& stmt) {
    // TODO: implement
}

// DROP TABLE: ask Storage to drop the table (which also deletes its file).
// Report whether it actually existed.
void Executor::execDropTable(const Statement& stmt) {
    // TODO: implement
}

// INSERT: find the target table, append stmt.values as a new row, then save
// the table so the change is persisted. Error if the table doesn't exist.
void Executor::execInsert(const Statement& stmt) {
    // TODO: implement
}

// SELECT: find the table, then gather the rows to show. If there's a WHERE
// clause, keep only rows where matchesWhere() is true; otherwise show all.
// Finally hand the chosen rows to printTable() to display them.
void Executor::execSelect(const Statement& stmt) {
    // TODO: implement
}

// DELETE: find the table and remove every row where matchesWhere() is true,
// then save the table. Error if the table doesn't exist.
void Executor::execDelete(const Statement& stmt) {
    // TODO: implement
}

// SHOW TABLES: ask Storage for all table names and print them one per line.
void Executor::execShowTables() {
    // TODO: implement
}

// Helper used by SELECT and DELETE. Given one row and a condition like
// "id = 1", find which column the condition refers to, read that cell from the
// row, and compare it against the condition's value using the operator
// (=, !=, <, >). Return true if the row satisfies the condition.
bool Executor::matchesWhere(const Row& row, const Table& table, const Condition& cond) const {
    // TODO: implement
    return false;
}

// Helper that prints rows in a readable table: first the column names as a
// header, then each row's values lined up underneath.
void Executor::printTable(const Table& table, const std::vector<Row>& rows) const {
    // TODO: implement
}
