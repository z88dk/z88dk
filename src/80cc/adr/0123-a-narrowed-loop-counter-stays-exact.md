# ADR 0123 — A narrowed loop counter stays exact

Status: **Accepted**. Gated: `--opt-disable=iv-narrow` (the pass), with the
checks below part of the pass. Found by running probes, never by reading asm.

## Context

`ir_opt_narrow_iv` retypes a loop counter proven to stay in 0..255 to a byte.
Everything downstream relies on one promise: every use of the byte counter
widens it again on load. Four ways to break that were found in December 2026.

1. A compare against a small constant in the header or body that does not end
   the loop, such as `if (i < 10)` at the top of a do-while. The pass took it
   for the loop bound, so a counter that runs to 1000 was narrowed to a byte.
2. A step inside a nested loop. It runs many times per test, so the range proof
   covered the wrong number of steps.
3. A counter stored to memory. `IR_ST_MEM` stores the width of its value vreg,
   not the width of the destination. `a[i & 7] = i`, `*gp = i` and `gi = i`
   wrote one byte and left the high byte stale.
4. A byte home in `E` (slot-backed) with a fused compare and branch. The fused
   form consumes the branch op, so the flush that keyed on a standalone `BR`
   never ran, and the back edge left the slot stale.

## Decision

1. **The test must end the loop.** `niv_test_exits`: the false edge of the
   counter's compare or branch leaves the loop body, and the compare flag has
   no other reader. Both the up and the down shape require it.
2. **The step runs once per test.** `niv_step_once`: a single `INC` or `DEC` in
   a block that is not on a cycle that avoids the header.
3. **A counter that is stored is not narrowed.** `IvClass.is_stored`, set for
   any `IR_ST_MEM` whose value is the counter.
4. **A fused compare flushes the byte home.** The lowerer flushes a dirty `E`
   before a compare that feeds the block's final branch, as it already does
   before a plain `BR`.

## Consequences

Before the fix, 7 of 10 loop shapes and 6 of 12 store shapes miscompiled. After
it every one passes on 8080, 8085, gbz80 and z80, and on all 15 `long_ir`
targets. Size scan, 858 cells: 52 changed, only `queenbench` and `structbench`;
`queenbench` is 0.3 % to 3.6 % faster on every CPU, `structbench` within 0.7 %
either way. The change is a correctness fix; the numbers say what it costs.

## Tests

`long_ir/ivnarrow_exits.c`, `long_ir/ivnarrow_store.c`.
