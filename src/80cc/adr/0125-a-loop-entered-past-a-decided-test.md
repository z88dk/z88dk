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
3. The latch `l` must be the highest-numbered block of the loop. The
   allocator and lowerer find loops by block index, so blocks numbered after
   `h` would fall outside the loop's span. `sieve` showed it: the cheap
   top-of-stack slot went to a read-only variable and +6 % ticks followed.
   Such loops are left alone.
4. `h` moves to just behind `l` (a block permutation, remapping every branch
   label, including `IR_DEREF_CMP_BR` and `IR_COPY_STEP_BRZ`). The loop is now
   bottom-tested, as a do-while is, and every loop pass and the lowerer have
   always handled that shape.
5. `h`'s branches are rewritten so the conditional edge is the back edge and
   the unconditional one leaves the loop. A trip then costs one jump.
6. Unreachable blocks are pruned.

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

Corpus, 858 cells, against the compiler before rotation: **-3868 B**, 540
cells changed, 56 larger (largest +10 B, `vecbench` Rabbit fp). Rotation alone
is -320 B. Ticks: no failing cell, 667 faster, **15 slower** (worst +0.12 %,
`charmulbench` r800 fp; the rest under 0.05 %), total -1.1 %. Biggest wins:
`ptrbench` -4.4 %, `rle` -3.9 %, `localbench` -3.5 %, `strbench` -3.1 %.
`charbench` is +74 B over its 26 cells and 1.8 % faster. `sieve` and `lexbench`
are unchanged. `enigma` is 4.5 % faster in sp mode.

Without rule 3 the same scan had 41 slower cells, worst `sieve` vm1 +15 % and
`lexbench` z80 +7.5 %. The cause was the index span, not the layout itself.
Loops with later-numbered blocks, typically a nested loop or an `if` body, are
skipped. Teaching the allocator real loop membership would let them in.

## Tests

`long_ir/looprot.c` — entry known true, known false, byte counter at the edge,
negative start, unsigned `<=`, `break`, `continue`, a long counter.
Existing tests that the layout broke and now pin it: `sumloop`, `triploops`,
`ivpair`, `bcsavegrp`, `cmpsign`, `ivnu`, `strlenlit`.
