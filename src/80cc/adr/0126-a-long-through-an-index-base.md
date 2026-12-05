# ADR 0126 — A long through an index base, and a stale slot under an in-place subtract

Status: **Accepted**. Gated: `--opt-disable=idx-long-load` for the load. The
subtract guard is a correctness fix and has no switch.

## Context

ADR 0118 made an index home an addressing mode for byte and word fields:
`ld a,(iy+d)`, `ld hl,(iy+d)`. A 32-bit field had no such form. A struct
pointer held in IY or IX still went back through HL for every long:

    push iy; pop hl; ld bc,N; add hl,bc
    ld e,(hl); inc hl; ld d,(hl); inc hl; ld a,(hl+); ld h,(hl); ld l,a; ex de,hl

16 bytes for each load. CP/M `write.c` has eight of them (the file control
block fields `record_nr`, `rwptr` and the like) and sdcc beat it by 48 bytes.

Reading the asm for that comparison also showed a lost update. The in-place
`x -= K` on a long slot read the slot, but the value was in registers: the
add before it had left its result in DE:BC without writing the slot. The add
form checks for that (`dehl_has`, `cur_stack_long_top`); the subtract did not.

## Decision

1. **A long load whose base is homed in IX or IY reads both halves at their
   displacements:** `ld hl,(iy+d)` for the low word, `ld de,(iy+d+2)` for the
   high word, DEHL as usual, 12 bytes. The displacement must leave `d+3`
   within the byte range. A far pointer value, and a load that feeds a byte
   reverse, keep their own paths. `idx_deref_reg` takes the width and checks
   the range for 1, 2 and 4.
2. **The in-place long subtract now has the add's guards.** It does not run
   when the value is in DEHL (or DE:BC), or at the top of the stack, because
   the slot is then stale.

## Consequences

Over the 858-cell corpus the load rung is 2900 B smaller on top of the loop
work, and no cell fails. CP/M `write.c`, z80, frame pointer, with `-DDEVICES`:
1358 to 1326 B against sdcc's 1310. `read.c`: 1336 to 1307 B against 1361.

Both compiler versions before this change fail `long_ir/longsub_stale.c`, in
both frame modes: `r += a1 + 1UL + 1000UL; r -= 70000UL` dropped the addition
when five longs were live across a call.

Against master, the same corpus and harness (rotation, entry threading and
this ADR together): **-7055 B of 873710** over 538 changed cells, 473 smaller and
65 larger. Ticks: 657 faster, 176 identical, 25 slower, total **-1.11 %**. The
largest slowdowns are `structbench` on the z80 family in frame-pointer mode
(+0.5 % to +0.6 %); everything else is under 0.15 %.

## Tests

`long_ir/idxlong_load.c` — a struct pointer read at long fields near and far
from the base, a field past the displacement range, and a function that
updates several fields. `long_ir/longsub_stale.c` — the lost subtract.
