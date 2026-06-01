#pragma once
#include <string>
#include <vector>
#include <unordered_map>

using Row = std::vector<std::string>;

struct Column {
    std::string name;
    std::string type;   // "INT" or "TEXT"
};

struct Table {
    std::string         name;
    std::vector<Column> columns;
    std::vector<Row>    rows;
};

class Storage {
public:
    /// Load every table found on disk into memory at startup.
    /// @param dataDir  Directory scanned for *.bin table files.
    void   loadAll(const std::string& dataDir);

    /// Create a new in-memory table.
    /// @param name  Table name (must be unique).
    /// @param cols  Column definitions for the table.
    /// @return  true if created, false if a table with @p name already exists.
    bool   createTable(const std::string& name, const std::vector<Column>& cols);

    /// Drop a table from memory and delete its backing file.
    /// @param name     Name of the table to drop.
    /// @param dataDir  Directory holding the table's .bin file.
    /// @return  true if the table existed and was removed, false otherwise.
    bool   dropTable  (const std::string& name, const std::string& dataDir);

    /// Look up a table by name.
    /// @param name  Name of the table to find.
    /// @return  Pointer to the table, or nullptr if no such table exists.
    Table* getTable   (const std::string& name);

    /// List the names of all tables currently in memory.
    /// @return  Vector of table names (unordered).
    std::vector<std::string> tableNames() const;

    /// Persist a table to disk as dataDir/<table.name>.bin.
    /// @param table    The table to write.
    /// @param dataDir  Destination directory for the .bin file.
    void  saveTable(const Table& table, const std::string& dataDir);

    /// Read a single table from a binary file.
    /// @param filePath  Path to the .bin file to read.
    /// @return  The reconstructed Table.
    Table loadTable(const std::string& filePath);

private:
    std::unordered_map<std::string, Table> m_tables;
};
