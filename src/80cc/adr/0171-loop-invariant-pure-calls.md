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

**A loop that tests at the top** (`for (i = 0; i < n; i++)` with a run-time `n`) leaves
the call after the exit test, so rule 5 fails: it may run no times. The call still moves
if it is certain to run on every trip once the test has passed: its block dominates every
latch and every exit except the header's own test. The entry edge then goes to a copy of
the header's test (`hoist_move_guarded`): when it fails the exit is taken as before, when
it passes a block holding the moved ops leads into the loop, whose own first test repeats
it. The header must end in its two branches and hold no call, so the copy shares nothing
with it. A call after a `break`, on some trips only, or after a store keeps its place.

Loops are tried innermost first, one call per round, until nothing moves.

## What it assumes

Pure here means read-only (GCC's `pure`), so a hoisted call also assumes nothing outside
the loop changes what it reads while the loop runs: no interrupt handler, DMA or
hardware, unless the access is `volatile`. A loop that polls a flag through a function
needs the flag `volatile`, as one that reads it directly already does. ADR 0173 has the
detail and the example.

## What it does not reach

- **A call that leaves an inner loop that has its own guard, further out.** The guard is not
  folded yet, so the call does not dominate the outer loop's exits; it moves out of the
  inner loop only.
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

These benchmarks repeat one computation, so any compiler that makes the call once gets a
result that is not comparable with the rest. The nine now OR a `volatile` zero (`rep_zero`)
into the data the call reads, once per rep. The compiler cannot prove the data is unchanged,
so no compiler (80cc, llvm, gcc) can make the call once, and every one does all REPS passes.
Checksums are unchanged and the cost is about 4k ticks (crcbench 113.281M against 113.277M
with `licm-call` off). The `licm-call` pass itself is unchanged and still fires on real code.

## On real code

A census compiled 1,157 files from `examples`, `support/benchmarks` and `libsrc` with the pass
off and on and compared the assembly. It changes one: `libsrc/target/trs80/fcntl/addext.c`
(`strlen(filespec)` in a loop condition), and only once the headers mark `strlen` pure
(ADR 0173). Making top-tested loops eligible changed that count by none. The other nine
`strlen`-in-a-loop-condition sites are blocked for the right reasons: an impure call in the
loop (`printf`), a store through a pointer that may alias the string, an argument that is
itself a call or changes each trip, or a literal already folded. Much of this code was
written with the call hoisted by hand (in `examples`, 41 uses assign `strlen` to a variable
against 6 in a loop condition), so the count is a lower bound for new code.

### What blocks it on real code

The same corpus, with a count of what stops a pure call in a loop (first stage: the first
op in the loop that is not effect-free; second stage: why a call in an otherwise clean loop
stays). `examples`: 39 of 289 compiled files have a pure call inside a loop. `support/benchmarks`:
none. `libsrc`: 17 of 757.

| `examples`, 233 pure calls blocked by a store or an impure call | calls |
|---|---|
| an argument is built in the loop (mostly varies each trip, so rightly left alone) | 144 |
| arguments from outside the loop, blocked by an impure call | 33 |
| arguments from outside the loop, blocked by a store | 20 |
| arguments are named objects or constants, blocked by an impure call | 23 |

So the calls that better memory knowledge could free are the 76 whose arguments are invariant by
construction: 56 behind an impure call and 20 behind a store. 30 of the 56 are `l_car` and `l_cdr`,
the list walkers of the `clisp` example; `printf` is 6 and `fgets`, `clg` and `getmov` 3 each.
In `libsrc` the number is 1. A clean loop that still does not hoist has an argument that changes
(29 of the 31 `libsrc` cases) or a call that is not on every trip (14 in `examples`).

Follow-ups, in the order the counts favour:

1. **Say what an I/O function can write.** `printf`, `putchar`, `gotoxy` and the like write
   only library state, never the caller's objects (LLVM's `inaccessiblememonly`). Marking them in
   the headers would let a pure call move past them. About 10 of the 56 sites.
2. **Write-set summaries.** Work out per function what it writes (ADR 0145's analysis already
   walks the body), so a pure call can move past an impure one, or a store, that provably does
   not touch what it reads. The rest of the 76, and the 20 behind a store; the article's case
   (`char *` against a global) stays unprovable.
3. **Float accumulator ops are effect-free.** `ACC_BINOP`, `ACC_UNOP` and `ACC_CMP` in a loop
   keep it from qualifying: 16 `libsrc` loops.
4. **A load as an invariant argument** (`strlen(node->name)`), which needs the same memory
   knowledge as 2. Not counted above: it is inside the 144.
5. **`loop-accum`**, the closed form of `acc ^= k` over a counted loop, which removes the loop
   that is left once the call has moved. Built and tested, then backed out (crcbench -31 bytes,
   intbench -18, nothing else changes); it is on the local branch `80cc-loop-accum-hold`.
   It also needs the 8085's counter (`IR_BRCOND_KTRIP`) understood: the first version ran a
   trip short there.
6. **A callee that indexes a local array** is not pure under ADR 0145 (interpbench's `vm_run`).

