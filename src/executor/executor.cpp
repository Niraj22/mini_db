#include "executor.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <stdexcept>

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
    switch (stmt.kind) {
        case StatementKind::CREATE_TABLE: execCreateTable(stmt); break;
        case StatementKind::DROP_TABLE:   execDropTable(stmt);   break;
        case StatementKind::INSERT:       execInsert(stmt);      break;
        case StatementKind::SELECT:       execSelect(stmt);      break;
        case StatementKind::UPDATE:       execUpdate(stmt);      break;
        case StatementKind::DELETE:       execDelete(stmt);      break;
        case StatementKind::SHOW_TABLES:  execShowTables();      break;
    }
}

// CREATE TABLE: ask Storage to create the table from stmt's columns. If it
// already exists, report an error; otherwise save it to disk and confirm.
void Executor::execCreateTable(const Statement& stmt) {
    // The parser produces ColumnDef; Storage stores Column. They hold the same
    // two fields, so copy them across.
    std::vector<Column> cols;
    for (const ColumnDef& def : stmt.columns) {
        cols.push_back({def.name, def.type});
    }

    if (!m_storage.createTable(stmt.tableName, cols)) {
        std::cout << "Error: table '" << stmt.tableName << "' already exists\n";
        return;
    }

    // Persist the new (empty) table so it survives a restart.
    m_storage.saveTable(*m_storage.getTable(stmt.tableName), m_dataDir);
    std::cout << "Table '" << stmt.tableName << "' created\n";
}

// DROP TABLE: ask Storage to drop the table (which also deletes its file).
// Report whether it actually existed.
void Executor::execDropTable(const Statement& stmt) {
    if (m_storage.dropTable(stmt.tableName, m_dataDir)) {
        std::cout << "Table '" << stmt.tableName << "' dropped\n";
    } else {
        std::cout << "Error: no such table '" << stmt.tableName << "'\n";
    }
}

// INSERT: find the target table, append stmt.values as a new row, then save
// the table so the change is persisted. Error if the table doesn't exist.
void Executor::execInsert(const Statement& stmt) {
    Table* table = m_storage.getTable(stmt.tableName);
    if (table == nullptr) {
        std::cout << "Error: no such table '" << stmt.tableName << "'\n";
        return;
    }

    // A row must supply exactly one value per column.
    if (stmt.values.size() != table->columns.size()) {
        std::cout << "Error: table '" << stmt.tableName << "' has "
                  << table->columns.size() << " columns, but " << stmt.values.size()
                  << " values were given\n";
        return;
    }

    table->rows.push_back(stmt.values);
    m_storage.saveTable(*table, m_dataDir);
    std::cout << "1 row inserted\n";
}

// SELECT: find the table, then gather the rows to show. If there's a WHERE
// clause, keep only rows where matchesWhere() is true; otherwise show all.
// Finally hand the chosen rows to printTable() to display them.
void Executor::execSelect(const Statement& stmt) {
    Table* table = m_storage.getTable(stmt.tableName);
    if (table == nullptr) {
        std::cout << "Error: no such table '" << stmt.tableName << "'\n";
        return;
    }

    std::vector<Row> chosen;
    for (const Row& row : table->rows) {
        if (!stmt.hasWhere || matchesWhere(row, *table, stmt.where)) {
            chosen.push_back(row);
        }
    }

    printTable(*table, chosen);
}

// DELETE: find the table and remove every row where matchesWhere() is true,
// then save the table. Error if the table doesn't exist.
// UPDATE: overwrite the named columns on every row that matches the WHERE (or
// every row if there's no WHERE), then persist. Mirrors DELETE's row scan but
// edits cells in place instead of dropping rows.
void Executor::execUpdate(const Statement& stmt) {
    Table* table = m_storage.getTable(stmt.tableName);
    if (table == nullptr) {
        std::cout << "Error: no such table '" << stmt.tableName << "'\n";
        return;
    }

    // Resolve each SET column to its index up front, so a bad column name fails
    // before we change anything (no half-applied update).
    std::vector<size_t> targets;
    for (const Assignment& a : stmt.assignments) {
        size_t idx = table->columns.size();
        for (size_t i = 0; i < table->columns.size(); ++i) {
            if (table->columns[i].name == a.column) { idx = i; break; }
        }
        if (idx == table->columns.size()) {
            std::cout << "Error: no such column '" << a.column << "'\n";
            return;
        }
        targets.push_back(idx);
    }

    // Apply the assignments to every matching row.
    size_t updated = 0;
    for (Row& row : table->rows) {
        if (stmt.hasWhere && !matchesWhere(row, *table, stmt.where)) {
            continue;
        }
        for (size_t k = 0; k < stmt.assignments.size(); ++k) {
            row[targets[k]] = stmt.assignments[k].value;
        }
        ++updated;
    }

    m_storage.saveTable(*table, m_dataDir);
    std::cout << updated << " row(s) updated\n";
}

