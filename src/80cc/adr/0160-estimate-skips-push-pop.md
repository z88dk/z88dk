# ADR 0160 — The tick estimate skips `push R; pop R`

Status: **Accepted**. `rt-pushpop` is on by default; `--opt-disable=rt-pushpop`
counts the pair again. Test: `test/suites/long_ir/rtpushpop.c` (asm check on z80,
plus a build with the switch off).

## Context

sieve was 0.5% slower than master on z80, z80n and z180, 0.3% on fp and r800.
A per-commit bisect (on the pre-copt output of `sieve_count`, good = the counter
`i_sq` in IY) found `13ebf0d954`, which added `rearb-ticks-guard`: the guard refuses
a vetoed render taken for its size when its estimate is more than 1% (then 4%)
slower. `--opt-disable=rearb-ticks-guard` restores master's ticks.

For `sieve_count` the vetoed render (201 bytes, `i_sq` in IY) was estimated at
250,423 ticks against 236,580 for the allocator's render (240 bytes, three
outer-loop variables in stack slots): 5.9% slower. It runs 0.5% faster.

A per-line dump of the estimate showed why. The IY render's inner loop (weight
1024) contained `push hl; pop hl` (21 ticks), which copt deletes (rule #AF in
`lib/80cc_rules.1`; the final asm has none), and the estimate runs before copt.
That pair cost 21,504 estimated ticks, more than the 4,576 the IY render saved in
the outer loop.

## Decision

`render_ticks` does not count an adjacent `push R; pop R` of the same operand.
Nothing between them can be a label, as a label is its own entry in the render.

## Results

41 benchmarks x 14 configurations (574 cells), against the compiler without the
change: eight cells changed, all faster, none slower.

- sieve: z80, z80n -0.52% (-34 bytes); z180 -0.29% (-29); r800 -0.32% (-30);
  fp -0.29% (-17). Master was 3,075,171 on z80; now 3,075,185.
- lshiftbench fp -0.73% (+8 bytes); vecbench fp -0.05% (-12); sortbench 8085 -2 bytes.

## What this does not fix

The estimate runs before copt, so any other pattern copt rewrites or deletes is
counted at its pre-copt cost. #AF was the one that mattered here; no others were
looked for.
