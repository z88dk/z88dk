# ADR 0147 — Divide by a constant byte calls the 16-by-8 helper

Status: **Accepted**. On by default (`div-byte-const`), covered by
`test/suites/long_ir/divbyte.c`.

## Context

`x / 20u` and `x % 20u` called `l_div_u` (HL = divisor, DE = dividend). On the Z80
family that routine tests for a zero divisor and for a divisor above 255 before
it reaches the 16-by-8 loop it was always going to use for a constant byte.
`l_divu_16_16x8` is that loop's own entry: HL = dividend, E = divisor, quotient in
HL, remainder in DE.

## Decision

An unsigned 16-bit `/` or `%` by a literal 2..255 calls `l_divu_16_16x8`, which
skips both tests and the register swap. Signed divides whose operands are provably
non-negative already become unsigned and take the same path.

Not used on 8080, 8085, vm1 or gbz80, which have no such helper, nor on kc160:
its helper is the `div hl,a` instruction, whose quotient is only 8 bits, so it is
wrong for a 16-bit dividend. The first version of the test caught this.

The helper is added to `helper_preserves_index_alt`. Without that the allocator
drops IX/IY homes across the call; the first measurement of `hashbench` was 1%
slower and 33 bytes larger for exactly that reason. All three variants (fast,
small, kc160) were read and none touches IX, IY or the alternate registers. The
EXTERN lives in `lib/z80_crt0.hdr`.

## Consequences

- About 24 T per call. Only `hashbench` (800 setup calls) and `lexbench` move, by
  under 0.1%; the value is in user code that divides by 10 or 100.
- 8080 and gbz80 were considered and left. 8080's `l_div_u` already has an 8-bit
  path, so a helper would save only the dispatch and a BC save (about 8% of a call);
  gbz80 would need a new routine. Neither moves a benchmark. Reopen if a divide-by-
  constant workload on those CPUs matters.
