#include "intermediate.h"
#include <stdio.h>
#include <stdlib.h>

#define TAPE_SIZE 30000

// This interpreter acts as a correctness baseline to test the IR.
// around 5 seconds to run mandelbrot.
void run_interpreted(ir_op* ir) {
    int32_t pc = 0;
    int32_t tape_ptr = 0;
    uint8_t* tape = calloc(TAPE_SIZE, sizeof(uint8_t));

    ir_op next = *ir;

    while (next.op != IR_EXIT) {
        switch (next.op) {
            case IR_ADD:
                tape[tape_ptr] += next.imm;
                pc++;
                break;

            case IR_MOVE:
                tape_ptr += next.imm;
                pc++;
                break;

            case IR_JZ:
                if (tape[tape_ptr] == 0) {
                    pc = next.imm;
                } else {
                    pc++;
                }
                break;

            case IR_JNZ:
                if (tape[tape_ptr] != 0) {
                    pc = next.imm;
                } else {
                    pc++;
                }
                break;

            case IR_GETC:
                int c = getchar();
                if (c != EOF) {
                    tape[tape_ptr] = (char)c;
                }
                pc++;
                break;

            case IR_PUTC:
                putchar((int)tape[tape_ptr]);
                pc++;
                break;

        
            // extras
            case IR_CLEAR:
                tape[tape_ptr] = 0;
                pc++;
                break;

            case IR_SCAN:
                while (tape[tape_ptr] != 0) tape_ptr += next.imm;
                pc++;
                break;
            
            default:
                printf("UNKNOWN IR OP AT PC=%d\n", pc);
                return;
        }
        next = ir[pc];
    }

}

// computed goto version. It's surprisingly slower than a switch-based dispatch: 3.5s vs 4s.
// half the total instructions, but also a bit less than half the IPC.
// As always, left it here because why not? Fun
void run_interpreted_gotos(ir_op* ir) {
    int32_t pc = 0;
    int32_t tape_ptr = 0;
    uint8_t* tape = calloc(TAPE_SIZE, sizeof(uint8_t));

    static const void* cg_table[256] = {
        [IR_MOVE]  = &&op_move,
        [IR_ADD]   = &&op_add,
        [IR_JZ]    = &&op_jz,
        [IR_JNZ]   = &&op_jnz,
        [IR_GETC]  = &&op_getc,
        [IR_PUTC]  = &&op_putc,
        [IR_EXIT]  = &&op_exit,

        [IR_CLEAR] = &&op_clear,
        [IR_SCAN]  = &&op_scan
    };

    #define DISPATCH() do {       \
        next = ir[pc];            \
        __asm__ volatile("");     \
        goto *cg_table[next.op];  \
    } while (0)

    ir_op next;
    DISPATCH();

op_add:
    tape[tape_ptr] += next.imm;
    pc++;
    DISPATCH();

op_move:
    tape_ptr += next.imm;
    pc++;
    DISPATCH();

op_jz:
    if (tape[tape_ptr] == 0) {
        pc = next.imm;
    } else {
        pc++;
    }
    DISPATCH();

op_jnz:
    if (tape[tape_ptr] != 0) {
        pc = next.imm;
    } else {
        pc++;
    }
    DISPATCH();

op_getc: {
    int c = getchar();
    if (c != EOF) {
        tape[tape_ptr] = (char)c;
    }
    pc++;
    DISPATCH();
}

op_putc:
    putchar((int)tape[tape_ptr]);
    pc++;
    DISPATCH();

// extras
op_clear:
    tape[tape_ptr] = 0;
    pc++;
    DISPATCH();

op_scan:
    while (tape[tape_ptr] != 0) tape_ptr += next.imm;
    pc++;
    DISPATCH();

op_exit:
    free(tape);
    return;

    #undef DISPATCH
}