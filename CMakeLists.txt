cmake_minimum_required(VERSION 3.15)
project(compiler)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

file(GLOB SOURCES src/*.cpp)

add_executable(compiler_main ${SOURCES})
target_include_directories(compiler_main PRIVATE includes/)
target_include_directories(compiler_main PRIVATE includes/external)

file(GLOB TEST_SOURCES tests/testing.cpp)

add_executable(compiler_tests ${TEST_SOURCES} 
src/utils.cpp 
src/json_validator.cpp 
src/lexer.cpp 
src/parser.cpp 
src/pratt_parser.cpp 
src/macro_processor.cpp 
src/grammar_loader.cpp 
src/semantic_analyzer.cpp 
src/symbols_table.cpp
)

target_include_directories(compiler_tests PRIVATE includes/) 
target_include_directories(compiler_tests PRIVATE includes/external)
