cmake_minimum_required(VERSION 3.15)
project(mvm CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra)
endif()

add_executable(mvm
    src/main.cpp
    src/opcodes.cpp
    src/value.cpp
    src/object.cpp
    src/heap.cpp
    src/loader.cpp
    src/verifier.cpp
    src/disassembler.cpp
    src/assembler.cpp
    src/vm.cpp
    src/lexer.cpp
    src/parser.cpp
    src/codegen.cpp
)

target_include_directories(mvm PRIVATE src)

add_executable(relocate_test tests/relocate.cpp src/heap.cpp src/object.cpp)
target_include_directories(relocate_test PRIVATE src)
