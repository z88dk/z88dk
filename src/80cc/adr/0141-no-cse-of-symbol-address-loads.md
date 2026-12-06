# ADR 0141 — No CSE of `IR_LD_SYM`

Status: **Rejected**. 12 August 2026. Reverted. The pass option was
`IR_CSESYM`.

## Context

`ir_opt_cse` did not merge symbol-address loads. The attempt made `IR_LD_SYM`
eligible, added `sym` and `off` to `CSEntry` and its key, added a
function-wide use rewrite (`ir_opt_copy_prop` is per block, and symbols get
hoisted into a loop pre-header while their users sit in the body), and raised
`MAX_CSE` from 32 to 256.

## What was measured

Corpus scan, 391 cells, on against off: **+150 bytes** in total. `sieve` z80 fp
ticks **4 508 324 to 5 244 719 (+16 %)**; `matrixbench` z80 fp **+134 k ticks**.
Only `ptrbench` and `vecbench` improved, by 2 to 6 bytes.

## Why

The merge works (fannkuch `LD_SYM` ops 14 to 4) and buys nothing. Symbol
addresses are already `NO_SLOT` and rematerialised, so a duplicate `LD_SYM`
costs nothing: it is re-emitted at each read anyway. What CSE does is create one
long-lived vreg where there were several short ones, and that competes for a
home and spills.

Secondary finding: even the arithmetic CSE that should fire on fannkuch's four
identical swap ADDs does not, because `ir_opt_cse` sees the pre-merge base vreg.
The use rewrite lands in the same iteration and the pass is not re-entered.
Fixing that ordering would only widen the loss above.

## To reopen

The merge would have to stop creating a long-lived vreg that competes for a
home, which is what rematerialisation already avoids. It is the same family of
refuted residency levers as ADR 0142.
