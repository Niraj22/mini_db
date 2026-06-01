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

    // TODO: create the Storage and Executor here, before the loop, so they live
    // for the whole session and keep your tables between commands. Also call
    // storage.loadAll("data") so tables saved in previous runs are available.

    while (true) {
        // Print the prompt and read one line of input from the user.
        std::cout << "db> ";
        if (!std::getline(std::cin, line)) break;  // stop on Ctrl-D / end of input

        if (line.empty()) continue;  // ignore blank lines

        // Meta commands start with '.' and are handled here, not as SQL.
        if (line == ".exit") {
            std::cout << "Bye!\n";
            break;
        }

        // TODO: wire up the pipeline — this is the heart of the program.
        // Run the line through each stage in turn, then execute the result:
        //
        // Lexer  lexer(line);          // 1. text   -> tokens
        // auto   tokens = lexer.tokenize();
        // Parser parser(tokens);       // 2. tokens -> Statement
        // auto   stmt   = parser.parse();
        // executor.execute(stmt);      // 3. run the Statement
        //
        // Wrap this in a try/catch so a bad query prints an error instead of
        // crashing the whole program.
    }

    return 0;
}
