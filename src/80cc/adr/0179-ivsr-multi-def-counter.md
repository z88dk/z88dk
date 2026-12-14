# ADR 0179 — An IVSR counter may have several definitions before the loop

Status: **Accepted**. On by default. Opt out with `--opt-disable=ivsr-anyinit`.
Regression tests: `test/suites/long_ir/ivsrinit.c` (the `k * s` running-sum shape on
15 builds, plus an asm check that `idx_nested()` has no `l_mult` call; and a
nested-run-counter shape that produces wrong output when the relaxation is not
vetted by reachability).

## Context

`stdcbench` (z80-bench, size preset) trailed llvm-z80 62.3M by 86.6M cycles. About
17 % of the run was the 16-bit multiply helper, called from `c90base-immul.c`'s inner
index `k * s`. `ivsr-mul` can keep `k * N` as a running sum, but its counter `k` is
declared `unsigned int i = 0, j = 0, k = 0;` and is then initialised again in the
`for (k = 0; ...)`. `ivsr_basic_iv` required exactly one out-of-loop def, so the
declaration initialiser disqualified the counter and no reduction fired.

## Decision

`ivsr-anyinit` (gate, default on): a basic IV is still recognised when it has several
defs outside the loop; the start value is the last def in the preheader `ph`. The
extra defs are allowed unless one of them sits in a block that is **mutually
reachable with the loop header** (on a cycle through the loop): such a block can run
between two entries to the loop, so its update is a second step.

An execution between two entries to the loop is a path h → … → h, and every block on
it reaches h and is reached from h. A block that is not mutually reachable with h
therefore runs either before the preheader — whose last def is then the start value —
or after the loop exit, and cannot change what the loop starts with.

The relaxation feeds both consumers differently:

- `ivsr-mul` (a counter times a loop-invariant value becomes a running sum) takes
  every vetted counter. This is the stdcbench win.
- The pointer strength reduction (`ir_opt_ivsr`) takes a vetted counter only when the
  step pays: the base must be a **frame** address (an `IR_LEA`), where rebuilding
  `base + index` per access is dear (`push ix; pop hl` in sp mode), and the exit test
  must be a strict `iv < bound` that LFTR can rewrite into the pointer compare. Over
  a constant address or a pointer parameter the rebuild is one `ld`/`add`, and the
  extra loop-carried pointer has nowhere to live: it spills to a frame slot. With a
  `<=` test LFTR cannot drop the index, so the pointer is a redundant second
  loop-carried value. Both cases cost bytes AND ticks. The first cut stepped those
  pointers too and cost stdcbench 127 B and 2.6 M cycles — the pointer pass is where
  the size regression came from.

The first cut ignored the extra defs entirely and miscompiled `rle`: its outer `while`
index is initialised at its declaration and updated both before and inside a nested
run-counting loop, whose blocks sit outside the outer loop's contiguous
header..latch span (the natural loop body is not contiguous). The relaxation treated
the inner update as an initialiser and stepped the outer `in[i]` walk once per outer
trip instead of once per input byte. The inner block reaches the outer header and is
reached from it, so the reachability test rejects it.

A dominance check was tried first and was far too strict: every corpus cell went back
to HEAD code (0/82 changed), because a decl initialiser in a branch that merely
precedes the preheader does not dominate it, yet is harmless (the preheader's def
overwrites it). Mutual reachability keeps those reductions.

## Validation found: DE pointer home vs a word store from a narrowed byte

The `maskstore` regression test (narrowed byte stored to a word) failed on 8085 with
the relaxation. The pointer `t + i` was homed in DE (`de-ptr` home). `op_de_clean`
admitted the store `ST_MEM [home], value` as DE-clean because the *value* vreg was
width 1, but the destination element was a word, so `gen_st_mem` took the word-store
path (`load value; ex de,hl; ...`), which clobbers DE — the home. The byte-store
criterion in `gen_st_mem` keys on the destination element width
(`kind_scalar_width(mem.elem) <= 1`); the region proof now mirrors it, so a widened
byte store through the pointer home flushes and drops the home first, exactly as a
word value already did (`de-ptr-wstore`).

## Results

`stdcbench` (z80-bench):

| preset | cycles | bytes over empty |
|---|---|---|
| size (−O2) | 86,550,745 → **81,188,745** (−6.20 %) | 5,066 → **5,098** (+32) |
| speed (−O2 -fframe-pointer) | 83,186,315 → **77,743,515** (−6.54 %) | 4,949 → **4,972** (+23) |

The residual +32 B is the extra running sum in `imul_mm` spilling to a frame slot (the
outer `i*s` sum holds IY across the inner loop) — not the pointer pass. The relaxation
as first cut, stepping pointers over constant and parameter bases too, was
83,712,345/5,191 B: +127 B and +2.6 M cycles worse than leaving those pointers alone.

82-cell corpus vs the branch HEAD: **−18,585,600 ticks, −18 B**, 2 cells changed
(`localbench` fp −8.5 M/−5 B, sp −10.1 M/−13 B), none wrong — a win on both axes.
`--opt-disable=ivsr-anyinit` is byte-identical to HEAD on all 82 cells. `rle` and
`maskstore` are correct on every CPU again.

## Traps

1. An out-of-span def is not automatically an initialiser: across a non-contiguous
   natural loop, a def in the loop body can be classified outside. Mutual
   reachability with the header, not position, decides.
2. A DE-homed pointer with a store whose *value* is a byte can still be a word store
   when the destination element is wider; the destination, not the value vreg, picks
   the emitter path.
