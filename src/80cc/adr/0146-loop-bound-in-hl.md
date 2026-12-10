# ADR 0146 — A loop bound held in HL, and the stack-top compare

Status: **Accepted**. Both are on by default (`tos-bound-cmp`, `hl-pin`), each has
an `--opt-disable` switch, and `test/suites/long_ir/tosbound.c` covers them.

## Context

`while (p < end)` with `p` in BC and `end` in a stack slot tested the bound on
every iteration through an address walk: `ld hl,0; add hl,sp; ld a,c; sub (hl);
inc hl; ld a,b; sbc a,(hl)`, 49 T. `charbench` has two such loops and spends about
7M of its 27.5M ticks there; x80cc compares against immediates because it inlines
the call and `end` becomes a constant. Inlining the two functions in 80cc was
measured and is slower (30.0M against 27.5M), so the gap is the test, not the call.

## Decision

1. **`tos-bound-cmp`.** When the bound is the top word of the stack, read it with
   `pop hl; push hl` and subtract through HL: 37 T, 6 bytes instead of 9.
   `charbench` 27.55M to 26.00M (z80), 30.89M to 29.60M (8080).
2. **`hl-pin`.** When nothing else in the loop writes HL, load the bound once in
   the loop's preheader and test with `ld a,c; sub l; ld a,b; sbc a,h`, 28 T with
   the branch. `charbench` 26.00M to 24.64M, `hashbench` 32.48M to 31.62M (z80).

`hl-pin` is not decided from the IR. `hlpin_plan` finds a loop with one preheader
(a single entering edge, ending in `BR header`), a `BC < spilled bound` test fused
with its branch, and a bound the loop never writes; sp mode and speed mode only.
The lowerer then watches: `vemit` runs `instr_effects` on every line emitted in
the loop's blocks, and a line that may write HL, or that the effects model does not
know (a call, `ldir`, `exx`, `ex de,hl`, any `ld l,...`), counts as a violation.
A violation, or a pinned compare that was never emitted, makes the function render
again with the pin off, the same discardable-render retry the dead-frame and
dead-store passes use. The pin therefore never rests on a list of safe operations.

## Consequences

- Only `charbench` and `hashbench` change across the 30 benchmark suites on z80 and
  8080. On 8080 the loops write HL (`ex de,hl`, DE-based pointer steps), so the pin
  steps aside there.
- A function that is pinned and then falls back is lowered twice: a compile-time
  cost, not a code cost.
- The preheader needs one entering edge and a direct `BR`; loops entered another way
  keep the stack-top compare.
- Not done: the same bound for `ix`/`iy` homes, a bound in HL across a loop that
  also needs HL for a pointer, and register arguments for static functions, which is
  the larger part of `hashbench`'s `key_eq` (see the optimisation handover).
