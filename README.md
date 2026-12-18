# JITFUCK
Jitfuck is a brainfuck parser, optimizer, JIT compiler and interpreter for `aarch64`.

How performant is it? Well, see below, on an apple M1:

|program       |interpreter only | interpreter w/ optimization | JIT only | JIT w/ optimization |total speedup |
|--------------|-----------------|-----------------------------|----------|---------------------|--------------|  
|mandelbrot.bf |11.72s           | 3.54s                       | 3.26s    |0.78s                |15x           |
|hanoi.bf      |10.72s           | 0.47s                       | 2.22s    |0.13s                |**82.5x**     |

The numbers speak for themselves.

## What is brainfuck?
For those who don't know, it's a turing complete language that basically acts as a turing machine(ish).

It uses 8 characters for all operations:

- '+' : add 1 to current cell
- '-' : sub 1 to current cell
- '<' : move to previous cell
- '>' : move to next cell
- '[' : start loop (jump to end if current cell == 0)
- ']' : end loop (jump to start if current cell != 0)
- ',' : cell = getchar()
- '.' : putchar(cell)

And stores its data in a linear "tape" of bytes. By default, usually 30000 entries long.


## Why does this even exist?
Obviously nobody needs a lightning-fast brainfuck experience, but it was a great project.

I learned a ton about optimization, ARM NEON vector extensions (more on that later!) and JIT compilers.

## JIT?
Yes!!! I support a fallback "simpler" interpreter mode, but by default I use a JIT. It's **MUCH
faster, about 5x an interpreter**. I compile arm64 instructions from my IR, and jump to them.

## Wait, NEON? Why?
Why not! I'm not using them to run the brainfuck code per se, but to remove comments. 

In brainfuck, non-operation characters are treated as such. With NEON, I can strip out
comments at a rate of 16-characters per instruction (kinda), compared to the standard 1 of 
regular scalar code. With the overhead and compaction necessary (also done with NEON through
NASTY lookup table tricks) it's about 6x faster than a scalar approach. 

Again, just done for learning. Nobody needs their comment-stripping to take 3ms instead of 20ms.

## Optimizations
The optimizations done to the brainfuck code are:

- [x] run-length encoding (`++++` = `IR_ADD(4)`, `---+` = `IR_ADD(-3)` ...)
- [x] local algebraic simplification (`>><<` = nothing, `++++----` = nothing...)
- [x] CLEAR idiom fusion: converts `[+]` or `[-]` into `IR_SET(0)` directly
- [x] SCAN idiom fusion: converts `[>]` or `[<<]` into `IR_SCAN(imm)` to find a zero

The backlog, for now, is:
- [ ] fusing multiply/copy loops (`[->>+<<]`, `[->+++<]`) into `madd`

# Usage
### Building
If you have any interest in using this, I'm about 100% sure you know how to build a cmake project.
In any case, clone the repo, get into the directory and:

```
mkdir build
cd build
cmake -DCMAKE_BUILD_TYPE=Release
make
```

boom, got your binary. Using `DCMAKE_BUILD_TYPE=Release` activates compiler optimizations. Pretty important for everything BUT the actual
runtime if you choose the JIT (default) mode! That assembly is produced by the program itself.

### Actually using it
Simply `./jitfuck [args] <your_brainfuck_file>`

The optional arguments are:
|arg                  |mnemonic|does                                         |
|---------------------|--------|---------------------------------------------|
|--verbose            |-v      |print compilation and IR stats to stderr     |
|--interpret          |-i      |run with the switch-based interpreter        |
|--interpret-gotos    |-g      |run with the computed-goto interpreter       |
|--print-ir           |        |print the generated IR before executing      |
|--pure               |        |disable IR optimizations                     |
|--dump-asm <file>    |        |Dump raw emitted ARM64 machine code to <file>|
|--tape-size <N>      |-t      |et tape size in bytes (default: 30000)       |
|--help               |-h      |show help and exit                           |


