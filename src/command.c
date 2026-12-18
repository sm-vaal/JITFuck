// I am NOT ashamed to say Gemini wrote this.
// Not much use in reinventing the command line parser. 

#include "command.h"
#include <stdio.h>
#include <stdlib.h>
#include <getopt.h>
#include <errno.h>

#define DEFAULT_TAPE_SIZE 30000

// Internal IDs for long-only flags without a short equivalent
enum {
    OPT_PRINT_IR = 1000,
    OPT_PURE,
    OPT_DUMP_ASM
};

void print_usage(const char* prog_name) {
    printf(
        "Usage: %s [OPTIONS] <file.bf>\n"
        "\n"
        "Options:\n"
        "  -v, --verbose           Print compilation and IR stats to stderr\n"
        "  -i, --interpret         Run with the switch-based interpreter\n"
        "  -g, --interpret-gotos   Run with the computed-goto interpreter\n"
        "      --print-ir          Print the generated IR before executing\n"
        "      --pure              Disable IR optimizations\n"
        "      --dump-asm <file>   Dump raw emitted ARM64 machine code to <file>\n"
        "  -t, --tape-size <N>     Set tape size in bytes (default: %d)\n"
        "  -h, --help              Show this help message and exit\n",
        prog_name, DEFAULT_TAPE_SIZE
    );
}

int parse_args(int argc, char** argv, cli_options_t* opts) {
    // Defaults
    opts->filename      = NULL;
    opts->dump_asm_path = NULL;
    opts->mode          = MODE_JIT;
    opts->verbose       = false;
    opts->print_ir      = false;
    opts->no_clear      = false;
    opts->show_help     = false;
    opts->tape_size     = DEFAULT_TAPE_SIZE;

    static const struct option long_opts[] = {
        {"verbose",         no_argument,       NULL, 'v'},
        {"interpret",       no_argument,       NULL, 'i'},
        {"interpret-gotos", no_argument,       NULL, 'g'},
        {"print-ir",        no_argument,       NULL, OPT_PRINT_IR},
        {"pure",            no_argument,       NULL, OPT_PURE},
        {"dump-asm",        required_argument, NULL, OPT_DUMP_ASM},
        {"tape-size",       required_argument, NULL, 't'},
        {"help",            no_argument,       NULL, 'h'},
        {NULL, 0, NULL, 0}
    };

    int c;
    while ((c = getopt_long(argc, argv, "vigt:h", long_opts, NULL)) != -1) {
        switch (c) {
            case 'v':
                opts->verbose = true;
                break;

            case 'i':
                opts->mode = MODE_INTERPRET;
                break;

            case 'g':
                opts->mode = MODE_INTERPRET_GOTOS;
                break;

            case OPT_PRINT_IR:
                opts->print_ir = true;
                break;

            case OPT_PURE:
                opts->no_clear = true;
                break;

            case OPT_DUMP_ASM:
                opts->dump_asm_path = optarg;
                break;

            case 't': {
                char* end = NULL;
                errno = 0;
                unsigned long val = strtoul(optarg, &end, 10);
                if (errno != 0 || end == optarg || *end != '\0' || val == 0) {
                    fprintf(stderr, "%s: invalid tape size '%s'\n", argv[0], optarg);
                    return 1;
                }
                opts->tape_size = (size_t)val;
                break;
            }

            case 'h':
                opts->show_help = true;
                return 0;

            case '?':
                // getopt_long already printed an error message to stderr
                fprintf(stderr, "Try '%s --help' for more information.\n", argv[0]);
                return 1;

            default:
                return 1;
        }
    }

    // Require exactly one positional argument (the input file)
    if (optind >= argc) {
        fprintf(stderr, "%s: missing input file\n", argv[0]);
        fprintf(stderr, "Try '%s --help' for more information.\n", argv[0]);
        return 1;
    }

    if (optind + 1 < argc) {
        fprintf(stderr, "%s: unexpected extra argument '%s'\n", argv[0], argv[optind + 1]);
        return 1;
    }

    opts->filename = argv[optind];
    return 0;
}