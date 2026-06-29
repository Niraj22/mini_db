#include "storage.h"

#include <cstdint>
#include <filesystem>
#include <fstream>

// Storage is the part that remembers. It keeps every table in memory inside
// m_tables (a map from table name -> Table), and mirrors them to disk as .bin
// files so the data survives between runs. The Executor calls into here to
// create, find, change and delete tables.

namespace {

// The path of a table's backing file: data/<name>.bin.
std::string filePathFor(const std::string& dataDir, const std::string& name) {
    return dataDir + "/" + name + ".bin";
}

// --- serialization helpers (Table -> bytes) -------------------------------
// Everything we write to disk is built from these two. The whole format is just
// "lengths and counts as 4-byte numbers, text as a length followed by its bytes."

// Write a number as 4 raw bytes, used for lengths and counts.
void writeUint32(std::ostream& os, uint32_t value) {
    os.write(reinterpret_cast<const char*>(&value), sizeof(value));
}

// Write a string as its length (a uint32) followed by that many characters, so
// the reader knows exactly how many bytes to read back.
void writeString(std::ostream& os, const std::string& s) {
    writeUint32(os, static_cast<uint32_t>(s.size()));
    os.write(s.data(), static_cast<std::streamsize>(s.size()));
}

// --- deserialization helpers (bytes -> Table) -----------------------------
// The exact mirror of the writers above: read back in the same order and sizes
// that saveTable wrote, so the bytes line up.

// Read 4 bytes back into a number (the reverse of writeUint32).
uint32_t readUint32(std::istream& is) {
    uint32_t value = 0;
    is.read(reinterpret_cast<char*>(&value), sizeof(value));
    return value;
}

// Read a length-prefixed string: first the uint32 length, then that many bytes
// (the reverse of writeString).
std::string readString(std::istream& is) {
    uint32_t len = readUint32(is);
    std::string s(len, '\0');                                 // room for len chars
    is.read(&s[0], static_cast<std::streamsize>(len));
    return s;
}

}  // namespace

// On startup, load every table that was saved in a previous run.
// Scan the data directory for files ending in .bin, call loadTable() on each,
// and add the result to m_tables so the tables are ready to query.
void Storage::loadAll(const std::string& dataDir) {
    namespace fs = std::filesystem;

    // Nothing to load if the data directory doesn't exist yet (first ever run).
    if (!fs::exists(dataDir)) {
        return;
    }

    // Walk every file in the directory; load the ones ending in .bin and add the
    // reconstructed table to memory under its own name.
    for (const auto& entry : fs::directory_iterator(dataDir)) {
        if (entry.path().extension() == ".bin") {
            Table table = loadTable(entry.path().string());
            m_tables[table.name] = table;
        }
    }
}

// Add a brand-new, empty table to memory.
// First check m_tables for the name: if it already exists, do nothing and
// return false (you can't create the same table twice). Otherwise build a
// Table from the name and columns, insert it, and return true.
bool Storage::createTable(const std::string& name, const std::vector<Column>& cols) {
    // Refuse to create a table whose name is already taken: a CREATE TABLE on an
    // existing name is an error, not a silent overwrite.
    if (m_tables.count(name) != 0) {
        return false;
    }

    // Build a fresh table from the name and its columns, with no rows yet, and
    // store it in the map under its name. m_tables now owns this Table.
    m_tables[name] = Table{name, cols, {}};
    return true;
}

// Remove a table completely: erase it from m_tables AND delete its .bin file
// from disk so it doesn't come back on the next loadAll(). Return false if
// there was no such table.
bool Storage::dropTable(const std::string& name, const std::string& dataDir) {
    // If there's no such table in memory, there's nothing to drop.
    if (m_tables.erase(name) == 0) {
        return false;
    }

    // The table existed and is now gone from memory; also delete its backing
    // file so it doesn't come back on the next loadAll(). remove() quietly does
    // nothing if the file isn't there, which is fine.
    std::filesystem::remove(filePathFor(dataDir, name));
    return true;
}

// Find a table by name. Return a pointer to it so the caller can read or
// modify its rows in place. Return nullptr if the table doesn't exist — the
// caller should check for nullptr before using the result.
Table* Storage::getTable(const std::string& name) {
    // Look the name up in the map. find() returns an iterator: either pointing at
    // the matching entry, or equal to end() when there is no such table.
    auto it = m_tables.find(name);
    if (it == m_tables.end()) {
        return nullptr;
    }

    // it->second is the Table stored under this name. Return its address so the
    // caller can read AND modify the real table in place (e.g. append a row).
    return &it->second;
}

// Return the names of every table currently in memory (used by SHOW TABLES).
std::vector<std::string> Storage::tableNames() const {
    // Walk every entry in the map and collect its key (the table name) into a
    // list. The map is unordered, so the names come out in no particular order.
    std::vector<std::string> names;
    for (const auto& entry : m_tables) {
        names.push_back(entry.first);
    }
    return names;
}

// Write one table to disk as dataDir/<table.name>.bin in a binary format.
// Called after any change (create / insert / delete) so the file on disk
// always matches what's in memory.
void Storage::saveTable(const Table& table, const std::string& dataDir) {
    // Make sure the data directory exists first: ofstream will NOT create a
    // missing folder, it would just silently fail to open the file. create_
    // directories() makes the whole path (and does nothing if it already exists).
    std::filesystem::create_directories(dataDir);

    // Open (or create) the table's .bin file for writing in binary mode. binary
    // means "write the bytes exactly as given" — no text translation.
    std::ofstream out(filePathFor(dataDir, table.name), std::ios::binary);

    // 1. the table name.
    writeString(out, table.name);

    // 2. the columns: how many, then each one's name and type.
    writeUint32(out, static_cast<uint32_t>(table.columns.size()));
    for (const Column& col : table.columns) {
        writeString(out, col.name);
        writeString(out, col.type);
    }

    // 3. the rows: how many, then every value of every row. Each row has exactly
    // one value per column, so the reader knows how many to expect.
    writeUint32(out, static_cast<uint32_t>(table.rows.size()));
    for (const Row& row : table.rows) {
        for (const std::string& value : row) {
            writeString(out, value);
        }
    }
}

// Read one .bin file back into a Table struct. This is the reverse of
// saveTable(): it decodes the same binary format and rebuilds the columns
// and rows. Used by loadAll() at startup.
Table Storage::loadTable(const std::string& filePath) {
    // Open the .bin file for reading in binary mode.
    std::ifstream in(filePath, std::ios::binary);

    Table table;

    // 1. the table name.
    table.name = readString(in);

    // 2. the columns: read the count, then that many name/type pairs.
    uint32_t colCount = readUint32(in);
    for (uint32_t c = 0; c < colCount; ++c) {
        Column col;
        col.name = readString(in);
        col.type = readString(in);
        table.columns.push_back(col);
    }

    // 3. the rows: read the count, then for each row read one value per column.
    uint32_t rowCount = readUint32(in);
    for (uint32_t r = 0; r < rowCount; ++r) {
        Row row;
        for (uint32_t c = 0; c < colCount; ++c) {
            row.push_back(readString(in));
        }
        table.rows.push_back(row);
    }

    return table;
}
