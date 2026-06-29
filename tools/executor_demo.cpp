// ---------------------------------------------------------------------------
// executor_demo — a driver that exercises the EXECUTOR stage in isolation.
//
// The full database (mini_db) runs text -> Lexer -> Parser -> Executor. This
// driver skips the lexer and parser and builds Statement structs *by hand* —
// exactly what the parser would have produced — then feeds each straight to
// Executor::execute(). That lets us test the executor's own logic (dispatch,
// matchesWhere, printTable, persistence) without typing SQL.
//
// It's the executor's counterpart to storage_demo (which hand-builds Tables).
// Output is whatever the executor prints for each command.
//
// Build:  see CMakeLists.txt (target `executor_demo`).
// Run:    ./executor_demo
// ---------------------------------------------------------------------------
#include <iostream>
#include <string>
#include <vector>

#include "executor/executor.h"
#include "parser/parser.h"
#include "storage/storage.h"

// --- small helpers to build Statements the way the parser would --------------

static Statement makeCreate(const std::string& table, const std::vector<ColumnDef>& cols) {
    Statement s;
    s.kind = StatementKind::CREATE_TABLE;
    s.tableName = table;
    s.columns = cols;
    return s;
}

static Statement makeInsert(const std::string& table, const std::vector<std::string>& values) {
    Statement s;
    s.kind = StatementKind::INSERT;
    s.tableName = table;
    s.values = values;
    return s;
}

static Statement makeSelect(const std::string& table) {
    Statement s;
    s.kind = StatementKind::SELECT;
    s.tableName = table;
    return s;
}

// SELECT ... WHERE <col> <op> <value>
static Statement makeSelectWhere(const std::string& table, const std::string& col,
                                 const std::string& op, const std::string& value) {
    Statement s = makeSelect(table);
    s.hasWhere = true;
    s.where = {col, op, value};
    return s;
}

static Statement makeDeleteWhere(const std::string& table, const std::string& col,
                                 const std::string& op, const std::string& value) {
    Statement s;
    s.kind = StatementKind::DELETE;
    s.tableName = table;
    s.hasWhere = true;
    s.where = {col, op, value};
    return s;
}

static Statement makeDrop(const std::string& table) {
    Statement s;
    s.kind = StatementKind::DROP_TABLE;
    s.tableName = table;
    return s;
}

static Statement makeShowTables() {
    Statement s;
    s.kind = StatementKind::SHOW_TABLES;
    return s;
}

// Run one statement through the executor under a labelled banner. A try/catch
// mirrors the REPL, so an error (e.g. a WHERE on a missing column) is printed
// instead of crashing the demo.
static void run(Executor& executor, const std::string& label, const Statement& stmt) {
    std::cout << "=== " << label << " ===\n";
    try {
        executor.execute(stmt);
    } catch (const std::exception& e) {
        std::cout << "Error: " << e.what() << "\n";
    }
    std::cout << "\n";
}

int main() {
    // The executor needs a Storage to act on and a directory to persist to. Use
    // a dedicated demo directory so we don't disturb the real database in data/.
    const std::string dataDir = "executor_demo_data";
    Storage  storage;
    storage.loadAll(dataDir);
    Executor executor(storage, dataDir);

    // CREATE TABLE users (id INT, name TEXT)
    run(executor, "CREATE TABLE users (id INT, name TEXT)",
        makeCreate("users", { {"id", "INT"}, {"name", "TEXT"} }));

    // Duplicate create should be rejected.
    run(executor, "CREATE TABLE users (...) again  [expect error]",
        makeCreate("users", { {"id", "INT"}, {"name", "TEXT"} }));

    // A few inserts.
    run(executor, "INSERT INTO users VALUES (1, 'Ada')",
        makeInsert("users", {"1", "Ada"}));
    run(executor, "INSERT INTO users VALUES (10, 'Grace')",
        makeInsert("users", {"10", "Grace"}));
    run(executor, "INSERT INTO users VALUES (2, 'Linus')",
        makeInsert("users", {"2", "Linus"}));

    // Wrong number of values for the table's columns  [expect error].
    run(executor, "INSERT INTO users VALUES (3)  [expect error: wrong column count]",
        makeInsert("users", {"3"}));

    // Insert into a table that doesn't exist  [expect error].
    run(executor, "INSERT INTO missing VALUES (1, 'x')  [expect error: no such table]",
        makeInsert("missing", {"1", "x"}));

    // SELECT everything.
    run(executor, "SELECT * FROM users", makeSelect("users"));

    // SELECT with a numeric WHERE on an INT column: id > 1 should match 10 and 2,
    // proving INT columns compare numerically (10 > 1, not the text order).
    run(executor, "SELECT * FROM users WHERE id > 1",
        makeSelectWhere("users", "id", ">", "1"));

    // SELECT with a text WHERE.
    run(executor, "SELECT * FROM users WHERE name = 'Ada'",
        makeSelectWhere("users", "name", "=", "Ada"));

    // WHERE on a column that doesn't exist  [expect error].
    run(executor, "SELECT * FROM users WHERE age > 1  [expect error: no such column]",
        makeSelectWhere("users", "age", ">", "1"));

    // DELETE a matching row, then show the result.
    run(executor, "DELETE FROM users WHERE id = 1", makeDeleteWhere("users", "id", "=", "1"));
    run(executor, "SELECT * FROM users  (after delete)", makeSelect("users"));

    // SHOW TABLES, then DROP, then SHOW again.
    run(executor, "SHOW TABLES", makeShowTables());
    run(executor, "DROP TABLE users", makeDrop("users"));
    run(executor, "SHOW TABLES  (after drop)", makeShowTables());

    return 0;
}
