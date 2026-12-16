#ifndef PARSE_H
#define PARSE_H

#include <stddef.h>

// This header provides functions to parse brainfuck blocks from a buffer,
// converting them to an intermediate language. 

// There is not much of a reason to use these, but I kept them
void uncomment_naive_scalar(const size_t n, const char* restrict chars, char* restrict no_cmnt);
size_t uncomment_compact_lookup_scalar(const size_t n, const char* restrict chars, char* restrict no_cmnt);
void uncomment_tbl4_simd(const size_t n, const char* restrict chars, char* restrict no_cmnt);

// These are about as fast as stripping comments and compacting gets
void uncomment_tbl4_simd_unroll(const size_t n, const char* restrict chars, char* restrict no_cmnt);
size_t compact_simd(const size_t n, const char* restrict src, char* restrict dst);

#endif