#include <iostream>
#include <string>

#include "lexer/lexer.h"
#include "parser/parser.h"
#include "storage/storage.h"
#include "executor/executor.h"

int main() {
    std::string line;

    // TODO: create Storage and Executor instances here

    while (true) {
        std::cout << "db> ";
        if (!std::getline(std::cin, line)) break;

        if (line.empty()) continue;

        if (line == ".exit") {
            std::cout << "Bye!\n";
            break;
        }

        // TODO: wire up the pipeline
        // Lexer  lexer(line);
        // auto   tokens = lexer.tokenize();
        // Parser parser(tokens);
        // auto   stmt   = parser.parse();
        // executor.execute(stmt);
    }

    return 0;
}
