#include "storage.h"

// Storage is the part that remembers. It keeps every table in memory inside
// m_tables (a map from table name -> Table), and mirrors them to disk as .bin
// files so the data survives between runs. The Executor calls into here to
// create, find, change and delete tables.

// On startup, load every table that was saved in a previous run.
// Scan the data directory for files ending in .bin, call loadTable() on each,
// and add the result to m_tables so the tables are ready to query.
void Storage::loadAll(const std::string& dataDir) {
    // TODO: scan dataDir for *.bin files and call loadTable() on each
}

// Add a brand-new, empty table to memory.
// First check m_tables for the name: if it already exists, do nothing and
// return false (you can't create the same table twice). Otherwise build a
// Table from the name and columns, insert it, and return true.
bool Storage::createTable(const std::string& name, const std::vector<Column>& cols) {
    // TODO: add a new Table to m_tables, return false if name already exists
    return false;
}

// Remove a table completely: erase it from m_tables AND delete its .bin file
// from disk so it doesn't come back on the next loadAll(). Return false if
// there was no such table.
bool Storage::dropTable(const std::string& name, const std::string& dataDir) {
    // TODO: remove from m_tables and delete the .bin file
    return false;
}

// Find a table by name. Return a pointer to it so the caller can read or
// modify its rows in place. Return nullptr if the table doesn't exist — the
// caller should check for nullptr before using the result.
Table* Storage::getTable(const std::string& name) {
    // TODO: look up name in m_tables, return nullptr if not found
    return nullptr;
}

// Return the names of every table currently in memory (used by SHOW TABLES).
std::vector<std::string> Storage::tableNames() const {
    // TODO: return all keys from m_tables
    return {};
}

// Write one table to disk as dataDir/<table.name>.bin in a binary format.
// Called after any change (create / insert / delete) so the file on disk
// always matches what's in memory.
void Storage::saveTable(const Table& table, const std::string& dataDir) {
    // TODO: write table to dataDir/<table.name>.bin in binary format
}

// Read one .bin file back into a Table struct. This is the reverse of
// saveTable(): it decodes the same binary format and rebuilds the columns
// and rows. Used by loadAll() at startup.
Table Storage::loadTable(const std::string& filePath) {
    // TODO: read a .bin file and return a Table
    return {};
}
