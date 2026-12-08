# ADR 0159 — Re-arbitration margin 8% -> 0

Status: **Accepted**. `rearb-margin` is on by default; `--opt-disable=rearb-margin`
restores the 8% margin. Test: `test/suites/long_ir/rearbmargin.c` (asm check on z80,
plus a build with the switch off).

## Context

m4josephus was 2-3% slower than master on z80, z80n, fp and kc160. A per-commit
bisect put the regression at `12f3dd61a4` (two-argument `__z88dk_fastcall(1)`);
the function involved is `josephus_no_mod`.

`de-rearb` renders a function twice, with the allocator's DE choice (`t1`) and
with the vetoed alternative (`t2`), and takes the vetoed render when the static
tick estimate says it is much faster (`t2*100 <= t1*92`). For `josephus_no_mod`
the estimate is `t1=114668`, `t2=111587`: the vetoed render is 2.7% faster, below
the margin, so it was refused. Taking it (survivor in IY, `add iy,de`, instead of
a stack slot read and written every trip) runs 4.5% faster: 6,827,271 -> 6,517,957
ticks on z80, and 1.7% below master's 6,631,278.

## Decision

Take the vetoed render when its estimate is no slower (`t2 <= t1`). The mirror
check (`rearb-ticks-guard`, refuse a taken render that is more than 1% slower) is
unchanged. The estimate had the right sign and under-predicted the gain; the 8%
margin was the only thing in the way.

## Results

41 benchmarks x 14 configurations (574 cells), against the compiler without the
change: no failure, nothing slower in ticks.

- m4josephus: z80, z80n, r800 -4.5%; fp -4.1%; ez80 -3.0%.
- localbench: ez80 -1.0%; r2ka, r4k, r6k, kc160 -0.2% to -0.3%.
- intbench 8085 -0.8%. m4memory: size only (-1 to -2 bytes on 8080, 8085, z180).
- Bytes: flat; the worst cell is +2 bytes (m4josephus z80, z80n).

Margins 92 and 96 changed no cell.

## Not fixed

- m4josephus on kc160 is unchanged by this and is still slower than master.
- sieve (+0.5% on z80, z80n) is a different cause and was not looked at here.

## Tried and not kept

**`rt-nest`**: a trip-count model for the estimate (64 for an unknown loop, 16 for
one nested in another), fitted to ticks hotspot counts. It changed no cell of the
first 123 measured (z80, 8080, r2ka at margins 92, 96 and 100), so it was not
committed. Calibration found unknown loops about 4x too high at the median and
nested ones up to 84x; if the estimate is wrong enough to matter somewhere, that
is the place to start.
