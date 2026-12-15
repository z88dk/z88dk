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
  testing it leaves HL, DE and BC alone;
- no other vreg in the loop is assigned HL, DE or BC;
- no DE word home or E counter home exists in the function (DE is the long's).

Inside the loop the ops are emitted by `dh_shl` / `dh_bitop` (ir_lower_ops.inc.c):
`add hl,hl; rl e; rl d`, byte-wise `ld a,r; xor n; ld r,a`, and `bit n,r` / `and n`
straight into the branch. After each, the register beliefs are dropped.

## Consequences

- `lshiftbench` -23.5% ticks on fp/sp/z180/ez80; z80-bench `crc32` -28.8% and 4 bytes
  smaller on z80. No other benchmark in the corpus changes (asm A/B over 52 sources
  on fp, sp, 8080, gbz80, z180, ez80).
- gbz80/sm83 and 8080/8085/vm1 do not take it: no `(ix+d)` counter on gbz80, and no
  `rl e` on the 808x. The loop stays correct there; it just keeps its slot.
- Gate: `--opt-disable=dehl-region`. Test: long_ir `dehlloop` (13 variants, an
  asm check and a gate-off run); its call-in-body, mid-loop-exit and two-longs shapes
  must NOT take the region and still compute the right value.
- Reflected CRCs (`x >> 1`, bit-0 test) are covered by the logical `SHR` form.
- Not done: a value used by a call or other op in the loop, a loop with a
  conditional exit, a counter in a slot reached through HL, and the entry/exit
  overhead of the surrounding function.
