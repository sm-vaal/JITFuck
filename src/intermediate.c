#include "intermediate.h"
#include <stddef.h>

#define STACK_SIZE 2048

// simple way, used for validation purposes.
// It does the most basic optimizations:
//     - run-length encoding (++++ = add4)
// Returns 0 on stack overflow or invalid char,
// the number of ops otherwise.
size_t bf2ir_safe(const size_t n, const char* restrict src, ir_op* restrict dst) {

    size_t dst_next = 0;

    // used to compute jump addresses, matching loops
    size_t  pc_stack[STACK_SIZE]; 
    size_t  stack_top = 0;

    size_t same_op_count = 0;
    char   same_op_char  = '+';

    // TODO: fuse adds and subtracts, not independent
    for (size_t i = 0; i < n; i++) {
        char c = src[i];
        switch (c) {
            case '+':
            case '-':
            case '<':
            case '>':
                // is it the same chain?
                if (c == same_op_char) {
                    // if so, keep it going.
                    same_op_count++;
                    continue;
                }
                // if not, store the op, and start new chain

                // TODO: clean up this approach a bit. It's unreadable
                switch (c)
                {
                    case '+':
                        dst[dst_next] = (ir_op) {IR_ADD, same_op_count};
                        break;
                    case '-':
                        dst[dst_next] = (ir_op) {IR_ADD, -same_op_count};
                        break;
                    case '<':
                        dst[dst_next] = (ir_op) {IR_MOVE, -same_op_count};
                        break;
                    case '>':
                        dst[dst_next] = (ir_op) {IR_MOVE, same_op_count};
                        break;
                }

                same_op_char = c;
                same_op_count = 1;
                    
                break;
            
            case '.':
                // store chain if any

                dst[dst_next] = (ir_op) {IR_PUTC, 0};
                dst_next++;
                break;

            case ',':
                // store chain if any

                dst[dst_next] = (ir_op) {IR_GETC, 0};
                dst_next++;

                break;

            case '[':
                // store chain if any

                // push "PC" into stack, and the op into the ops list.
                // but the op's imm has to be set when it's popped

                break;

            case ']':
                // store chain if any

                break;

            default:
                return 0;
        }
    }

    // check that there same_op accumulator is empty
    // and add an "IR_EXIT"

    return dst_next;

}