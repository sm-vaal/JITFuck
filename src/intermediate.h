#ifndef INTERMEDIATE_H
#define INTERMEDIATE_H

typedef enum {
    NONE,     // comments, etc
    P_INC,    // >
    P_DEC,    // <
    ADD,      // +
    SUB,      // -
    WRITE,    // putchar()
    READ,     // getchar()
    BEG_LOOP, // [
    END_LOO   // ]
} ir_op;




#endif