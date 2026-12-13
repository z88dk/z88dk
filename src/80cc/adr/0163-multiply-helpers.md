# ADR 0163 — A signed widening product and the unsigned 16-bit multiply

Status: **Accepted**. `signed-widen-mul` and `mult-unsigned` are on by default.
`l_80cc_muls_32_16x16` is a new library routine; the crt0 libraries must be rebuilt to link it
(`rm -rf libsrc/classic/z80_crt0s/obj`, then `make -C libsrc` for the `*_crt0.lib` targets, 14 s).
Tests: `test/suites/long_ir/smulwide.c` and `multu.c`, each with a switch-off build and an asm check.

## Context

1. `(long)a * (long)b` with `a` and `b` signed 16-bit went `l_long_mult` -> `l_muls_32_32x32` ->
   `l_mulu_32_32x32` -> `l_mulu_32_16x16`: three wrapper levels, two sign fix-ups, around a core
   that is the same one sdcc calls. sdcc's own `___mulsint2slong_callee` reaches the core directly
   but takes its arguments on the stack and is not in the crt0 header list.
2. Every `int * int` called `l_mult`. On the Z80 that is `l_muls_16_16x16`, which negates both
   operands, multiplies, and negates the result, although the low 16 bits of a product do not depend
   on the signs. `l_mult_u` is `l_mulu_16_16x16` and already has the 8-iteration loop when an operand
   fits a byte.

## Decision

1. **`signed-widen-mul`.** A multiply whose operands are both signed 16-bit values widened to a
   long calls `l_80cc_muls_32_16x16` (`dehl = hl * de`, signed): absolute values, `l_mulu_32_16x16`
   (so the hardware multiply where the CPU has one), negate when the signs differ. It uses the
   carry flag for the sign tests because the gbz80 has no sign flag. It is declared in
   `lib/z80_crt0.hdr` and listed in `libsrc/l/sccz80/common.lst`, as the other `l_80cc_*` helpers
   are. Not used on the 8080 family, gbz80 and R800, where `l_mulu_32_16x16` is absent or replaced.
2. **`mult-unsigned`.** Every 16-bit multiply helper call names `l_mult_u`. The IR passes that match
   `l_mult` by name (`pure_helper`, the multiply-by-one fold) accept both.

## Results (z80, speed preset)

| change | CoreMark | other |
|---|---|---|
| `signed-widen-mul` | 36.74M -> 35.36M cycles (-3.8%), 14,805 -> 14,729 B | |
| `mult-unsigned` | 35.36M -> 34.44M (-2.6%), 14,729 -> 14,708 B | stdcbench -4.2%, dhrystone -0.7%, each smaller |

The long_ir run also stopped failing the ten `l_80cc_load32`/`store32` size tests, which had been
missing from the installed libraries: rebuilding the crt0 libraries fixed those too.

## Tried and rejected

- **Calling `___mulsint2slong_callee` with stacked arguments.** It works in the compiler but the
  symbol is not in the crt0 header list, so it needs the same library change as the new helper and
  uses the stack convention; a register-convention helper named `l_80cc_*` is the usual form.
- **Weakening the multiply helper itself.** It is shared with sdcc and costs the same per call; the
  difference is how many calls are made (ADR 0162, ADR 0164).
