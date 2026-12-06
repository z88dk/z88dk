# ADR 0152 — A widening multiply by a constant is shifts

Status: **Accepted**. On by default (`mul-const-shift`, `inline-const-mul`), covered
by `test/suites/long_ir/mulwide.c`. Builds on ADR 0151.

## Context

`fixedbench`'s Q8.8 `qmul(a, b)` is `(unsigned)(((unsigned long)a * b) >> 8)`. Two of its
three call sites pass a constant (`qmul(192, x)`, `qmul(64, y)`), but `qmul` has three
callers and a 32-bit multiply, so it was over the automatic inlining cost and stayed a
call. Inside it the multiply is `l_mulu_32_16x16`, about 1,000 T on the software
helper, which is 73% of the benchmark. Even a literal `x * 192` reached the helper:
only a power of two became a shift, at build time, from the AST.

## Decision

1. **`inline-const-mul`.** A multi-call static function that is too big for the
   automatic limit is kept for inlining when its cost is at most
   `INLINE_CONSTMUL_MAX_COST` (24) and a parameter it never assigns is handed to
   `l_mulu_32_16x16` (`ir_param_mul_mask`). A call is inlined only if it passes a
   literal at one of those parameters. Other calls stay calls. The shape is the one
   ADR 0149 uses for global addresses.
2. **`mul-const-shift`** (`ir_opt_mulu32_const`). An `l_mulu_32_16x16` call with a
   constant argument becomes `zx(other) << k` for a power of two. On the plain z80
   only, and not under `-Os`, a factor `2^p+1` (3, 5, 9, 17) times a power of two
   becomes `z + (z << p)` then a shift, 70 T against 1,000. CPUs with a hardware
   multiply (z80n, z180, ez80, r800, kc160, the Rabbits) keep the power-of-two
   shift only: their helper is already cheap.
3. **ADR 0151's fold looks further.** `(z << a) >> b` no longer needs `z` to be a
   zero-extension: any value with a known upper bound on its bits (`sp_bits`: a
   zero-extension, `<<`, `+`, `&`, a copy, a constant) will do, provided `bits + a`
   fits. So `(x*192) >> 8` is `(x*3) >> 2`. The fold also looks through the copies
   inlining leaves between the operations.

## Consequences

`fixedbench` z80: 31.31M → 14.81M ticks (-52.7%), 3,911 → 3,926 bytes. Only
`fixedbench` changes across the benchmark suites. The 8080 is unchanged: it has no
`l_mulu_32_16x16` (the widening multiply is `l_long_mult_u` on 32-bit operands), so
none of this applies there yet. The remaining multiply in `fixedbench` is `fxdot`'s
general `sig[i] * coef[i]`.

A constant that is not a power of two times `2^p+1` (7, 15, 100, 257) still calls
the helper. `2^p-1` would need a subtract and a bound on its bits.
