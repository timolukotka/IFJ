cmake_minimum_required(VERSION 3.20)
project(IFJ C)

set(CMAKE_C_STANDARD 11)

add_executable(IFJ
        src/main.c
        src/scanner.c
        src/scanner.h
        src/bst.c
        src/bst.h
        src/symtable.c
        src/symtable.h
        src/codegen.c
        src/codegen.h
)