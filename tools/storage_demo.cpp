// ---------------------------------------------------------------------------
// storage_demo — a driver to exercise the STORAGE layer directly.
//
// Where the other demos stop at a parsed Statement, this one talks straight to
// Storage: it creates tables in memory, looks them up, lists them, and (once
// the disk functions are filled in) saves them to .bin files and loads them
// back. It builds Tables by hand instead of going through the SQL pipeline, so
// it tests Storage in isolation.
//
// Build:  see CMakeLists.txt (target `storage_demo`).
// Run:    ./storage_demo
// ---------------------------------------------------------------------------
#include <iostream>
#include <string>
#include <vector>

#include "storage/storage.h"

// --- pretty-printing a Table ----------------------------------------------

static void printTable(const Table* t) {
    if (t == nullptr) {
        std::cout << "  (no such table)\n";
        return;
    }
    std::cout << "  table " << t->name << " — columns: ";
    for (size_t i = 0; i < t->columns.size(); ++i)
        std::cout << (i ? ", " : "") << t->columns[i].name << ' ' << t->columns[i].type;
    std::cout << "\n";
    for (const Row& row : t->rows) {
        std::cout << "    row: ";
        for (size_t i = 0; i < row.size(); ++i)
            std::cout << (i ? " | " : "") << row[i];
        std::cout << "\n";
    }
    if (t->rows.empty()) std::cout << "    (no rows)\n";
}

int main() {
    Storage storage;

    // 1. createTable -------------------------------------------------------
    std::cout << "=== createTable ===\n";
    std::vector<Column> userCols = { {"id", "INT"}, {"name", "TEXT"} };
    std::cout << "  create users : " << (storage.createTable("users", userCols) ? "true" : "false") << "\n";
    std::cout << "  create users again : " << (storage.createTable("users", userCols) ? "true" : "false")
              << "  (expect false — duplicate)\n";
    storage.createTable("posts", { {"id", "INT"}, {"title", "TEXT"} });

    // Put a couple of rows into users so there's something to see / save later.
    Table* users = storage.getTable("users");
    if (users) {
        users->rows.push_back({"1", "Ada"});
        users->rows.push_back({"2", "Linus"});
    }

    // 2. getTable ----------------------------------------------------------
    std::cout << "\n=== getTable ===\n";
    printTable(storage.getTable("users"));
    printTable(storage.getTable("missing"));   // expect (no such table)

    // 3. tableNames --------------------------------------------------------
    std::cout << "\n=== tableNames ===\n  ";
    for (const std::string& n : storage.tableNames()) std::cout << n << "  ";
    std::cout << "\n";

    // 4. saveTable ---------------------------------------------------------
    std::cout << "\n=== saveTable ===\n";
    storage.saveTable(*storage.getTable("users"), "data");
    storage.saveTable(*storage.getTable("posts"), "data");
    std::cout << "  wrote data/users.bin and data/posts.bin\n";

    // 5. loadTable ---------------------------------------------------------
    // Read the file straight back into a fresh Table — it should match what we
    // saved, proving the save/load round-trip works.
    std::cout << "\n=== loadTable (round-trip) ===\n";
    Table reloaded = storage.loadTable("data/users.bin");
    printTable(&reloaded);

    // 6. loadAll -----------------------------------------------------------
    // A brand-new Storage that knows nothing — loadAll should refill it from the
    // .bin files on disk, exactly like a fresh program start would.
    std::cout << "\n=== loadAll (simulating a restart) ===\n";
    Storage restarted;
    restarted.loadAll("data");
    std::cout << "  tables found on disk: ";
    for (const std::string& n : restarted.tableNames()) std::cout << n << "  ";
    std::cout << "\n";
    printTable(restarted.getTable("users"));

    // 7. dropTable ---------------------------------------------------------
    std::cout << "\n=== dropTable ===\n";
    std::cout << "  drop posts   : " << (restarted.dropTable("posts", "data") ? "true" : "false") << "\n";
    std::cout << "  drop posts   : " << (restarted.dropTable("posts", "data") ? "true" : "false")
              << "  (expect false — already gone)\n";
    std::cout << "  remaining    : ";
    for (const std::string& n : restarted.tableNames()) std::cout << n << "  ";
    std::cout << "\n";

    return 0;
}
