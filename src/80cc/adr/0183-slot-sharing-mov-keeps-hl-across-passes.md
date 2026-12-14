# ADR 0183 — A width-4 slot-sharing MOV keeps HL across the lazy-spill passes

Status: **Accepted**. Bug fix, on by default with lazy spill. No new gate.
Regression test: `test/suites/long_ir/spillparity.c` (the z80 fp row fails
when the MOV clobbers HL and the shift reloads the elided slot).

## Context

Two-pass lazy spill elides pass-1 spill stores in pass 2. `gen_mov`'s width-4
slot-sharing rung ("dst and src share one frame slot, so the copy is a no-op")
tested the DEHL register cache: it refused the no-op when `dehl_has(src)` was
true. That cache state can differ between the passes because an elided store
no longer invalidates it, so the rung decided differently in pass 2 and read a
slot whose store pass 1 had marked dead.

`conv.c:319` (`shr_wide_count(vm1, n)`) is the witness. `LD_MEM vm1` lands in
the TOS slot; its store is dead and elided in pass 2. The following width-4
`MOV` copies `n` from a source sharing that slot.

- Pass 1 emits the TOS store (`pop de; push hl`), which clears the DEHL cache.
  The MOV takes the slot-sharing no-op path, leaving HL holding `vm1`; the
  shift records that HL cache read.
- Pass 2 skips the store, so the DEHL cache still names `n`. The old rung
  refuses the no-op, emits `load_to_dehl(n)` (`ld hl,bc`), clobbers HL, and the
  shift falls back to reloading `vm1`'s now-elided slot.

The DEHL-presence check cannot simply be dropped: when a width-4 value's
slot store was skipped (`cache_dehl_no_spill`, dead-dst or lazy-dead paths),
its slot is stale and a slot-sharing copy must materialise the destination
slot.

## Decision

- Track `rs.dehl_stale` next to `rs.dehl`. `cache_dehl()` defaults it set;
  paths that load a slot or store the value to its slot clear it; no-slot
  publishers (`cache_dehl_no_spill`, `emit_dehl_stack_push`, bytewise dead dst,
  stack pops, cross-BB/entry carries) set it. `gen_poststep` saves/restores it
  with the DEHL cache.
- In `gen_mov`'s width-4 slot-sharing rung:
  - if `!hl_has(src)` and (`!dehl_has(src)` or `!dehl_stale`), return the
    no-op (the shared slot already holds the value);
  - otherwise, when `dehl_has(src)` and the IX-frame destination offset fits,
    materialise the shared slot from the DEHL invariant (`C/B` low, `E/D`
    high) with four `ld (ix+d),r` byte stores. This writes the slot but leaves
    HL, DE, BC and the cache beliefs untouched, so the two passes stay
    consistent even when one of them elided the source's store;
  - otherwise keep the existing `load_to_dehl`/`store_dehl_finalize` path
    (notably the `hl_has(src)` and frameless/out-of-range cases).

## Consequences

- The width-4 slot-sharing rung no longer drops a pass-1 HL cache hit when
  pass 2 skips a dead store. `conv.c:319` passes, and `spillparity.c` checks
  the shape on the CPU/frame matrix.
- Coherent DEHL-cached sources share the slot as a no-op even when their cache
  entry is present; stale ones still write the shared slot before any reader.
- The z80 bench corpus is byte- and tick-identical to the previous compiler;
  other CPUs are checked by the all-CPU matrix. `--opt-disable=lazy-spill`
  remains the opt-out for the lazy-spill path itself.
