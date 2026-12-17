#ifndef INTERMEDIATE_H
#define INTERMEDIATE_H

#include <stdint.h>
#include <stddef.h>

typedef enum {
    // Basics: basically map 1-1 to brainfuck
    IR_ADD,  // mem[cellptr] = mem[cellptr] + imm
    IR_MOVE, // cellptr = cellptr + imm
    IR_JZ,   // if mem[cellptr] == 0 then pc = imm
    IR_JNZ,  // if mem[cellptr] != 0 then pc = imm
    IR_GETC, // mem[cellptr] = getchar()
    IR_PUTC, // mem[cellptr] = putchar()
    IR_EXIT, // terminates the execution

    // Extras: for optimization
    IR_CLEAR,  // mem[cellptr] = 0
    IR_SCAN,   // while (mem[cellptr] != 0) cellptr += imm
} ir_opcode;

typedef struct {
    ir_opcode op;
    int32_t   imm; // an imm of "0" DOESN'T SAVE THE INSTRUCTION
} ir_op;

void print_ir(ir_op *ir, size_t n);

size_t bf2ir_safe(const size_t n, const char* restrict src, ir_op* restrict dst);
size_t bf2ir_safe_noclear(const size_t n, const char* restrict src, ir_op* restrict dst);

void run_interpreted(ir_op* ir);
void run_interpreted_gotos(ir_op* ir);


#endif