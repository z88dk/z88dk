# ADR 0161 — Lower blocks behind their forward predecessors

Status: **Accepted**. `bb-order` and `bb-order-pick` are on by default;
`--opt-disable=bb-order` keeps the builder's block order and
`--opt-disable=bb-order-pick` keeps the renumbered order without the estimate check.
Test: `test/suites/long_ir/bborder.c` (asm check on z80, plus a build with the
switch off).

## Context

lexbench was 1.4% slower than master on the Rabbit 4000 and 6000 (and faster on
the Rabbit 2000A, where the same code pays). Its `classify()` takes the character in HL under
`__z88dk_fastcall` and tests it against ranges; the digit test reads it from the
stack slot (`ld hl,0; add hl,sp; ld a,(hl)`), which forces a `push hl` on entry and
`add sp,2` on every return. HL is intact on the one path into that block.

The lowerer carries HL/BC/DE beliefs into a block only when every predecessor is
already lowered, and it walks blocks in id order. The digit test is block 4 and its
only predecessor is block 6, so it was lowered first and began cold. The text is
rearranged afterwards (block layout), which is why the asm order looked fine.

## Decision

1. **`bb-order`** (`ir_opt_bb_order`, run before the vreg compaction). Renumber the
   blocks into a topological order of the forward edges, moving as little as
   possible: back edges (found by a depth-first walk from the entry) are ignored, and
   the lowest current id among the blocks whose forward predecessors are placed comes
   next. An order that already satisfies this is left alone.
2. **`bb-order-pick`** (`ir_lower_func`). When the pass moved blocks, render a
   pristine clone with the original order as well, and keep the new order only if
   the tick estimate says it is at least 5% faster. When the original wins, the veto
   stays on for the other alternative renders of that function.

## Tried and rejected

- **A full reverse-postorder renumbering.** It also carried HL into `classify` and
  helped sieve and listbench, but moved most multi-block functions: ticks geomean
  +0.24%, m4vcfe up to +36%, strbench up to +12%.
- **The minimal order without the choice.** Ticks geomean -0.10%, listbench -4% to
  -8%, lexbench -1% to -1.5% on the Rabbits, but lexbench +4.6% to +6.7% on z80, z180,
  r800, 8080 and vm1, interpbench +5.5% on ez80, sieve +3.3% on fp. The new order
  shifts which variable gets slot offset 0 in `lex()` (the loop counter lost
  `pop hl; inc hl; push hl`).
- **A 1% threshold** for the choice: the estimate called `lex()` 1.4% faster in the
  new order on z80, and it runs 6.7% slower. 10% lost listbench's gains.

## Results

At 5%, 41 benchmarks x 14 configurations (574 cells) against the compiler without
the change: ticks geomean -0.14%, bytes -28 over 574 builds, 22 cells faster by
more than 1% and none slower by more than 0.1% (predbench kc160, +0.09%).

- listbench: 8 of the 14 configurations, up to -8.2%.
- lexbench: 13 configurations, up to -1.6% (r4k 17.67M against master 17.63M: the
  gap is +0.27%, down from +1.4%).
- widthbench 8085 -7.1%; maskbench and searchbench on 8080 -0.8% for +33 and +36
  bytes.

## What is not fixed

- lexbench on the Rabbits is still 0.2% to 0.3% slower than master: `lex()` keeps
  the old order because the estimate does not clear 5%.
- Slot-0 scoring still depends on block order. That is the cause of the regressions
  above, and this pick only avoids them.
