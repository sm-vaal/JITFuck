#!/usr/bin/env python3
import sys

def generate_lut_header(filename="compact_lut.h"):
    lines = [
        "#ifndef COMPACT_LUT_H",
        "#define COMPACT_LUT_H",
        "",
        "#include <stdalign.h>",
        "#include <stdint.h>",
        "",
        "#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L",
        "alignas(16) static constexpr uint8_t compact_lut[256][16] = {",
        "#else",
        "alignas(16) static const uint8_t compact_lut[256][16] = {",
        "#endif",
    ]

    for mask in range(256):
        row = [bit for bit in range(8) if mask & (1 << bit)]
        row += [0xFF] * (16 - len(row))
        hex_vals = ", ".join(f"0x{b:02X}" for b in row)
        lines.append(f"    {{ {hex_vals} }}, // 0b{mask:08b}")

    lines.extend([
        "};",
        "",
        "#endif // COMPACT_LUT_H",
        "",
    ])

    with open(filename, "w", encoding="utf-8") as f:
        f.write("\n".join(lines))

if __name__ == "__main__":
    out_path = sys.argv[1] if len(sys.argv) > 1 else "./compact_lut.h"
    generate_lut_header(out_path)
    print(f"Generated {out_path}")
