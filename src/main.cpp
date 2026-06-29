#include <iostream>
#include <string>

#include "lexer/lexer.h"
#include "parser/parser.h"
#include "storage/storage.h"
#include "executor/executor.h"

// Program entry point. This runs the REPL: a loop that Reads a line, Evaluates
// it (runs it through the pipeline), Prints the result, and Loops again — the
// classic "Read-Eval-Print Loop" you see in interactive tools.
int main() {
    std::string line;

    // The data directory where tables are persisted as .bin files. Create the
    // Storage and Executor once, before the loop, so they live for the whole
    // session. loadAll() brings back any tables saved in previous runs.
    const std::string dataDir = "data";
    Storage  storage;
    storage.loadAll(dataDir);
    Executor executor(storage, dataDir);

    while (true) {
        // Print the prompt and read one line of input from the user.
        std::cout << "mini_db> ";
        if (!std::getline(std::cin, line)) break;  // stop on Ctrl-D / end of input

        if (line.empty()) continue;  // ignore blank lines

        // Meta commands start with '.' and are handled here, not as SQL.
        if (line == ".exit") {
            std::cout << "Bye!\n";
            break;
        }
        if (line == ".help") {
            std::cout << "Commands: CREATE TABLE, INSERT, SELECT, DELETE, DROP TABLE, "
                         "SHOW TABLES\nMeta: .help  .exit\n";
            continue;
        }

        // The pipeline: text -> tokens -> Statement -> action. Any stage may
        // throw on bad input; the try/catch turns that into a printed error
        // instead of crashing the REPL, so the loop keeps going.
        try {
            Lexer  lexer(line);                 // 1. text   -> tokens
            std::vector<Token> tokens = lexer.tokenize();
            Parser parser(tokens);              // 2. tokens -> Statement
            Statement stmt = parser.parse();
            executor.execute(stmt);             // 3. run the Statement
        } catch (const std::exception& e) {
            std::cout << "Error: " << e.what() << "\n";
        }
    }

    return 0;
}
