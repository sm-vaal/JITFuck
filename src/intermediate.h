#ifndef INTERMEDIATE_H
#define INTERMEDIATE_H

#include <stdint.h>
#include <stddef.h>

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
    int32_t   imm; // an imm of "0" DOESN'T SAVE THE INSTRUCTION
} ir_op;

void print_ir(ir_op *ir, size_t n);

size_t bf2ir_safe(const size_t n, const char* restrict src, ir_op* restrict dst);

void run_interpreted(ir_op* ir);


#endif