void Executor::execDelete(const Statement& stmt) {
    Table* table = m_storage.getTable(stmt.tableName);
    if (table == nullptr) {
        std::cout << "Error: no such table '" << stmt.tableName << "'\n";
        return;
    }

    // Build the list of rows to KEEP: a row is deleted if there's no WHERE (so
    // all rows go) or if it matches the WHERE. Everything else is kept.
    const size_t before = table->rows.size();
    std::vector<Row> kept;
    for (const Row& row : table->rows) {
        bool deleted = !stmt.hasWhere || matchesWhere(row, *table, stmt.where);
        if (!deleted) {
            kept.push_back(row);
        }
    }
    table->rows = kept;

    m_storage.saveTable(*table, m_dataDir);
    std::cout << (before - table->rows.size()) << " row(s) deleted\n";
}

// SHOW TABLES: ask Storage for all table names and print them one per line.
void Executor::execShowTables() {
    std::vector<std::string> names = m_storage.tableNames();
    if (names.empty()) {
        std::cout << "(no tables)\n";
        return;
    }
    std::sort(names.begin(), names.end());   // map order is arbitrary; show sorted
    for (const std::string& name : names) {
        std::cout << name << "\n";
    }
}

// Helper used by SELECT and DELETE. Given one row and a condition like
// "id = 1", find which column the condition refers to, read that cell from the
// row, and compare it against the condition's value using the operator
// (=, !=, <, >). Return true if the row satisfies the condition.
bool Executor::matchesWhere(const Row& row, const Table& table, const Condition& cond) const {
    // Find which column the condition names, so we know which cell to compare.
    size_t idx = table.columns.size();
    for (size_t i = 0; i < table.columns.size(); ++i) {
        if (table.columns[i].name == cond.column) { idx = i; break; }
    }
    if (idx == table.columns.size()) {
        throw std::runtime_error("no such column: " + cond.column);
    }

    const std::string& cell = row[idx];
    const std::string& value = cond.value;

    // Equality works the same for INT and TEXT (compare the stored text).
    if (cond.op == "=")  return cell == value;
    if (cond.op == "!=") return cell != value;

    // Ordering: compare numerically for INT columns ("10" > "9"), but
    // lexicographically (dictionary order) for TEXT columns.
    if (table.columns[idx].type == "INT") {
        long long a = std::stoll(cell);
        long long b = std::stoll(value);
        if (cond.op == "<") return a < b;
        if (cond.op == ">") return a > b;
    } else {
        if (cond.op == "<") return cell < value;
        if (cond.op == ">") return cell > value;
    }

    throw std::runtime_error("unknown operator: " + cond.op);
}

// Helper that prints rows in a readable table: first the column names as a
// header, then each row's values lined up underneath. Column widths are sized
// to the widest value so the columns line up.
void Executor::printTable(const Table& table, const std::vector<Row>& rows) const {
    const size_t n = table.columns.size();

    // Each column is as wide as its widest entry (header or any cell).
    std::vector<size_t> width(n);
    for (size_t i = 0; i < n; ++i) {
        width[i] = table.columns[i].name.size();
    }
    for (const Row& row : rows) {
        for (size_t i = 0; i < n && i < row.size(); ++i) {
            width[i] = std::max(width[i], row[i].size());
        }
    }

    // Header row of column names.
    for (size_t i = 0; i < n; ++i) {
        std::cout << (i ? " | " : "")
                  << std::left << std::setw(static_cast<int>(width[i])) << table.columns[i].name;
    }
    std::cout << "\n";

    // A dashed separator under the header.
    for (size_t i = 0; i < n; ++i) {
        std::cout << (i ? "-+-" : "") << std::string(width[i], '-');
    }
    std::cout << "\n";

    // One line per row, each cell padded to its column width.
    for (const Row& row : rows) {
        for (size_t i = 0; i < n; ++i) {
            std::cout << (i ? " | " : "")
                      << std::left << std::setw(static_cast<int>(width[i]))
                      << (i < row.size() ? row[i] : std::string());
        }
        std::cout << "\n";
    }

    std::cout << "(" << rows.size() << (rows.size() == 1 ? " row)" : " rows)") << "\n";
}
