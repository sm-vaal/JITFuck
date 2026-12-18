#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/mman.h>
#include "parse.h"
#include "intermediate.h"
#include "compiler.h"
#include "command.h"

typedef struct {
    void* ptr;
    size_t len;
} ret_file_t;

ret_file_t loadFile(const char* restrict filename);

int main(int argc, char** argv) {
    cli_options_t opts;
    if (parse_args(argc, argv, &opts) != 0) {
        return 1;
    }

    if (opts.show_help) {
        print_usage(argv[0]);
        return 0;
    }

    const ret_file_t file = loadFile(opts.filename);
    if (file.ptr == NULL) {
        fprintf(stderr, "Could not open file '%s'\n", opts.filename);
        return 1;
    }

    uint8_t* parsed = malloc(file.len);
    if (parsed == NULL) {
        perror("malloc");
        free(file.ptr);
        return 1;
    }

    uncomment_tbl4_simd_unroll(file.len, file.ptr, parsed);
    size_t compact_len = compact_simd(file.len, parsed, file.ptr);

    free(parsed);
    parsed = NULL;

    ir_op* ir = malloc((compact_len + 1) * sizeof(ir_op));
    if (ir == NULL) {
        perror("malloc");
        free(file.ptr);
        return 1;
    }

    size_t ir_n = opts.no_clear
        ? bf2ir_safe_pure(compact_len, file.ptr, ir)
        : bf2ir_safe(compact_len, file.ptr, ir);

    free(file.ptr);

    if (ir_n == 0) {
        fprintf(stderr, "Failed to generate IR\n");
        free(ir);
        return 1;
    }

    if (opts.verbose) {
        fprintf(stderr, "[jitfuck] file=%s raw=%zuB compact=%zuB ir_ops=%zu tape=%zuB\n",
                opts.filename, file.len, compact_len, ir_n, opts.tape_size);
    }

    if (opts.print_ir) {
        print_ir(ir, ir_n);
    }

    switch (opts.mode) {
        case MODE_INTERPRET:
            if (opts.verbose) fprintf(stderr, "[jitfuck] running switch interpreter\n");
            run_interpreted(ir);
            break;

        case MODE_INTERPRET_GOTOS:
            if (opts.verbose) fprintf(stderr, "[jitfuck] running computed-goto interpreter\n");
            run_interpreted_gotos(ir);
            break;

        case MODE_JIT: {
            size_t max_inst = ir_n * 8 + 64;
            size_t buf_bytes = max_inst * sizeof(uint32_t);

            uint32_t* compiled = mmap(NULL, buf_bytes,
                                      PROT_READ | PROT_WRITE,
                                      MAP_PRIVATE | MAP_ANONYMOUS,
                                      -1, 0);
            if (compiled == MAP_FAILED) {
                perror("mmap");
                free(ir);
                return 1;
            }

            size_t n_inst = compile_block(ir, compiled, ir_n, max_inst);
            if (n_inst == 0) {
                fprintf(stderr, "Failed to compile block\n");
                munmap(compiled, buf_bytes);
                free(ir);
                return 1;
            }

            if (opts.verbose) {
                fprintf(stderr, "[jitfuck] compiled %zu ARM64 instructions (%zu bytes)\n",
                        n_inst, n_inst * sizeof(uint32_t));
            }

            if (opts.dump_asm_path != NULL) {
                FILE* out = fopen(opts.dump_asm_path, "wb");
                if (out == NULL) {
                    perror("fopen");
                    munmap(compiled, buf_bytes);
                    free(ir);
                    return 1;
                }
                size_t written = fwrite(compiled, sizeof(uint32_t), n_inst, out);
                fclose(out);
                if (written != n_inst) {
                    fprintf(stderr, "Failed to write full dump to '%s'\n", opts.dump_asm_path);
                    munmap(compiled, buf_bytes);
                    free(ir);
                    return 1;
                }
                if (opts.verbose) {
                    fprintf(stderr, "[jitfuck] dumped %zu bytes to %s\n",
                            n_inst * sizeof(uint32_t), opts.dump_asm_path);
                }
            }

            if (mprotect(compiled, buf_bytes, PROT_READ | PROT_EXEC) == -1) {
                perror("mprotect");
                munmap(compiled, buf_bytes);
                free(ir);
                return 1;
            }

            __builtin___clear_cache((char*)compiled, (char*)(compiled + n_inst));

            uint8_t* tape = calloc(opts.tape_size, sizeof(uint8_t));
            if (tape == NULL) {
                perror("calloc");
                munmap(compiled, buf_bytes);
                free(ir);
                return 1;
            }

            typedef void (*jit_fn)(uint8_t* tape);
            ((jit_fn)compiled)(tape);

            free(tape);
            munmap(compiled, buf_bytes);
            break;
        }
    }

    free(ir);
    return 0;
}

// mallocs the whole file into memory
ret_file_t loadFile(const char* restrict filename) {
    FILE* f = fopen(filename, "rb");
    if (f == NULL) {
        return (ret_file_t){NULL, 0};
    }

    fseek(f, 0L, SEEK_END);
    const size_t length = ftell(f);
    rewind(f);

    uint8_t* buf = malloc(length);
    if (buf == NULL) {
        fclose(f);
        return (ret_file_t){NULL, 0};
    }

    fread(buf, sizeof(uint8_t), length, f);
    fclose(f);

    return (ret_file_t){buf, length};
}