# ADR 0171 — A call to a pure function with unchanging arguments is made once

Status: **Accepted**. On by default; `--opt-disable=licm-call` turns it off.
Regression test: `test/suites/long_ir/licmcall.c`.

## Context

Nine benchmarks repeat one call `REPS` times over data the loop does not touch
(`crc ^= crc32(buffer, 1024)` 63 times). llvm-z80 runs several of them in a
fraction of the ticks (crcbench 3.8M against 107M here) by making the call once. It does not
evaluate anything at compile time: the called functions are still emitted and
run. The same shape is common in ordinary code: `for (i = 0; i < strlen(s); i++)`,
`abs()` or a `min()` of values the loop does not change.

`ir_opt_licm` hoists only `IR_LD_SYM` and `IR_LEA`. A call was never a candidate.

## Decision

`ir_opt_licm_calls`, run straight after `ir_opt_licm`, moves a call out of a loop
when all of this holds:

1. The callee is `pure_fn` (ADR 0145), called directly.
2. Every op in the loop is effect-free (`ir_op_effect_free`: `pure_op_ok` without
   the frame stores) or a call to a pure function. A store, an impure call, a
   volatile or port access, or a `switch` in the loop keeps the call where it is.
   Nothing in the loop can then change what a pure callee reads.
3. Each argument is invariant: not written in the loop, or written once there by a
   plain value op (a constant, a symbol address, a copy, a conversion, add, shift,
   and so on) over invariant operands. Those producers move with the call.
4. The result is written only by that call.
5. The call's block dominates every block that leaves the loop. The call then runs
   on every path out of the loop, so a hoisted call is never made where the
   original would not have made it, and a loop entered zero times never makes it.

The call, its `IR_PUSH_ARG` ops and its producers go to the loop's entry edge. If
the only outside predecessor falls straight into the header the ops go at the end
of that block; if it is a guard (`BR_ZERO` that may skip the loop) they go into a
new block on the edge to the header, which only the entering path runs.

Loops are tried innermost first, one call per round, until nothing moves.

## What it assumes

Pure here means read-only (GCC's `pure`), so a hoisted call also assumes nothing outside
the loop changes what it reads while the loop runs: no interrupt handler, DMA or
hardware, unless the access is `volatile`. A loop that polls a flag through a function
needs the flag `volatile`, as one that reads it directly already does. ADR 0173 has the
detail and the example.

## What it does not reach

- **A loop that tests its bound at the top.** The call sits after the exit test,
  so it does not dominate that exit and stays. Counted loops with a constant
  count are already rotated by the time this runs and are covered;
  `for (i = 0; i < n; i++)` with a run-time `n` is not. Hoisting out of these
  needs the loop rotated behind a guard.
- **A call in an inner loop's body when the inner loop has its own guard.** The
  guard is not folded yet, so the call does not dominate the outer loop's exits.
- **A callee that is not pure.** `vm_run` in interpbench indexes a local array, so
  its address is taken and ADR 0145 does not call it pure. interpbench does not
  change.
- Arguments loaded from memory (`LD_MEM`) are not treated as invariant, even when
  the loop has no stores.

## Result (z80, bytes / ticks)

| benchmark | off | on |
|---|---|---|
| crcbench fp | 5044 / 107.47M | 5083 / 2.23M |
| intbench fp | 4860 / 32.40M | 4881 / 4.74M |
| charbench fp | 4680 / 24.50M | 4688 / 0.91M |
| fixedbench fp | 3942 / 14.01M | 3956 / 0.28M |
| charmulbench fp | 3895 / 4.10M | 3918 / 0.25M |
| lexbench fp | 4380 / 35.53M | 4388 / 1.14M |
| ptrbench fp | 6973 / 9.82M | 6998 / 0.83M |
| m4kadane fp | 3584 / 2.32M | 3583 / 0.15M |
| m4pangram fp | 3652 / 28.97M | 3656 / 0.25M |
| interpbench fp | 3766 / 27.59M | unchanged |

Those are the nine of the 41 benchmarks that change; the other 32 are byte and tick
identical. The sp column moves the same way. Binaries grow by 8 to 44 bytes: the result is
live across the loop, and a guarded loop gets one more block.

These benchmarks repeat one computation, so the matrix marks the ticks of these
nine as not comparable (`FOLD` in `test/suites/benchsite/template.html`).
