# ADR 0175 — The CSE-alias pick compares two complete lowerings

Status: **Accepted**. On by default; `--opt-disable=cse-alias-pick` keeps the alias render
unconditionally. Regression test: `test/suites/long_ir/aliaspick.c` (behaviour only).

## Context

When `cse-alias` rewrote something in a function, `ir_lower_func` rendered it a second time
with the alias CSE vetoed and kept the plain render unless the alias one was clearly smaller.
That comparison was made on the first render of each, before the later stages. The stages
after it (`slot0-pick`, DE re-arbitration) ran only for the alias render, because they were
guarded by "the plain render was not kept". So the alias render, scored before DE
re-arbitration, was compared against a plain render that never got it.

`interpbench`'s `vm_run` showed it: the alias render scored 496 bytes against 433 and was
dropped; the same render after DE re-arbitration holds `pc*2` in IY, has 40 fewer lines and
runs 10 % faster (28.7M → 25.9M ticks, z80). Running copt over both renders before comparing
moved the scores by 3–9 bytes, so the missing stage, not the missing peephole, was the cause.

## Decision

`ir_lower_func` runs the whole pipeline (bb-order pick, slot0 pick, DE re-arbitration) once with
alias CSE and, when it fired, once more on a pristine clone with it vetoed throughout. The
plain result is kept when it is no more than 2 bytes plus 1 % larger than the alias result.
The pipeline is `lower_pipeline`; the callee-cost record and the side effects on `f`
(`frame_size`, spill slots) are taken from the render that is kept.

## Result

z80 and 8080, all benchmarks, against the previous rule: `interpbench` z80 -9.8 % ticks,
-7 B; `divbench` 8080 -1.9 % ticks, -21 B; no other cell changes. Cost: one more pipeline run
for the functions where alias CSE fired.
