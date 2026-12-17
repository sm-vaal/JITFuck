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