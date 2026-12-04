# ADR 0125 — A loop entered past a test the preheader already decided

Status: **Accepted**. Gated: `--opt-disable=loop-entry`, and
`--opt-disable=byte-home-alias` for the byte-home carry it relies on.

## Context

After rotation (ADR 0124) a top-tested loop still runs its first test. When
the preheader just set the counter to a constant, `for (i = 0; i < 8; i++)`,
the answer is known at compile time. The entry jump and the first test are
wasted.

Doing it in place was tried first: retarget the preheader to the first body
block and leave the test block where it is. That makes the loop enter in the
middle of its own region. The lowerer's top-of-stack slot tricks and its home
regions assume a loop is entered at its head. Result: net -4 B over 8080 and
z80, with `lshiftbench` +33 B.

## Decision

`ir_opt_enter_loop`, run late, just before allocation:

1. `p: ...; v = K; BR h` into `h: flag = v CMP K2; BR_ZERO flag,T; BR F`, where
   `h` holds nothing else, `flag` has no other reader, `v` is stable and its
   last definition in `p` is a constant, and the only other predecessor of `h`
   is the latch `l`, after `h`. Then `p` branches straight to the outcome.
2. The target skips empty forwarding blocks, so the loop's back edge and its
   entry name the same block.
3. `h` moves to just behind `l` (a block permutation, remapping every branch
   label, including `IR_DEREF_CMP_BR` and `IR_COPY_STEP_BRZ`). The loop is now
   bottom-tested, as a do-while is, and every loop pass and the lowerer have
   always handled that shape.
4. `h`'s branches are rewritten so the conditional edge is the back edge and
   the unconditional one leaves the loop. A trip then costs one jump.
5. Unreachable blocks are pruned.

Four faults the new layout exposed, each fixed where it lives:
- **Byte home through a trampoline.** An empty block passed the register carry
  on for a word home only. A byte home now passes its value and its dirtiness
  too (`byte-home-alias`).
- **Merge through a trampoline.** The flush before a back edge or merge counted
  the predecessors of the block after the trampoline, not of the trampoline. A
  trampoline reached from two blocks is a merge.
- **`add iy,bc` from a windowed BC home.** The index-home add took a call-split
  value as "already in BC". It is only in BC after its entry reload, so it now
  asks whether BC holds it.
- **`prune_unreachable` and the fused branch ops.** It did not remap
  `IR_DEREF_CMP_BR` or `IR_COPY_STEP_BRZ`. It ran early, before those ops
  existed, so this was latent.

## Consequences

Corpus, 858 cells, against the compiler before rotation: **-4772 B**, 628 cells
changed, 56 larger (largest +10 B, `vecbench` Rabbit fp). Of that, rotation is
-320 B. Ticks: no failing cell, 667 faster, **41 slower**, total -1.0 %. The
slower cells are `sieve` (vm1 +15 %, ez80 +8.5 %), `lexbench` (z80, z80n,
z180 +7 %), `widthbench`, `cmpbench`, `rle`. They are not the mechanism. The
new block order shifts slot and register choices in the same function (the
home map of `lexbench` changes), and for those functions the shift costs more
than the jump saves. `enigma` is 4.5 % faster in sp mode.

Nothing in the allocator prices that shift. If a function must be kept as it
was, `IR_OFF=loop-entry`.

## Tests

`long_ir/looprot.c` — entry known true, known false, byte counter at the edge,
negative start, unsigned `<=`, `break`, `continue`, a long counter.
Existing tests that the layout broke and now pin it: `sumloop`, `triploops`,
`ivpair`, `bcsavegrp`, `cmpsign`, `ivnu`, `strlenlit`.
