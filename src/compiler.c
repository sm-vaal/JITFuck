#include "compiler.h"
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>

#define LOOP_STACK_MAX 2048

// buffer helper
static inline int emit(uint32_t inst, uint32_t* dst, size_t* dst_ptr, size_t max) {
    if (*dst_ptr >= max) return 0; // out of space
    dst[(*dst_ptr)++] = inst;
    return 1;
}


// #### ARM64 Instruction Encoders ####

// Rd = Rn + imm12 (64-bit X, 0 <= imm12 <= 4095)
static inline uint32_t enc_add_imm64(uint8_t rd, uint8_t rn, uint16_t imm12) {
    return 0x91000000u | (((uint32_t)imm12 & 0xFFFu) << 10)
                       | (((uint32_t)rn & 0x1Fu) << 5)
                       | ((uint32_t)rd & 0x1Fu);
}

// Rd = Rn - imm12 (64-bit X, 0 <= imm12 <= 4095)
static inline uint32_t enc_sub_imm64(uint8_t rd, uint8_t rn, uint16_t imm12) {
    return 0xD1000000u | (((uint32_t)imm12 & 0xFFFu) << 10)
                       | (((uint32_t)rn & 0x1Fu) << 5)
                       | ((uint32_t)rd & 0x1Fu);
}

// Wd = Wn + imm12 (32-bit W, 0 <= imm12 <= 4095)
static inline uint32_t enc_add_imm32(uint8_t wd, uint8_t wn, uint16_t imm12) {
    return 0x11000000u | (((uint32_t)imm12 & 0xFFFu) << 10)
                       | (((uint32_t)wn & 0x1Fu) << 5)
                       | ((uint32_t)wd & 0x1Fu);
}

// ldrb w_dst, [x_base]
static inline uint32_t enc_ldrb(uint8_t w_dst, uint8_t x_base) {
    return 0x39400000u | (((uint32_t)x_base & 0x1Fu) << 5)
                       | ((uint32_t)w_dst & 0x1Fu);
}

// strb w_src, [x_base]
static inline uint32_t enc_strb(uint8_t w_src, uint8_t x_base) {
    return 0x39000000u | (((uint32_t)x_base & 0x1Fu) << 5)
                       | ((uint32_t)w_src & 0x1Fu);
}

// movz w_dst, #imm16
static inline uint32_t enc_movz_w(uint8_t wd, uint16_t imm16) {
    return 0x52800000u | (((uint32_t)imm16) << 5)
                       | ((uint32_t)wd & 0x1Fu);
}

// movz x_dst, #imm16, lsl #(shift * 16)  (shift = 0..3)
static inline uint32_t enc_movz_x(uint8_t xd, uint16_t imm16, uint8_t shift) {
    return 0xD2800000u | (((uint32_t)shift & 3u) << 21)
                       | (((uint32_t)imm16) << 5)
                       | ((uint32_t)xd & 0x1Fu);
}

// movk x_dst, #imm16, lsl #(shift * 16)  (shift = 0..3)
static inline uint32_t enc_movk_x(uint8_t xd, uint16_t imm16, uint8_t shift) {
    return 0xF2800000u | (((uint32_t)shift & 3u) << 21)
                       | (((uint32_t)imm16) << 5)
                       | ((uint32_t)xd & 0x1Fu);
}

// mov x_dst, x_src  (encoded as: orr x_dst, xzr, x_src)
static inline uint32_t enc_mov_x(uint8_t xd, uint8_t xs) {
    return 0xAA0003E0u | (((uint32_t)xs & 0x1Fu) << 16)
                       | ((uint32_t)xd & 0x1Fu);
}

// mov w_dst, w_src  (encoded as: orr w_dst, wzr, w_src)
static inline uint32_t enc_mov_w(uint8_t wd, uint8_t ws) {
    return 0x2A0003E0u | (((uint32_t)ws & 0x1Fu) << 16)
                       | ((uint32_t)wd & 0x1Fu);
}

// uxtb w_dst, w_src  (w_dst = w_src & 0xFF)
static inline uint32_t enc_uxtb(uint8_t wd, uint8_t ws) {
    return 0x53001C00u | (((uint32_t)ws & 0x1Fu) << 5)
                       | ((uint32_t)wd & 0x1Fu);
}

