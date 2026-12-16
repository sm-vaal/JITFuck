#include "parse.h"
#include <stdlib.h>
#include <arm_neon.h>

// The basic approach for "parsing" brainfuck is as follows:
//      1) remove comments
//      2) compact
//      3) turn into some IR (not truly necessary)



// this code contains multiple different approaches for comment elimination:
//      - naive scalar, byte by byte
//      - lookup table scalar, which ALSO compacts
//      - naive simd, parallel comparisons
//      - magic simd approach

// All functions use the same interface:
// Args:
//      n:       number of ascii bytes to analyze
//      chars:   pointer to the ascii bytes to be analyzed
//      no_cmnt: pointer to the dst no-comment array 
// Do:
//      set all non-op bytes to zero

void uncomment_naive_scalar(const size_t n, const char* restrict chars, char* restrict no_cmnt) {
    // this code is naive, but easy to see it's correct. Useful baseline
    #pragma GCC unroll 4
    for (int i = 0; i < n; i++) {
        uint8_t c = chars[i];

        uint8_t is_valid = (c == '<') | (c == '>') | (c == '+') | (c == '-')
                         | (c == '.') | (c == ',') | (c == '[') | (c == ']');

        no_cmnt[i] = c & -is_valid; // -0x01 == 0xFF
    }
}

// This is special: it ALSO compacts the data. RETURNS ITS COMPACT SIZE.
// This is my benchmark to beat using simd
// on firestorm: 0.043s for 100M  random text file
size_t uncomment_compact_lookup_scalar(const size_t n, const char* restrict chars, char* restrict no_cmnt) {

    // basically as good as byte-by-byte gets, but issue:
    // DST IS A DEPENDENCY! The core will only use 1 integer execution unit.

    // This CAN be optimized using some tree reduction, but I'd rather not.
    static const uint8_t valid_char[256] = {
        ['<'] = '<', ['>'] = '>', ['+'] = '+', ['-'] = '-',
        ['.'] = '.', [','] = ',', ['['] = '[', [']'] = ']'
    };

    size_t dst = 0;

    for (int i = 0; i < n; i++) {
        uint8_t c = chars[i];
        uint8_t valid = valid_char[c];
        no_cmnt[dst] = valid;
        dst += (valid != 0);
    }

    return dst;
}

// Oh boy.

void uncomment_tbl4_simd(const size_t n, const char* restrict chars, char* restrict no_cmnt) {
    // There is an ARM NEON instruction that does something cool as hell.
    // It looks up 16 bytes at once in an up-to-64-entry 8-bit lookup table.

    // With a little black magic we can compare 16 characters in just 2 instructions. cool.
    // We need to "shift" the ascii (subtracting '+', first valid char), and then do the 
    // lookups

    // "offset", subtracted to all bytes of a chunk
    const uint8x16_t offset = vdupq_n_u8('+'); 

    // actual lookup table
    uint8_t lut[64] = {
        ['+' - '+'] = '+', ['-' - '+'] = '-', ['<' - '+'] = '<', ['>' - '+'] = '>', 
        ['.' - '+'] = '.', [',' - '+'] = ',', ['[' - '+'] = '[', [']' - '+'] = ']' 
    };

    const uint8x16x4_t lut_regs = vld1q_u8_x4(lut);
    
    size_t i = 0;
    for (; i + 16 <= n ; i += sizeof(uint8x16_t)) {

        uint8x16_t chunk = vld1q_u8(&chars[i]); // load a chunk

        uint8x16_t base = vsubq_u8(chunk, offset); // base = chunk - offset

        uint8x16_t lookups = vqtbl4q_u8(lut_regs, base);

        vst1q_u8(&no_cmnt[i], lookups); // store the result
    }

    // Scalar tail for remaining bytes. 
    // Could be faster but it's at most 15 ops so no biggie
    for (; i < n; ++i) {
        uint8_t idx = chars[i] - (uint8_t)'+';
        no_cmnt[i] = (idx < 64) ? lut[idx] : 0;
    }
}


void uncomment_tbl4_simd_unroll(const size_t n, const char* restrict chars, char* restrict no_cmnt) {
    // same code, but unrolled manually
    const uint8x16_t offset = vdupq_n_u8('+'); 

    // actual lookup table
    uint8_t lut[64] = {
        ['+' - '+'] = '+', ['-' - '+'] = '-', ['<' - '+'] = '<', ['>' - '+'] = '>', 
        ['.' - '+'] = '.', [',' - '+'] = ',', ['[' - '+'] = '[', [']' - '+'] = ']' 
    };

    const uint8x16x4_t lut_regs = vld1q_u8_x4(lut);
    
    size_t i = 0;
    for (; i + 64 <= n ; i += (sizeof(uint8x16_t) * 4)) {

        uint8x16_t chunk1 = vld1q_u8(&chars[i]);
        uint8x16_t chunk2 = vld1q_u8(&chars[i + sizeof(uint8x16_t)]);
        uint8x16_t chunk3 = vld1q_u8(&chars[i + (sizeof(uint8x16_t) * 2)]);
        uint8x16_t chunk4 = vld1q_u8(&chars[i + (sizeof(uint8x16_t) * 3)]); 


        uint8x16_t base1 = vsubq_u8(chunk1, offset);
        uint8x16_t base2 = vsubq_u8(chunk2, offset);
        uint8x16_t base3 = vsubq_u8(chunk3, offset);
        uint8x16_t base4 = vsubq_u8(chunk4, offset);

        uint8x16_t lookups1 = vqtbl4q_u8(lut_regs, base1);
        uint8x16_t lookups2 = vqtbl4q_u8(lut_regs, base2);
        uint8x16_t lookups3 = vqtbl4q_u8(lut_regs, base3);
        uint8x16_t lookups4 = vqtbl4q_u8(lut_regs, base4);

        vst1q_u8(&no_cmnt[i], lookups1);
        vst1q_u8(&no_cmnt[i + sizeof(uint8x16_t)], lookups2);
        vst1q_u8(&no_cmnt[i + (sizeof(uint8x16_t) * 2)], lookups3);
        vst1q_u8(&no_cmnt[i + (sizeof(uint8x16_t) * 3)], lookups4);
    }

    // Scalar tail for remaining bytes. 
    // Could be faster but it's at most 15 ops so no biggie
    for (; i < n; ++i) {
        uint8_t idx = chars[i] - (uint8_t)'+';
        no_cmnt[i] = (idx < 64) ? lut[idx] : 0;
    }
}