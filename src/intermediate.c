#include "intermediate.h"
#include <stddef.h>
#include <stdio.h>

void print_ir(ir_op *ir, size_t n) {
    static const char *names[] = {
        [IR_ADD]   = "ADD",
        [IR_MOVE]  = "MOVE",
        [IR_JZ]    = "JZ",
        [IR_JNZ]   = "JNZ",
        [IR_GETC]  = "GETC",
        [IR_PUTC]  = "PUTC",
        [IR_EXIT]  = "EXIT",

        [IR_CLEAR] = "CLEAR",
        [IR_SCAN]  = "SCAN"
    };

    for (size_t i = 0; i < n; i++) {
        printf("%04zu: %-5s %d\n",
               i, names[ir[i].op], ir[i].imm);
    }
}

// small helper.
// Stores (op, imm) into dst[dst_ptr] if imm is nonzero.
// Used to remove "add(0), move(0)..."
static inline void store_inc_nz(
    ir_opcode op,
    int32_t imm,
    ir_op* restrict dst,
    size_t* restrict dst_ptr
) {
    if (imm != 0) {
        dst[*dst_ptr] = (ir_op) {op, imm};
        (*dst_ptr)++;
    }
}


#define STACK_SIZE 2048

// simple way, used for validation purposes.
// It does basic optimizations:
//     - run-length encoding (++++ = add(4), ---+ = add(-3) ...)
//     - local algebraic simplification (>><< = nothing, ++++---- = nothing...)
//     - CLEAR idiom fusion: converts [+] or [-] into IR_SET(0) directly
//     - SCAN idiom fusion: converts [>] or [<<] into IR_SCAN(imm) to find a zero
// Returns 0 on stack overflow or invalid char, the number of ops otherwise.

size_t bf2ir_safe(const size_t n, const char* restrict src, ir_op* restrict dst) {

    size_t dst_next = 0;

    // used to compute jump addresses, matching loops
    size_t  pc_stack[STACK_SIZE]; 
    size_t  stack_top = 0;

    int32_t   rep_op_n   = 0;
    ir_opcode pre_op     = IR_ADD;
    ir_opcode pre_pre_op = IR_EXIT; // last 2 emmited op history

    // rep_op_n is used to build immediates by counting consecutive ops.
    // This massively reduces code size, and allows discarding useless
    // code (+++---). Ops are discarded when rep_op_n == 0.

    // The only instructions that can have an imm of 0 are the branches,
    // as they could jump to PC=0, but they are handled differently with 
    // a stack-based approach, so everything is juuust fine

    for (size_t i = 0; i < n; i++) {
        char c = src[i];

        switch (c) {
            case '+':
                // if it keeps a chain going, continue
                if (pre_op == IR_ADD) {
                    rep_op_n++;
                } else { // if not, save the previous and start new chain
                    store_inc_nz(pre_op, rep_op_n, dst, &dst_next);
                    pre_pre_op = pre_op;
                    pre_op = IR_ADD;
                    rep_op_n = 1;
                }
                break;

            case '-':
                if (pre_op == IR_ADD) {
                    rep_op_n--;
                } else {
                    store_inc_nz(pre_op, rep_op_n, dst, &dst_next);
                    pre_pre_op = pre_op;
                    pre_op = IR_ADD;
                    rep_op_n = -1;
                }
                break;

            case '<':
                if (pre_op == IR_MOVE) {
                    rep_op_n--;
                } else {
                    store_inc_nz(pre_op, rep_op_n, dst, &dst_next);
                    pre_pre_op = pre_op;
                    pre_op = IR_MOVE;
                    rep_op_n = -1;
                }
                break;

            case '>':
                if (pre_op == IR_MOVE) {
                    rep_op_n++;
                } else {
                    store_inc_nz(pre_op, rep_op_n, dst, &dst_next);
                    pre_pre_op = pre_op;
                    pre_op = IR_MOVE;
                    rep_op_n = 1;
                }
                break;
            
            case '.':
                store_inc_nz(pre_op, rep_op_n, dst, &dst_next);
                rep_op_n = 1;
                pre_pre_op = pre_op;
                pre_op = IR_PUTC;
                break;

            case ',':
                store_inc_nz(pre_op, rep_op_n, dst, &dst_next);
                rep_op_n = 1;
                pre_pre_op = pre_op;
                pre_op = IR_GETC;
                break;

            case '[':
                store_inc_nz(pre_op, rep_op_n, dst, &dst_next);

                // push "PC" into stack, and the op into the ops list.
                // but the op's imm has to be set when it's popped
                if (stack_top >= STACK_SIZE) return 0;
                // dst_next is basically the instruction address too in terms of IR
                pc_stack[stack_top] = dst_next; 
                stack_top++;
                pre_pre_op = pre_op;
                pre_op = IR_JZ;
                rep_op_n = 1; // the 1 is a placeholder, will be changed on close
                break;

            case ']':
                store_inc_nz(pre_op, rep_op_n, dst, &dst_next);

                // pop "PC" from stack if possible, and modify
                // forward jump of previous instruction.
                if (stack_top == 0) return 0;

                // modify the BTA (imm) of the loop opening
                // to point to the NEXT, not this one
                stack_top--;
                size_t start_pc = pc_stack[stack_top];

                // if this is a CLEAR idiom, do it directly:
                if (pre_op == IR_ADD && pre_pre_op == IR_JZ) {
                    dst_next = start_pc;
                    pre_op = IR_CLEAR; 
                    rep_op_n = 1;

                // same with SCAN idiom
                } else if (pre_op == IR_MOVE && pre_pre_op == IR_JZ) {
                    dst_next = start_pc;
                    pre_op = IR_SCAN; 
                    // rep_op_n stays the same, as many "<" or ">" as found
                } else {
                    dst[start_pc].imm = dst_next + 1;
                    rep_op_n = start_pc + 1;
                    pre_op = IR_JNZ;  
                }
                break;

            default:
                return 0;
        }
    }

    // emit last op
    store_inc_nz(pre_op, rep_op_n, dst, &dst_next);

    // and add an "IR_EXIT"
    store_inc_nz(IR_EXIT, 1, dst, &dst_next);

    return dst_next;
} 