// cbz w_reg, #offset (in instructions, signed 19-bit)
static inline uint32_t enc_cbz_w(uint8_t wr, int32_t offset) {
    return 0x34000000u | (((uint32_t)offset & 0x7FFFFu) << 5)
                       | ((uint32_t)wr & 0x1Fu);
}

// cbnz w_reg, #offset (in instructions, signed 19-bit)
static inline uint32_t enc_cbnz_w(uint8_t wr, int32_t offset) {
    return 0x35000000u | (((uint32_t)offset & 0x7FFFFu) << 5)
                       | ((uint32_t)wr & 0x1Fu);
}

// blr x_reg (branch with link to address in register)
static inline uint32_t enc_blr(uint8_t xr) {
    return 0xD63F0000u | (((uint32_t)xr & 0x1Fu) << 5);
}

// Emit a full 64-bit immediate (e.g. c function pointer) into x_dst
static inline int emit_mov_imm64(uint8_t xd, uint64_t val, uint32_t* dst, size_t* dst_ptr, size_t max) {
    if (!emit(enc_movz_x(xd, (uint16_t)(val & 0xFFFFu), 0), dst, dst_ptr, max)) return 0;
    if (!emit(enc_movk_x(xd, (uint16_t)((val >> 16) & 0xFFFFu), 1), dst, dst_ptr, max)) return 0;
    if (!emit(enc_movk_x(xd, (uint16_t)((val >> 32) & 0xFFFFu), 2), dst, dst_ptr, max)) return 0;
    if (!emit(enc_movk_x(xd, (uint16_t)((val >> 48) & 0xFFFFu), 3), dst, dst_ptr, max)) return 0;
    return 1;
}

// Emit pointer adjustment (handles any signed 32-bit offset in 4095 chunks)
static inline int emit_ptr_add(uint8_t xd, int32_t imm, uint32_t* dst, size_t* dst_ptr, size_t max) {
    int32_t rem = imm;
    while (rem > 0) {
        uint16_t chunk = (rem > 4095) ? 4095 : (uint16_t)rem;
        if (!emit(enc_add_imm64(xd, xd, chunk), dst, dst_ptr, max)) return 0;
        rem -= chunk;
    }
    while (rem < 0) {
        uint16_t chunk = (rem < -4095) ? 4095 : (uint16_t)(-rem);
        if (!emit(enc_sub_imm64(xd, xd, chunk), dst, dst_ptr, max)) return 0;
        rem += chunk;
    }
    return 1;
}

