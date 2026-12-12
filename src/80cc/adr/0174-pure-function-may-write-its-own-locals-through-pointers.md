# ADR 0174 — A pure function may write its own local arrays through pointers

Status: **Accepted**. On by default; `--opt-disable=pure-local-stores` turns it off.
Regression test: `test/suites/long_ir/licmcall.c` (`hoist_local`, `keep_esc`, `keep_mix`).

## Context

ADR 0145 let a pure function store only to its own frame by a direct slot access, and
refused any function with an address-taken local. A local array indexed by a variable
(`r[a1[pc]] = ...`) is reached by `LEA` and a pointer, so any function that indexes one
was impure, and a call to it was never hoisted (ADR 0171) or removed. `interpbench`'s
`vm_run()` is one: llvm-z80 makes the 6 calls once and 80cc made all 6 (28.7M ticks
against 4.3M).

## Decision

A store through a vreg pointer, and an address-taken local, are allowed in a pure function
when the pointer is provably into the function's own frame and goes nowhere else
(`pure_local_stores`, ir_build.c):

1. A vreg is a *local pointer* when it has defs and every def is an `LEA`, or a
   `MOV`/`ADD`/`SUB`/`INC`/`DEC` with a local pointer as a source (greatest fixed point).
   A parameter has no def, and a pointer from `LD_SYM`, a load or a call is never one, so
   `q = c ? local : param` is not.
2. Every `LEA` result is a local pointer.
3. A local pointer is not stored as a value, not passed to a call or helper, not returned,
   and not the operand of any op but the derivations above, a load or store through it, or
   a compare. An op that derives from one must give a local pointer.
4. An `ST_MEM` through a pointer is accepted only when its base is a local pointer.

Nothing outside the function can then read what it wrote, so the call still has no effect
but its result. Loops need a conditional exit as before.

## Result

`interpbench` z80 80cc-sp 28.7M → 4.9M ticks, +9 B (llvmz80 4.3M). The benchmark now loads
its registers from a volatile zero so no compiler can do this and it measures 28.7M again. Not covered: a local
pointer through a `struct` copy helper, `memset`/`memcpy` of a local (calls), a pointer
that is compared and then used after a `CONV`, anything with `volatile`.
