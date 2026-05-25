cmake_minimum_required(VERSION 3.15)
project(mini_db)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

# Collect all .cpp files from src/ and its subdirectories
file(GLOB_RECURSE SOURCES "src/*.cpp")

add_executable(mini_db ${SOURCES})

# So #include "lexer/lexer.h" etc. work from anywhere
target_include_directories(mini_db PRIVATE src)
