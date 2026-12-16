#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include "parse.h"

typedef struct {
    void* ptr;
    size_t len;
} ret_file_t;

ret_file_t loadFile(const char* restrict filename);

int main(void) {
    const ret_file_t file = loadFile("test");

    if (file.ptr == NULL) {
        printf("Could not open file");
        return 1;
    }

    uint8_t* parsed = malloc(file.len);


    // begin benchmark

    // uncomment_compact_lookup_scalar(file.len, file.ptr, parsed);
    // uncomment_naive_scalar(file.len, file.ptr, parsed);
    
    // uncomment_tbl4_simd(file.len, file.ptr, parsed);
    uncomment_tbl4_simd_unroll(file.len, file.ptr, parsed);

    // end benchmark
    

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