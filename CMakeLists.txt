cmake_minimum_required(VERSION 3.20)
set(CMAKE_C_STANDARD 23)

project(jitfuck C)

add_executable( jitfuck

    src/main.c
    src/parse.c
    src/intermediate.c
    src/interpreter.c
    src/compiler.c
    src/command.c

)