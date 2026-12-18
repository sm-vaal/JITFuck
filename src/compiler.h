#include <stdint.h>
#include "intermediate.h"

size_t compile_block(ir_op* ir, uint32_t* dst, size_t blk_target_size, size_t max_instructions);