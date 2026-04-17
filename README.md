# Jive Compiler

A compiler for **Jive**, a small statically-typed language, targeting x86-64 Linux assembly via NASM. Built from scratch in C for CS 5008 at Northeastern University.

## What it does

Takes Jive source code and produces a working Linux executable. No libc. No runtime. Talks directly to the kernel via syscalls.

## Features

- Lexer with string literals and escape sequences
- Pratt parser with operator precedence
- Static type system with array types (`int`, `[int]`, `[[bool]]`, etc.)
- Stack machine intermediate representation
- Symbol table with hash-based external chaining
- Local variables, function calls, control flow (`if`/`else`/`while`)
- Dynamic memory via `mmap`-backed `alloc()`
- Built-in `print`, `print_int`, `print_nl`
- Array indexing (read and write)

## Demo

Conway's Game of Life running on the compiler — see `jive_programs/gol.jive`.

## Build

```bash
cd code
./build.sh
```

Compiled binaries land in `build/`. To assemble and run:

```bash
cd build
nasm -f elf64 gol.asm -o gol.o && ld gol.o -o gol && ./gol
```

## Project structure

- `code/` — compiler source (C, unity build via `main.c`)
- `jive_programs/` — `.jive` test programs
- `build/` — generated `.asm` files and executables (gitignored)
