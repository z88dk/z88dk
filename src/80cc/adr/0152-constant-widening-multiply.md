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
   `l_mulu_32_16x16`, or zero-extended to `l_long_mult(_u)` (`ir_param_mul_mask`). A call is inlined only if it passes a
   literal at one of those parameters. Other calls stay calls. The shape is the one
   ADR 0149 uses for global addresses.
2. **`mul-const-shift`** (`ir_opt_mulu32_const`). An `l_mulu_32_16x16` call with a
   constant argument becomes `zx(other) << k` for a power of two. The 8080 family
   and the gbz80 have no `l_mulu_32_16x16`; they widen both operands and call
   `l_long_mult_u`, so that call (and signed `l_long_mult`: the low 32 bits of a
   product do not depend on the sign) is treated the same way on 32-bit operands.
   Where the helper is software (z80, 8080, 8085, vm1, gbz80) and not under `-Os`,
   a factor `2^p+1` (3, 5, 9, 17) is `z + (z << p)`, about 70 T against 1,000 on the
   z80. Times a further power of two (`192 = 3 << 6`) it is expanded only when the
   product's one use is a right shift by at least that power, so the two shifts
   cancel; otherwise the extra 32-bit shifts cost more bytes than they save, which
   is what the build-time `long-mult-sr` measurement found. CPUs with a hardware
   multiply (z80n, z180, ez80, r800, kc160, the Rabbits) keep the power-of-two
   shift only: their helper is already cheap.
3. **ADR 0151's fold looks further.** `(z << a) >> b` no longer needs `z` to be a
   zero-extension: any value with a known upper bound on its bits (`sp_bits`: a
   zero-extension, `<<`, `+`, `&`, a copy, a constant) will do, provided `bits + a`
   fits. So `(x*192) >> 8` is `(x*3) >> 2`. The fold also looks through the copies
   inlining leaves between the operations.

## Consequences

`fixedbench`, both options off → on:

| CPU   | ticks              | bytes         |
|-------|--------------------|---------------|
| z80   | 31.31M → 14.81M (-52.7%) | 3,911 → 3,926 |
| 8080  | 52.22M → 25.34M (-51.5%) | 4,682 → 4,773 |
| 8085  | 30.52M → 18.67M (-38.8%) | 4,310 → 4,395 |
| gbz80 | 40.23M → 20.84M (-48.2%) | 4,502 → 4,547 |
| vm1   | 51.90M → 25.14M (-51.6%) | 4,653 → 4,749 |

Only `fixedbench` changes across the benchmark suites on any of these CPUs. The
8080-family growth (85-96 bytes) is the 32-bit shift-and-add through `l_lsl_dehl` /
`l_lsr_dehl` and the add in registers, inlined at two sites. The remaining multiply
in `fixedbench` is `fxdot`'s general `sig[i] * coef[i]`.

A constant that is not a power of two times `2^p+1` (7, 15, 100, 257) still calls
the helper. `2^p-1` would need a subtract and a bound on its bits.
