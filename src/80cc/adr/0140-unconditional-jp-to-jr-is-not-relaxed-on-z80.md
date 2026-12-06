# ADR 0140 — Unconditional `jp` is not relaxed to `jr` on z80; it is on Rabbit

Status: **Rejected** for z80; **Accepted** for Rabbit. 2 September 2026. The
gate is `IR_JR_UNCOND=1`.

## Context

Relaxing an unconditional `jp` to `jr` saves a byte each. A handover called it
"the cheapest byte on the table", from a predbench-only +0.028 % tick cost.

## z80: refused

`IR_JR_UNCOND=1` is **−211 B** on z80 and −169 B on `emu.c` fp, and costs
**+0.15 % sp and +0.17 % fp ticks, with 58 of 58 corpus cells slower and none
faster**. A single bench is not a corpus: the aggregate was five times the
predbench figure. Two refinements that only relax across a loop boundary were
refuted as well: 51 % of the bytes for +0.031 % ticks, and 19 % for +0.011 %,
still with zero faster cells. This repository rejects byte-for-tick trades, so
it is not built. If it were revisited it is a maintainer's trade, not a free win.

The loop-depth qualifier on the exclusion was dropped: it bought 3 bytes
corpus-wide and cost 25 622 ticks on predbench, because `sat()` is a loop-free
leaf called from a hot loop. Loop depth is per function and call frequency is
not.

## Rabbit: accepted

Two branch-timing faults in `src/ticks/ticks.c` had pulled opposite ways:

- no `JR` form had an `israbbit()` arm (it charged the z80's 12/7), and `DJNZ`
  had only the 2000/3000 number. Rabbit relative branches are flat: **5 on 2000
  and 3000, 6 on 4000 and 6000**;
- `JP nn` read 3 because commit `5fa1a542a1` inserted `israbbit() ? 3` in front
  of the original `israbbit() ? 7` during an ez80 edit. `JP` is **7 on every
  Rabbit**.

Fixing them changed `lexbench` r2ka by −4.58 %, r4k by −2.32 %, r6k by −2.36 %,
with every non-Rabbit CPU bit-identical. On a Rabbit `jr` (5 to 6) is cheaper
than `jp` (7) in clocks and bytes, so Rabbit was remeasured and added to
`relax_uncond_ok`: **−121 / −124 B per variant per mode, 29 of 29 benches
smaller, 174 of 174 cells faster, none slower**. r4k and r6k gain half of
r2ka's ticks, matching the 1-versus-2-clock saving per jump. The rule is a pure
win on both axes for Rabbit and the opposite verdict for z80.

## Also found

`relax_bb_depth`, and the natural-loop code in `ir_alloc.c`, call any edge to a
lower-numbered block a back edge. 80cc numbers blocks in source order, not
reverse post-order, so a diamond join counts as a loop. Real loops need
dominators.

## To reopen (z80)

Only as an explicit size-for-speed decision by the maintainer, with the
corpus tick figure, not a single bench.
