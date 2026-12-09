# ADR 0166 — A jump table beats `l_case` unless the code size is asked for

Status: **Accepted**. `switch-table-speed` is on by default; `--opt-code-size` and
`--opt-disable=switch-table-speed` restore the strict size rule. Test:
`test/suites/long_ir/switchspeed.c` (asm checks: a table by default, `l_case` with the switch off and
with `--opt-code-size`).

## Context

The dense-switch jump table (`switch-table`) chose between a table, a compare
chain and a call to `l_case` by byte count alone. CoreMark's state machine has seven cases over 0, 2..7:
the table is 37 bytes, `call l_case` plus its table 36, so `l_case` won by one byte. `l_case` scans its
table at about 83 T for every entry it passes; the 4,582 dispatches cost 286 T each on average (1.31M
ticks, 4.4% of the run), against about 100 T for the indexed table whatever the case count.

## Decision

Unless `--opt-code-size` is given, and only when the cheaper alternative is the `l_case` call, `switch_table_plan`
takes the table when it is at most 8 bytes larger. A compare chain no bigger than `l_case` (a tie goes to the
chain, as `switch-chain` has it) is left alone: for a few cases the chain is as fast as the table. Slacks of 8, 16, 40 and 1000 gave identical results on all 17 benchmarks;
8 is the smallest that does the job.

## Results (z80, speed preset)

CoreMark 30.63M -> 29.70M cycles (-3.0%, +8 B), dhrystone -1.4% and 17 B smaller. The other 15
benchmarks and every `--opt-code-size` result are unchanged. The existing `switchtable` counts did not
change.

## The test harness

The first version applied the 8-byte slack against whichever alternative was cheaper, chain or `l_case`. The
three-case `switch (stage)` in `test/framework/test.c`'s `suite_run` then became a table, 13 bytes bigger, and since
every program in the benchmark matrix links the harness, 727 of 902 matrix cells grew (geomean +0.24% bytes) with no
change in cycles. Restricting the slack to the case where the alternative is `l_case` returned the harness to its
previous size: 810 cells unchanged, 44 smaller, 48 bigger.
