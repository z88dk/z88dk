# ADR 0168 — Loop-invariant arithmetic chains are hoisted out of the loop

Status: **Rejected** (implemented, measured, removed). No option remains.

## Context

LICM moved only `IR_LD_SYM` and `IR_LEA` (its own comment called that a first cut). A constant row size expands in
the AST into a chain of `SHL`/`ADD` ops on the row index, which is invariant in an inner loop over the column.
Dhrystone's `Proc_8` (`Arr_2[Int_Loc][Int_Index] = Int_Loc` over `Int_Index`) ran an eight-op `Int_Loc * 100` chain
on every trip, and again after the loop. sdcc trunk computes it once before the loop, keeps the result in a frame slot
and reuses it after the loop (read from its assembly output for `dhry_2.c`); llvm and 80cc recomputed it.

## Decision

`licm_hoist_arith` finds, per outermost loop with a unique pre-header, the pure ops (`ADD SUB RSUB AND OR XOR SHL
SHR NEG NOT MUL` and the width conversions) that are single-def and whose operands are defined outside the loop or by
an op already found invariant. A chain is hoisted only when it is worth a value living across the loop: the invariant
ops feeding a root that something in the loop still reads must cost at least `LICM_ARITH_MIN` (3) simple ops (a `MUL`
counts 4). A lone `i + 1` stays: holding it costs a register or a slot reload. Pure ops cannot trap, so running a
chain when the loop runs zero times is only a small waste. The ops move to the pre-header in discovery order, so every
operand is defined before its user.

Under `--opt-code-size` the pass does not run: the hoisted value usually lives in a slot, which costs bytes (+41 on
Dhrystone in sp mode for a 0.5% cycle gain).

## Results (z80, speed preset)

LICM alone: Dhrystone 13,630,216 -> 13,495,216 (-1.0%), +23 bytes. With ADR 0169 the pair gives 13,428,216 (-2.9% from
the start of this series, the same code size). The loop body in `Proc_8` is the four ops that depend on the index.

## Not done

Hoisting out of an inner loop that is nested in a conditional block, and treating a loop that provably runs once
differently. Neither matters for the benchmarks; both are only slower, never wrong.

## Why it was removed

Measured on code that was not written for it: the simcity ZX build (17 files, both modes), the z88dk examples
(146 files) and the z80-bench programs (44 files). Only `dhry_2.c` changed, and `coniotest.c` from the examples got 9 instructions larger in sp mode with `licm-arith` on; simcity did not change. Across the 7,270-file regression corpus it changed 102
compiles, nearly all `long_ir` tests written for these passes. The only real program it helps is Dhrystone, whose
`Proc_8` row address it was found on; that is a benchmark artefact, not a pattern. It cost about 450 lines of
`ir_opt.c` (`licm_hoist_arith` and the dominator walk) and two soundness bugs found after the first version looked finished,
the second by comparing a pass-on build against a pass-off one. The code is not in the tree; this record keeps the
measurement so the idea is not tried again for Dhrystone's sake alone.
