# ADR 0148 — Small constant long shifts inline on the 8080, in loops

Status: **Accepted**. On by default in speed mode (`long-shift-inline`), covered by
`test/suites/long_ir/longshiftc.c`.

## Context

On 8080 a constant long shift already moves whole bytes in registers; the residual
`count % 8` bits called `l_lsl_dehl` / `l_lsr_dehl`. Per bit the helper loop runs
the same 7 (left) or 13 (right) instructions that would be unrolled, plus the call,
the count tests and a loop branch: about 80 T of fixed overhead. A loop-carried
CRC or LFSR step (`x <<= 1; if (...) x ^= poly`) pays that every iteration.
8085 had its own inline form (`add hl,hl; rl de`); plain 8080 had none.

## Decision

Inline the residual through A when it is 1..3 bits (left) or 1..2 bits (right), in
speed mode, **and the shift is inside a loop** (a back edge spans its block,
`bb_in_back_edge_span`). Left: `add hl,hl; ld a,e; rla; ld e,a; ld a,d; rla;
ld d,a`. Right: `or a` then a `rra` chain through D, E, H, L.

The loop condition is the point. An unrestricted version took `md5` 34.87M to
34.11M but grew it 494 bytes (2.2%); limited to one bit it still grew 112 bytes for
1%. `md5`'s rotates are straight-line, so each site costs bytes and saves little.
That trade was rejected. Gating on loops keeps `md5` byte-identical.

## Consequences

- 8080: `crcbench` 190.3M to 133.2M (-30%), `lshiftbench` 29.9M to 21.3M (-29%).
  `md5` unchanged. z80 and 8085 are unchanged (the path is 8080-only).
- `widthbench` gained 2.7% from the unrestricted version and loses it. Its shifts
  are in small functions called from a loop, so inside the function they are
  straight-line and indistinguishable from `md5`'s. Recovering it needs call-site
  knowledge (inlining or a hint), not a rule in the shift lowering.
- The loop test is by layout order and slightly generous; an odd shape counted as a
  loop costs a few bytes, never correctness.
- Signed `>>` still calls `l_asr_dehl` for any constant count on every CPU.
