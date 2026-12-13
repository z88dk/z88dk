# ADR 0053 — Narrow a constant shift to the bytes that survive

Status: **Accepted**, default on. `IR_SHRNARROW=0` reverts, byte-identical.

## Context

A width-4 constant shift computed all four bytes even when a following
`CONV_TRUNC` threw most of them away.

## Decision

Narrow the shift to the bytes the truncation keeps.

## Consequences

Corpus **−257 B over 660 cells, 18 smaller and none larger**, every CPU
improving: gbz80 −38, z80/z80n/z180 −32, kc160 −30, ez80 −29, rabbit −24/−20.
`widthbench` −6.4 % ticks z80 sp, −7.1 % fp, −11.2 % ez80 fp, −11.1 % kc160 fp.

The validation is worth recording because a shift is cheap to get subtly wrong:
`long_ir` 673/673 sp **and** fp, with **every shift count 0..31 × 8 values ×
both result widths** checked against a reference on 6 CPUs × both frame modes.
An exhaustive sweep is affordable here and a spot check is not.

## Amendment — a source already in DEHL (`shr-narrow-dehl`)

The narrowing above loaded only the surviving bytes from a spilled source. A source
already in DEHL (a multiply helper's product, say) still took the full four-byte
move: `(unsigned)(p >> 8)` was `ld l,h; ld h,e; ld e,d; ld d,0` and two more clears
for the `& 0xffff`. `shr_trunc_dehl_moves` now moves only the kept source bytes down
(`ld l,h; ld h,e`; `ex de,hl` for `>> 16`), clears a kept byte that lies past the top
of the source (`(unsigned)(p >> 24)` sets H to zero), and leaves the rest. The z80
bit-shift tail already runs over just the active bytes. The 8080 family's tail
shifts all of DEHL, so there the byte just above the kept ones is cleared too, since
it is the one that shifts down into them.

`test/suites/long_ir/shrdehl.c` checks every count 8..31 to a word and to a byte,
against a reference, on all CPUs; an earlier draft that skipped either clear failed
it at counts 24 and 17. Gains are small: `fixedbench` and `lshiftbench` each about
-0.5% ticks and 3 bytes on z80, 8080, 8085, gbz80 and vm1, nothing else moves.
