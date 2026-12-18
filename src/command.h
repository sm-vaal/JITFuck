#ifndef COMMAND_H
#define COMMAND_H

#include <stddef.h>
#include <stdbool.h>

typedef enum {
    MODE_JIT,
    MODE_INTERPRET,
    MODE_INTERPRET_GOTOS
} exec_mode_t;

typedef struct {
    const char* filename;
    exec_mode_t mode;
    bool        verbose;
    bool        print_ir;
    bool        no_clear;
    bool        show_help;
    size_t      tape_size;
} cli_options_t;

// Parses argc/argv into opts. Returns 0 on success, non-zero on error.
int parse_args(int argc, char** argv, cli_options_t* opts);

// Prints Unix-style usage text to the given stream (stdout or stderr).
void print_usage(const char* prog_name);

#endif