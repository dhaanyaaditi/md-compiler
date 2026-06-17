cmake_minimum_required(VERSION 3.16)
project(md_compiler CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_FLAGS_RELEASE "-O2")
add_compile_options(-Wall -Wextra)

include_directories(${CMAKE_SOURCE_DIR}/include)

set(CORE_SOURCES
    src/lexer.cpp
    src/block_parser.cpp
    src/inline_parser.cpp
    src/codegen.cpp
)

# Main executable
add_executable(md_compiler src/main.cpp ${CORE_SOURCES})

# Test executable
enable_testing()
add_executable(run_tests tests/test_main.cpp ${CORE_SOURCES})
add_test(NAME unit_tests COMMAND run_tests)
