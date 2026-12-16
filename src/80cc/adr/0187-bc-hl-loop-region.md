# ADR 0187: a BC word rides HL across a counted loop

## Context

crc16 (`crc = (crc << 1) ^ 0x1021` when bit 15 is set, eight times per byte) keeps
the CRC in BC. A word in BC shifts as `sla c; rl b`: 16 T on a Z80, 8 clocks on a
Rabbit. `add hl,hl` is 11 T and 2 clocks, but HL is the staging register, so shifting
one bit at a time through it costs a `ld hl,bc` / `ld bc,hl` pair per bit.

## Decision

`hw_select` (ir_lower.c, run once per render after the E counter pick) finds a natural
loop in the shape ADR 0185's `region_loop` checks (one entry through the header, each
entry and exit an unconditional last-op `BR`) whose only word op is an in-place
`SHL_CXOR` on one BC-homed vreg, and whose other ops step and test a byte counter that
leaves HL and BC alone (an E home, an index-register half, an `(ix+d)` byte). The value
is copied BC to HL on the entry edge and back on each exit edge (when the exit reads
it); inside, `hw_shl_cxor` emits `add hl,hl` (or `srl h; rr l`), `jr nc`, and the xor
bytes through A on L and H.

Three changes make the shape reach it:
- `ir_opt_shl_cxor` accepts arms already shifted in place (`x <<= 1; x ^= K`), the form
  the in-place pass leaves on a BC word. Gate `shl-cxor-inplace`.
- The allocator lists `SHL_CXOR` with the other word producers, so the value keeps BC.
- A BC word outside a region shifts in place (`sla c; rl b; jr nc; ...`), and
  `op_de_clean` knows it leaves DE alone, so the E counter's region still forms.
  Gate `shl-cxor-bc`.

A counter that no edge out of its region reads again no longer gets a slot write at
the preheader (the `ld (ix-1),e` the lowerer emitted for a value only E ever held),
extending the existing dead-pointer-home rule (`de-ptr-lazy`) to byte homes. Gate `ehome-exit-dead`.

The home may also be a word in a slot or at the top of the stack (gbz80 has no IX, so its
CRC is spilled): the entry edge is `load_to_hl`, the exit edge `commit_hl_word`, the same
calls the single op would make, hoisted around the loop. The counter may then be a word
kept in BC but stepped through B alone (`dec b; jr nz`), since BC is free in the loop.

gbz80 had been excluded from the countdown-counter flag ("a byte slot beats BC in sp
mode"). That left its bit counter in a stack slot read through HL, which a region cannot
use, and made crc8 slower than it needs to be. The exclusion is now the gate
`gbz80-countdown` (on by default).

When the loop is just the shift, the counter's step and its test, and the word is in BC, the
counter takes B for the loop (`hw_select_cnt`, tried before the E counter pick, which then
skips it): BC is free once the word is in HL, so the entry edge is `ld hl,bc; ld b,K`, the
step is `dec b` (relaxed with the back branch to `djnz`), and the counter's own `ld K` is
dropped. The counter must be read nowhere else (a phantom zero guard excepted) and be dead
after the loop. Gate `bc-hl-djnz`; not on 808x or gbz80, which have no `djnz`.

Gate for the region: `--opt-disable=bc-hl-region`. Needs CB shifts, so not 808x.

## Consequences

z80-bench crc16 against the build before this: z80 -5.8%, z180 -10.6%, ez80 -16.0%,
kc160 -17.2%, r2ka -16.2%, r4k/r6k -15.6%, r800 -14.8%, 8080/vm1 -13.3% (the fold,
not the region), gbz80 -22.2%, code within +3/-4 bytes. gbz80 also gains crc8 -36.2%
(-15 B) and coremark -0.4% (-7 B) from the counter change. Nothing else in the 17
benchmarks moves. Of the 33 in-repo benchmarks only nine gbz80 rows change, by +1 to +13
bytes (switchbench +13, intbench +9, charbench +7) and under 0.1% in cycles.

The shape is rare. Compiling 742 sources (the benchmarks, vendor code and the test
suites) with the region on and off changes one real program (crc16) and five tests.
It is not a general optimisation; it is the 16-bit counterpart of ADR 0185.

Counter on `djnz`, z80-bench crc16 against the build without it: z80/z80n -14.8%, r800
-20.5%, r2ka -8.8%, r4k/r6k -7.7%, z180 -7.4%, ez80 -5.1%, kc160 -2.4%; 12 to 26 bytes
smaller. Nothing else in the 17 benchmarks or the 33 in-repo ones moves.

Not done: a loop with more than the one shift (the B-counter form takes only the whole loop
being shift, step and test; other loops still use an E counter), and a word that the loop
also reads for something other than a shift.

Tests: long_ir `bchlregion` (left and reflected CRCs, two loops over one value, a use
between them, an early exit that must stay out of the region, a shift with no xor;
19 variants, an asm check and a gate-off run) and `crcbits_ecnt`.
