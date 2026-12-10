# ADR 0162 — Wide arithmetic is narrowed where only the low 16 bits are used

Status: **Accepted**. `trunc-push`, `mask-mul` and `demand-narrow` are on by default;
each has an `--opt-disable` switch of that name. Tests: `test/suites/long_ir/truncpush.c`,
`ptrlong.c`, `maskmul.c` and `demandnarrow.c`, each with a build that has its switch off
and an asm check that the 32x32 multiply is gone.

## Context

CoreMark on z80 spent 9,493 calls in `l_small_mul_32_16x16` (about 1,038 T a call) where sdcc
made 3,655. Nearly all the difference was 32-bit arithmetic whose result only ever reached 16 bits:

- `p[i * N + j]` with `u32` operands: a near pointer is 16 bits, so the index is truncated, but
  the 32x32 multiply ran first.
- `bit_extract(tmp, 2, 4) * bit_extract(tmp, 5, 7)`: each factor is `(x >> s) & M` with `M` at most
  0xFFFF, so the product is a 16x16 -> 32 multiply, not a 32x32 one.
- `tmp = (long)A * (long)B` where `tmp` is read only as `(tmp >> s) & M`: only the low 16 bits of
  the product are ever used.

The IR-level `narrow-mul` handles an operand that is typed 16-bit. None of these is.

## Decision

All three are AST passes in `ast_opt.c`, after strength reduction and before CSE.

1. **`trunc-push`.** Truncation to 16 bits commutes with `+ - * & | ^`, negation, complement and a
   left shift by a constant. A near-pointer index, and an explicit cast to a 16-bit integer, push
   the truncation down to the leaves of such an expression, so the whole index is computed in 16
   bits. New nodes are built; the originals are not changed, because parser-built subtrees can be
   shared. The same commit makes `ptr + long` keep its pointer type in 80cc's `widenintegers`, so a
   following `*` can dereference it.
2. **`mask-mul`.** A product of two factors, each `e & M` with `M` a literal in 0..0xFFFF, has both
   factors narrowed and cast back, which `narrow-mul` in `ir_build.c` turns into
   `l_mulu_32_16x16`. A right shift by `s` feeding a mask of `b` bits is narrowed too when
   `s + b <= 16`, because only bits `s..s+b-1` of its source are read. When the two mask widths sum
   to 16 or less the product is below 2^16 and is a 16-bit multiply, zero-extended.
3. **`demand-narrow`.** A long local whose every read is a cast to a 16-bit integer, which is what
   `mask-mul` leaves for `tmp`, has its initialiser and its statement-level assignments narrowed.
   The variable keeps its type and receives the zero-extended result; its upper half is never read.
   It declines when the variable is read at full width, has its address taken, has an assignment whose
   value is used, or the function contains inline asm.

## Results (z80, speed preset)

| change | CoreMark | other |
|---|---|---|
| `trunc-push` | 47.80M -> 41.55M cycles (-13.1%), -2.5% bytes | puff -2% |
| `mask-mul` + `demand-narrow` | 41.55M -> 36.74M (-11.6%), 14,932 -> 14,805 B | no other benchmark moves |
| 16-bit product for mask widths summing to 16 | 34.44M -> 33.47M (-2.8%), +24 B | only after ADR 0163's `mult-unsigned` |

## Tried and rejected

- **The 16-bit product through the signed `l_mult`.** The first version gained 0.7M and was backed
  out: on the Z80 `l_mult` is a signed wrapper (absolute values in, negate out) around the same
  core. After `mult-unsigned` (ADR 0163) the same change is worth 0.97M and was put back.
- **Narrowing at the IR level.** The truncating casts have gone by then; the AST still has the
  structure (`(x >> s) & M`) the width argument needs.
