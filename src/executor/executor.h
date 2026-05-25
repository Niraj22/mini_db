#pragma once
#include "parser/parser.h"
#include "storage/storage.h"

class Executor {
public:
    Executor(Storage& storage, const std::string& dataDir);
    void execute(const Statement& stmt);

private:
    Storage&    m_storage;
    std::string m_dataDir;

    void execCreateTable(const Statement& stmt);
    void execDropTable  (const Statement& stmt);
    void execInsert     (const Statement& stmt);
    void execSelect     (const Statement& stmt);
    void execDelete     (const Statement& stmt);
    void execShowTables ();

    bool matchesWhere(const Row& row, const Table& table, const Condition& cond) const;
    void printTable  (const Table& table, const std::vector<Row>& rows) const;
};
