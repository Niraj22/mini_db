#include "storage.h"

void Storage::loadAll(const std::string& dataDir) {
    // TODO: scan dataDir for *.bin files and call loadTable() on each
}

bool Storage::createTable(const std::string& name, const std::vector<Column>& cols) {
    // TODO: add a new Table to m_tables, return false if name already exists
    return false;
}

bool Storage::dropTable(const std::string& name, const std::string& dataDir) {
    // TODO: remove from m_tables and delete the .bin file
    return false;
}

Table* Storage::getTable(const std::string& name) {
    // TODO: look up name in m_tables, return nullptr if not found
    return nullptr;
}

std::vector<std::string> Storage::tableNames() const {
    // TODO: return all keys from m_tables
    return {};
}

void Storage::saveTable(const Table& table, const std::string& dataDir) {
    // TODO: write table to dataDir/<table.name>.bin in binary format
}

Table Storage::loadTable(const std::string& filePath) {
    // TODO: read a .bin file and return a Table
    return {};
}