// ###### MAIN COMPILER ########
// compiles into something like:
//     void jit_fn(uint8_t* tape);
//
// registers:
//     w19 = hot current cell value (callee-saved)
//     x20 = tape pointer           (callee-saved)
//     w0/x0, x9 = scratch registers
//
// returns number of emitted uint32_t instructions, or 0 on error.
size_t compile_block(ir_op* ir, uint32_t* dst, size_t blk_target_size, size_t max_instructions) {
    size_t dst_ptr = 0;
    size_t loop_stack[LOOP_STACK_MAX];
    size_t stack_top = 0;

    // prologue:
    //   stp x29, x30, [sp, #-32]!
    //   stp x19, x20, [sp, #16]
    //   mov x20, x0                 tape arg 
    //   ldrb w19, [x20]             load initial hot cell
    if (!emit(0xA9BE7BFDu, dst, &dst_ptr, max_instructions)) return 0;
    if (!emit(0xA90153F3u, dst, &dst_ptr, max_instructions)) return 0;
    if (!emit(enc_mov_x(20, 0), dst, &dst_ptr, max_instructions)) return 0;
    if (!emit(enc_ldrb(19, 20), dst, &dst_ptr, max_instructions)) return 0;

    for (size_t i = 0; i < blk_target_size; i++) {
        ir_op op = ir[i];

        switch (op.op) {
            case IR_ADD: {
                // two's complement wraps mod 256: adding (-1 & 0xFF) == adding 255 == subtracting 1
                uint16_t delta = (uint16_t)(op.imm & 0xFF);
                if (delta != 0) {
                    if (!emit(enc_add_imm32(19, 19, delta), dst, &dst_ptr, max_instructions)) return 0;
                }
                break;
            }

            case IR_MOVE: {
                if (op.imm != 0) {
                    if (!emit(enc_strb(19, 20), dst, &dst_ptr, max_instructions)) return 0;
                    if (!emit_ptr_add(20, op.imm, dst, &dst_ptr, max_instructions)) return 0;
                    if (!emit(enc_ldrb(19, 20), dst, &dst_ptr, max_instructions)) return 0;
                }
                break;
            }

            case IR_CLEAR: {
                if (!emit(enc_movz_w(19, 0), dst, &dst_ptr, max_instructions)) return 0;
                break;
            }

            case IR_JZ: {
                if (stack_top >= LOOP_STACK_MAX) return 0;
                // mask hot cell to 8 bits, then emit placeholder CBZ to be patched on IR_JNZ
                if (!emit(enc_uxtb(19, 19), dst, &dst_ptr, max_instructions)) return 0;
                loop_stack[stack_top++] = dst_ptr;
                if (!emit(0, dst, &dst_ptr, max_instructions)) return 0;
                break;
            }

            case IR_JNZ: {
                if (stack_top == 0) return 0;
                size_t open_cbz_idx = loop_stack[--stack_top];

                // mask hot cell to 8 bits
                if (!emit(enc_uxtb(19, 19), dst, &dst_ptr, max_instructions)) return 0;

                // jump back to instruction right after opening CBZ if w19 != 0
                int32_t back_offset = (int32_t)((open_cbz_idx + 1) - dst_ptr);
                if (!emit(enc_cbnz_w(19, back_offset), dst, &dst_ptr, max_instructions)) return 0;

                // backpatch opening CBZ to jump forward to right after this CBNZ
                int32_t fwd_offset = (int32_t)(dst_ptr - open_cbz_idx);
                dst[open_cbz_idx] = enc_cbz_w(19, fwd_offset);
                break;
            }

            case IR_PUTC: {
                // w0 = w19 & 0xFF; putchar(w0);
                if (!emit(enc_uxtb(0, 19), dst, &dst_ptr, max_instructions)) return 0;
                if (!emit_mov_imm64(9, (uint64_t)(uintptr_t)&putchar, dst, &dst_ptr, max_instructions)) return 0;
                if (!emit(enc_blr(9), dst, &dst_ptr, max_instructions)) return 0;
                break;
            }

            case IR_GETC: {
                // w19 = getchar() & 0xFF;
                if (!emit_mov_imm64(9, (uint64_t)(uintptr_t)&getchar, dst, &dst_ptr, max_instructions)) return 0;
                if (!emit(enc_blr(9), dst, &dst_ptr, max_instructions)) return 0;
                if (!emit(enc_uxtb(19, 0), dst, &dst_ptr, max_instructions)) return 0;
                break;
            }

            case IR_SCAN: {
                if (op.imm == 0) return 0; // infinite loop guard
                // flush current hot cell before scanning
                if (!emit(enc_strb(19, 20), dst, &dst_ptr, max_instructions)) return 0;
                if (!emit(enc_uxtb(19, 19), dst, &dst_ptr, max_instructions)) return 0;

                size_t cbz_idx = dst_ptr;
                if (!emit(0, dst, &dst_ptr, max_instructions)) return 0; // placeholder cbz

                size_t loop_start = dst_ptr;
                if (!emit_ptr_add(20, op.imm, dst, &dst_ptr, max_instructions)) return 0;
                if (!emit(enc_ldrb(19, 20), dst, &dst_ptr, max_instructions)) return 0;

                int32_t back = (int32_t)(loop_start - dst_ptr);
                if (!emit(enc_cbnz_w(19, back), dst, &dst_ptr, max_instructions)) return 0;

                dst[cbz_idx] = enc_cbz_w(19, (int32_t)(dst_ptr - cbz_idx));
                break;
            }

            case IR_EXIT: {
                // fall through to epilogue
                i = blk_target_size;
                break;
            }

            default:
                return 0;
        }
    }

    if (stack_top != 0) return 0; // unmatched '['

    // epilogue:
    //   strb w19, [x20]          (flush final hot cell)
    //   ldp x19, x20, [sp, #16]
    //   ldp x29, x30, [sp], #32
    //   ret
    if (!emit(enc_strb(19, 20), dst, &dst_ptr, max_instructions)) return 0;
    if (!emit(0xA94153F3u, dst, &dst_ptr, max_instructions)) return 0;
    if (!emit(0xA8C27BFDu, dst, &dst_ptr, max_instructions)) return 0;
    if (!emit(0xD65F03C0u, dst, &dst_ptr, max_instructions)) return 0;

    return dst_ptr;
}