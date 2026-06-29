cmake_minimum_required(VERSION 3.15)
project(mini_db)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

# Collect all .cpp files from src/ and its subdirectories
file(GLOB_RECURSE SOURCES "src/*.cpp")

add_executable(mini_db ${SOURCES})

# So #include "lexer/lexer.h" etc. work from anywhere
target_include_directories(mini_db PRIVATE src)

# ---------------------------------------------------------------------------
# parser_demo: a standalone driver to exercise just the PARSER stage.
# It only needs the parser source (parser.h pulls in lexer.h for the Token
# definitions, which is header-only — no lexer.cpp required).
# ---------------------------------------------------------------------------
add_executable(parser_demo tools/parser_demo.cpp src/parser/parser.cpp)
target_include_directories(parser_demo PRIVATE src)
