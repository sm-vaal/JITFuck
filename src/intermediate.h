#ifndef INTERMEDIATE_H
#define INTERMEDIATE_H

#include <stdint.h>

typedef enum {
    IR_ADD,  // mem[cellptr] = mem[cellptr] + imm
    IR_MOVE, // cellptr = cellptr + imm
    IR_JZ,   // if mem[cellptr] == 0 then pc = imm
    IR_JNZ,  // if mem[cellptr] != 0 then pc = imm
    IR_GETC, // mem[cellptr] = getchar()
    IR_PUTC, // mem[cellptr] = putchar()
    IR_EXIT  // terminates the execution
} ir_opcode;

typedef struct {
    ir_opcode op;
    int32_t   imm;
} ir_op;

size_t bf2ir_safe(const size_t n, const char* restrict src, ir_op* restrict dst);


#endif