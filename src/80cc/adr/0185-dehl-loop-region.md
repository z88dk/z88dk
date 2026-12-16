# ADR 0185: a long held in DE:HL across a counted loop

## Context

A bit-serial CRC over a 32-bit value (`x <<= 1; if (x & K) x ^= P;`, eight
iterations per byte) kept the long in its frame slot. DEHL is a per-operation
staging area, so every operation popped the value, worked on it and pushed it back:
about 145 T per bit against about 85 T with the value in registers. `lshiftbench`,
and z80-bench `crc32`, have this shape (REGALLOC_GAPS_PLAN item 2).

## Decision

`dh_select` (ir_lower.c, run once per render after the DE word-home pick settles)
chooses a natural loop and a width-4 spilled vreg to keep in DE:HL for the whole
loop. The value is loaded from its slot on the one edge into the loop, stored back on
each edge out of it (only if the exit still reads it), and the slot is stale in
between.

A loop qualifies when
- it has one entry, through the header, and each entry edge is an unconditional
  last-op `BR`; every exit edge is an unconditional last-op `BR`;
- every op in it is one of: `SHL` or logical `SHR` by 1..4 on the home (or into a temp whose only
  reader is the next in-place bit-op on the home), `AND`/`OR`/`XOR` by an immediate
  in place, a single-byte `AND` mask whose only reader is the branch after it,
  `INC`/`DEC` of a byte counter, branches within the loop, `NOP`/`BR`;
- the counter is an index-register half or an `(ix+d)` frame byte, so stepping and
  testing it leaves HL, DE and BC alone, or (below) a counter kept in B for the loop;
- no other vreg in the loop is assigned HL, DE or BC;
- no DE word home or E counter home exists in the function (DE is the long's).

Inside the loop the ops are emitted by `dh_shl` / `dh_bitop` (ir_lower_ops.inc.c):
`add hl,hl; rl e; rl d`, byte-wise `ld a,r; xor n; ld r,a`, and `bit n,r` / `and n`
straight into the branch. After each, the register beliefs are dropped.

## Consequences

- `lshiftbench` -23.5% ticks on fp/sp/z180/ez80; z80-bench `crc32` -28.8% and 4 bytes
  smaller on z80. No other benchmark in the corpus changes (asm A/B over 52 sources
  on fp, sp, 8080, gbz80, z180, ez80).
- Added after the first version: a counter that would be read through HL (a gbz80 or sp
  slot, the 8085's K-flag word counter) lives in B for the loop instead. BC is free once the
  long is in DE:HL, so entry loads `ld b,K` after the value, the step is `dec b` and the
  test `jp nz`; the counter must be set by one `ld K`, read nowhere else, dead after the
  loop, and nothing held in BC may be live through it (gate `dehl-cnt-b`). The 8085 word
  counter starts at N-1 and ends on -1, so B starts at N.
- The region now runs on the 808x too (gate `dehl-region-808x`): a left shift is
  `add hl,hl` then `rl de` on the 8085 (RDEL), or the through-A chain on 8080 and vm1; right
  shifts and `bit n,r` need the CB group and are not admitted there. `cx_shift1` uses
  `rl de` on the 8085 for the shift-xor fold's long shift as well (gate `rdel-shift`).
  lshiftbench: gbz80 -41.8%, 8085 -47.3%, 8080/vm1 -39.1%; z80-bench crc32 on top of the
  first version: 8085 -46.1%, 8080/vm1 -32.8%, gbz80 -36.1%, and -16% to -27% on the CPUs
  that already took it (the B counter beats `dec (ix+d); jp nz`).
- Gate: `--opt-disable=dehl-region`. Test: long_ir `dehlloop` (13 variants, an
  asm check and a gate-off run); its call-in-body, mid-loop-exit and two-longs shapes
  must NOT take the region and still compute the right value.
- Reflected CRCs (`x >> 1`, bit-0 test) are covered by the logical `SHR` form.
- Not done: a value used by a call or other op in the loop, a loop with a
  conditional exit, a counter in a slot reached through HL, and the entry/exit
  overhead of the surrounding function.
