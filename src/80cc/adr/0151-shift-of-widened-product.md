# ADR 0151 — A shift of a widened value is one shift

Status: **Accepted**. On by default (`shift-product-fold`), covered by
`test/suites/long_ir/shiftprod.c`.

## Context

Fixed-point code widens, scales and narrows: Q8.8 `qmul` is
`(unsigned)(((unsigned long)a * b) >> 8)`. When `b` is a power of two the multiply
is a left shift, so the function reads `((unsigned long)x << 6) >> 8`, then
`& 0xffff`, then the truncation to `unsigned int`. The IR carried every step at 32
bits: a looped four-register shift left (`ld b,6; add hl,hl; rl e; rl d; djnz`),
a byte-wise shift right, two clears of DE, and a truncation that used HL only. All
of it is `x >> 2` in 16 bits.

## Decision

`ir_opt_shift_product_fold`, run with the const-fold passes, to a fixpoint:

1. `SHR(SHL(zx(v), a), b)` becomes a shift of `zx(v)` by `b-a` (a left shift when
   `a > b`, a copy when equal), provided `width(v)*8 + a` fits in the wide type, so
   the left shift lost nothing.
2. `TRUNC(AND(x, m))` becomes `TRUNC(x)` when `m` keeps every bit the truncation takes.
3. `TRUNC(SHR(zx(v), k))` with `v` as wide as the result becomes `SHR(v, k)` at the
   narrow width. The low bits of a logical right shift of a zero-extension do not
   depend on the extension.

Every source must be unchanged between its single definition and the use: a
single-definition vreg set earlier in the same block, or a parameter nothing assigns.
Arithmetic shifts, flagged shifts and variable counts are left alone.

## Consequences

`unsigned f(unsigned x) { return (unsigned)((((unsigned long)x * 64) >> 8) & 0xffff); }`
is `srl h; rra; srl h; rra; ld l,a`, no loop and no call. A multiply by a non-power
of two still calls the helper; `(x*K)>>b` with `K = K' << t` could drop the
trailing zeros of `K` (`(x*192)>>8 == (x*3)>>2`), which is not done.

Not yet reached: `fixedbench`. Its `qmul` has three callers, so it is not inlined
and the constants `192` and `64` are not visible in the body; the fold needs the
constant argument spliced in first (inlining at call sites that pass constants), and
a 16x16 multiply helper call by a constant power of two is not yet turned into a shift.
