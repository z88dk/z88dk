# ADR 0139 — Dead-slot drop is not extended to 4-byte values

Status: **Rejected** (not shipped). Two attempts, 13 October 2026. The 2-byte
form, `dead-slot-drop` (a0a3b7030b, corpus −1227 B, none larger), is accepted
and unchanged by this ADR.

## Context

`dead-slot-drop` re-renders a function after dropping the frame slots of values
of width 2 or less that the render never touched, as `ir_assign_slots` then runs
again. The idea was to extend the same trust to 4-byte values whose every
definition is a no-slot path (the `IR_WIDENOSLOT` probe reported TRUST=yes).

## First attempt

Size: empire `--math32` sp −43 B, fp −295 B; 124 suite files net **−1268 B**
(sp −778, fp −490). But md5 on 8080 and 8085 **+320 B** and +0.4 % / +0.02 %
ticks, `longmemrhs` fp **+94 B**, `sdcccall` fp +16 B. Reverted.

It was also unsound. The whole-frame drop (`frame_fully_dead`, then a frameless
re-lower) has **no re-render check**. With 4-byte trust it miscompiled 19
`long_ir` tests (`mux`, `pack16`, `dsshare`, `rotl32_8080`): a raw read got
`slot_off == -1` and emitted `ld hl,-1; add hl,sp`. Only the partial drop
(`dsd_viol`) is checked.

Dropping slots re-packs the frame and can move a word off offset 0, where fp
mode on z80, z180 and z80n uses `pop`/`push` (2 B) instead of `ld (ix+d),hl`
(6 B). Slot assignment is first-fit and does not know that.

## Second attempt

It found two causes outside the lever itself:

- **Operand-swap leak.** The lowerer swaps commutative operands in place, and
  only undoes it between the two lazy-spill passes, so a re-render started from
  the previous render's mutated IR. Restoring every op's `src[0]`/`src[1]` at
  each retry (`retry-ir-restore`) made a forced re-render byte-identical to the
  first (md5 `Transform` was 124456 B against 121768 B).
- **Stale `L.cur_frameless`.** The global kept the previous function's value
  into the next function's early passes. `fp_active()` returns 1 when it is set,
  so `want_pushes` inserted `IR_PUSH_DEHL_LONG`, which blocks the in-place long
  read. Clearing it at the top of `ir_lower_func_body` (`frameless-reset`) also
  removed the `longmemrhs` fp +94 B, and the leak exists without the drop.

With those, the gate on against off was sp −777 B and fp −511 B (before the
last fixes); empire `--math32` sp 21540 to 21361, fp 22491 to 22196; startrek
`--math32` sp −96, fp −70. The full gauntlet on the final tree: gates-off
byte-identical to the corpus, `long_ir` 1145 pass lines, ticks 683 the same,
40 faster, 3 slower (`lshiftbench` r2ka/r4k/r6k sp, +0.001 to 0.002 %, caused
by `retry-ir-restore`). A size guard (`dead-slot-guard`) compares against the
pre-drop render; a seed of offset 0 from measured slot accesses
(`slot-hot-measured`) gave nothing and was removed.

The source note ends there. It records no decision to ship the second attempt,
so this ADR records the extension as not shipped.

## Why refused

For md5 `Transform` the drop attempt hit `dsd_viol`, rolled back, and the final
code still differed from a never-dropped compile, which was never explained.
Widths 3, 6 and 8 showed zero opportunity in `empire`, `startrek`, `clisp`,
`adv_a`, `eliza`, `enigma` and `mm`.

## To reopen

Start by making a rolled-back compile byte-identical to a never-dropped one, and
put a re-render check on the whole-frame path. A better first step is slot
ordering: give offset 0 to the most used word slot in fp mode, after measuring
per-function offset-0 occupancy.
