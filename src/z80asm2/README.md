# z88dk-z80asm v2

Rewrite of z80asm. Make it simple. Always.

Previous rewrites taught the same lesson: complexity grows by itself. 
This project exists to fight complexity.

Principles
- C instead of C++
- source and binary compatible with z80asm v1 whenever practical
- simple data structures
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

The preprocessor input stack grows on demand for nested includes and macro expansions.
The conditional stack grows on demand for nested IF blocks.

## Linker

- read object files
- resolve symbols and relocations
- produce binaries

## Librarian

- store and retrieve object files

The object file is the contract between assembler, linker and librarian.

No tool depends on the internal data structures of another tool.
