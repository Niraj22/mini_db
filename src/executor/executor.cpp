#include "executor.h"

Executor::Executor(Storage& storage, const std::string& dataDir)
    : m_storage(storage), m_dataDir(dataDir) {}

void Executor::execute(const Statement& stmt) {
    // TODO: dispatch to the right exec* method based on stmt.kind
}

void Executor::execCreateTable(const Statement& stmt) {
    // TODO: implement
}

void Executor::execDropTable(const Statement& stmt) {
    // TODO: implement
}

void Executor::execInsert(const Statement& stmt) {
    // TODO: implement
}

void Executor::execSelect(const Statement& stmt) {
    // TODO: implement
}

void Executor::execDelete(const Statement& stmt) {
    // TODO: implement
}

void Executor::execShowTables() {
    // TODO: implement
}

bool Executor::matchesWhere(const Row& row, const Table& table, const Condition& cond) const {
    // TODO: implement
    return false;
}

void Executor::printTable(const Table& table, const std::vector<Row>& rows) const {
    // TODO: implement
}
