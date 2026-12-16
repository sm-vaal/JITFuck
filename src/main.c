#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include "parse.h"
#include "intermediate.h"

typedef struct {
    void* ptr;
    size_t len;
} ret_file_t;

ret_file_t loadFile(const char* restrict filename);

int main(void) {
    const ret_file_t file = loadFile("mandelbrot.bf");

    if (file.ptr == NULL) {
        printf("Could not open file\n");
        return 1;
    }

    uint8_t* parsed = malloc(file.len); // baseline: 27ms without anything, 0.2 user, 25 sys


    // This should remove comments and compact, for the IR loop afterwards.
    // The fastest approach was kept, using simd for everything.

    // uncomment_compact_lookup_scalar(file.len, file.ptr, parsed); // 75ms total, 42 user, 27 sys
    // uncomment_naive_scalar(file.len, file.ptr, parsed);          // 70ms total, 35 user, 31 sys
    // uncomment_tbl4_simd(file.len, file.ptr, parsed);             // 35ms total, 4 user, 30 sys
    uncomment_tbl4_simd_unroll(file.len, file.ptr, parsed);         // 35ms total, lower decimals
    size_t compact_len = compact_simd(file.len, parsed, file.ptr);  // total 51ms, takes 17ms: 14 user, 3 system (page faults)

    // we already pingponged, this buffer is useless. 
    // free ASAP
    free(parsed); 
    parsed = NULL;

    // Next, convert to IR. This includes optimizations.
    // Worst case, as many IR entries as brainfuck ops (no optimization) + IR_EXIT
    ir_op* ir = malloc((compact_len + 1) * sizeof(ir_op)); 
    size_t ir_n = bf2ir_safe(compact_len, file.ptr, ir);

    // print_ir(ir, ir_n);

    run_interpreted(ir);

    

}


// mallocs the whole file into memory
ret_file_t loadFile(const char* restrict filename) {
    FILE* f = fopen(filename, "rb");

    if (f == NULL) {
        return (ret_file_t) {NULL, 0};
    }

    fseek(f, 0L, SEEK_END);
    
    const size_t length = ftell(f);
    rewind(f);

    uint8_t* buf = malloc(length);
    if (buf == NULL) {
        fclose(f);
        return (ret_file_t) {NULL, 0};
    }

    fread(buf, sizeof(uint8_t), length, f);

    fclose(f);

    return (ret_file_t) {buf, length};
}