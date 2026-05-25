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
    void   loadAll(const std::string& dataDir);

    bool   createTable(const std::string& name, const std::vector<Column>& cols);
    bool   dropTable  (const std::string& name, const std::string& dataDir);

    Table* getTable   (const std::string& name);
    std::vector<std::string> tableNames() const;

    void  saveTable(const Table& table, const std::string& dataDir);
    Table loadTable(const std::string& filePath);

private:
    std::unordered_map<std::string, Table> m_tables;
};
