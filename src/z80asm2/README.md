# z88dk-z80asm v2

Rewrite of z80asm. Make it simple. Always.

Previous rewrites taught the same lesson: complexity grows by itself. 
This project exists to fight complexity.

Principles
- C instead of C++
- source and binary compatible with z80asm v1 whenever practical
- simple data structures; prefer int for counts, indexes and sizes;
  use size_t only when required by library interfaces
- clear module boundaries
- no clever abstractions
- no premature optimization
- measure before optimizing
- test intermediate results
- when in doubt, choose the simpler design

# Architecture

## Assembler

- read source files
- preprocess source
- build symbols and relocatable object files

## Linker

- read object files
- resolve symbols and relocations
- produce binaries

## Librarian

- store and retrieve object files

The object file is the contract between assembler, linker and librarian.

No tool depends on the internal data structures of another tool.
