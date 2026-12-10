# ADR 0169 — The same arithmetic chain in a dominated block is computed once

Status: **Rejected** (implemented, measured, removed). No option remains.

## Context

`ir_opt_cse` works inside one block. After ADR 0168 hoisted `Int_Loc * 100` out of `Proc_8`'s loop, the same chain
was still evaluated again after the loop, in a block the pre-header dominates.

## Decision

`ir_opt_cse_global` walks the dominator tree with a scoped table of available expressions (kind, immediate, symbol,
operands). An op that matches an entry from a dominating block is dropped, and its result renamed to the earlier one.
It is sound only where both ops are single-def and each operand cannot change between them: never written, or written
once outside every loop that holds either op (a single def inside a loop is re-run each trip, so the earlier value
would be stale). The earlier op dominates the later one, so it also dominates every use of the later result.

Two soundness rules came from existing tests (`cseebb.c` failed on the first version of this pass):

- A parameter is also defined at entry, so any op def of it makes it multi-def. `r = r + 1` on a parameter was
  taken for a single def and a chain on `r` was shared across the update.
- Dominance here is between blocks, but a block can branch away in the middle (`a || chain == 1` leaves the block at
  `BR_COND` and carries on with the right operand). Ops after a block's first branch run only on the fall-through,
  so they cannot stand in for the same chain in a block the jump reaches directly. An entry can serve another block
  only if it comes before its own block's first branch.

Two refinements decide whether a match is worth keeping:

- A copy of a value that cannot change (`MOV d <- s` with `s` written once outside every loop, or never) lets the
  keys see through it, and its uses are renamed. Word copies survive the byte-only copy propagation, and they hid the
  match in `Proc_8`. The pass therefore runs after copy propagation.
- Sharing keeps the value in a slot, which costs a reload dearer than one or two ops. Matches are tentative: any
  removed chain whose cost, counted back from each value something still reads, is under `GCSE_MIN` (3) simple ops
  is put back. Without this, CSE alone made Dhrystone slower (13,630,216 -> 13,687,216).

The dominator tree uses the same helper as LICM (`licm_dom_info`); the immediate dominator of a block is its
strict dominator with the most dominators, so the walk is quadratic, not cubic, in the number of blocks.

## Results (z80, speed preset)

With ADR 0168, Dhrystone 13,834,216 -> 13,131,216 (-5.1%, 42 bytes smaller); CoreMark and the other programs are
unchanged. The size preset (-O2, sp mode) goes 14,281,220 -> 13,669,220 (-4.3%, 26 bytes smaller), and
--opt-code-size (both passes off) 15,095,262 -> 14,891,262. Neither pass alone reaches that: `proc8` shows 21
shift/add steps with both off, 21 with only LICM and 20 with only CSE, 15 with both.

Across the 7,270-file corpus 102 compiles change: 51 sp files shrink 1.4% in instructions (30 smaller, 15 larger)
and 51 fp files 1.1%, so the pass is not specific to frame-pointer mode.

## A bug worth remembering

The rename step rewrote every use of an aliased value, including the aliasing `MOV d <- sv` itself, which became the
self-move `MOV sv <- sv`. DCE keeps a self-move, so any function with one real removal kept a copy of each alias in
the loop pre-header and the values stayed live across calls: `bshiftspan.c` grew 3% and Dhrystone lost a third of
its gain. The copy is now skipped, so it has no readers and DCE drops it (`cse_global_size.ok`).

## Why it was removed

Measured on code that was not written for it: the simcity ZX build (17 files, both modes), the z88dk examples
(146 files) and the z80-bench programs (44 files). Only `dhry_2.c` changed; simcity and the examples did not change with `cse-global` alone. Across the 7,270-file regression corpus it changed 102
compiles, nearly all `long_ir` tests written for these passes. The only real program it helps is Dhrystone, whose
`Proc_8` row address it was found on; that is a benchmark artefact, not a pattern. It cost about 450 lines of
`ir_opt.c` (`ir_opt_cse_global` and the dominator walk) and two soundness bugs found after the first version looked finished,
the second by comparing a pass-on build against a pass-off one. The code is not in the tree; this record keeps the
measurement so the idea is not tried again for Dhrystone's sake alone.