// same as above, but no idiom detections
size_t bf2ir_safe_pure(const size_t n, const char* restrict src, ir_op* restrict dst) {

    size_t dst_next = 0;

    size_t  pc_stack[STACK_SIZE]; 
    size_t  stack_top = 0;

    int32_t   rep_op_n = 0;
    ir_opcode pre_op   = IR_ADD;

    for (size_t i = 0; i < n; i++) {
        char c = src[i];

        switch (c) {
            case '+':
                if (pre_op == IR_ADD) {
                    rep_op_n++;
                } else {
                    store_inc_nz(pre_op, rep_op_n, dst, &dst_next);
                    pre_op = IR_ADD;
                    rep_op_n = 1;
                }
                break;

            case '-':
                if (pre_op == IR_ADD) {
                    rep_op_n--;
                } else {
                    store_inc_nz(pre_op, rep_op_n, dst, &dst_next);
                    pre_op = IR_ADD;
                    rep_op_n = -1;
                }
                break;

            case '<':
                if (pre_op == IR_MOVE) {
                    rep_op_n--;
                } else {
                    store_inc_nz(pre_op, rep_op_n, dst, &dst_next);
                    pre_op = IR_MOVE;
                    rep_op_n = -1;
                }
                break;

            case '>':
                if (pre_op == IR_MOVE) {
                    rep_op_n++;
                } else {
                    store_inc_nz(pre_op, rep_op_n, dst, &dst_next);
                    pre_op = IR_MOVE;
                    rep_op_n = 1;
                }
                break;
            
            case '.':
                store_inc_nz(pre_op, rep_op_n, dst, &dst_next);
                rep_op_n = 1;
                pre_op = IR_PUTC;
                break;

            case ',':
                store_inc_nz(pre_op, rep_op_n, dst, &dst_next);
                rep_op_n = 1;
                pre_op = IR_GETC;
                break;

            case '[':
                store_inc_nz(pre_op, rep_op_n, dst, &dst_next);

                if (stack_top >= STACK_SIZE) return 0;
                pc_stack[stack_top] = dst_next; 
                stack_top++;
                pre_op = IR_JZ;
                rep_op_n = 1;
                break;

            case ']':
                store_inc_nz(pre_op, rep_op_n, dst, &dst_next);
                if (stack_top == 0) return 0;
                stack_top--;
                size_t start_pc = pc_stack[stack_top];
                dst[start_pc].imm = dst_next + 1;
                rep_op_n = start_pc + 1;
                pre_op = IR_JNZ;             
                break;

            default:
                return 0;
        }
    }

    store_inc_nz(pre_op, rep_op_n, dst, &dst_next);
    store_inc_nz(IR_EXIT, 1, dst, &dst_next);
    return dst_next;
} 