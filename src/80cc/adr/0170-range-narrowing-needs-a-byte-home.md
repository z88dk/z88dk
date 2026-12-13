# ADR 0170 — Narrowing a constant-stepped int to a byte does not pay without a byte home

Status: **Rejected** (tried, measured, removed). No option remains.

## Context

`narrow-iv` narrows the counter of a canonical counted loop to a byte. Dhrystone's `Func_2` has `Int_Loc = 2;
while (Int_Loc <= 2) if (..) Int_Loc += 1;` and later `Int_Loc = 7; ... += 7`: an `int` that takes only the values 2,
3, 7 and 14, but not as a loop counter, so `narrow-iv` skips it. sdcc keeps it in `C` and the char in `B`.

## What was tried

A value-range pass over the CFG for words whose every def is `= K` or a constant self-step. Intervals are joined at
merges, widened to infinity after a few rounds and narrowed at each compare against a constant; a variable whose
interval stays inside [0,127] became a byte and its signed compares became unsigned. It worked: `Int_Loc` became a
byte and the compare became `cp 3`.

## Why it was removed

It did not pay. A byte vreg with no free byte register lives in a frame slot, and in `Func_2` there is none: BC holds
the string pointer, and the index-register halves are not used in frame-pointer mode. The 16-bit value had IY.
Across the z80-bench programs (speed preset): Dhrystone -0.13% cycles with 6 more bytes, `puff` +0.07% and 88 bytes
bigger, `stdcbench` +0.13%, `zx0` -1.4% (where a byte register was free), and nearly every program 1 to 2 bytes
bigger, because the test harness's own `stage` variable was narrowed too. The size preset was no better.

sdcc gets there by a different route. Its register allocator scores whole-function assignments against per-instruction
costs, so it gives up keeping the two pointers in registers (it reloads them from the stack through IY) to keep the
counter and the char in `C` and `B`. 80cc's allocator picks one class at a time by benefit: the pointer wins BC as a
dereference base, and the counter is left with IY.

## Decision

Do not narrow on range alone. The pass is worth revisiting together with an allocation that can weigh a pointer in BC
against two small values in B and C, or that can put a narrowed vreg back to 16 bits when no byte register is free
(`ir_alloc` already does the second for counters flagged `IR_VREG_CD_COUNTER`).

## Addendum: how often it applies, and what hand-narrowing gives

A counting pass (not kept) listed word ints that constants alone prove small: every def is a constant in [0,127] or a
small self-step, and every compare is against a constant. It ran over simcity's ZX build, the z88dk examples and the
z80-bench programs, deduplicated by function:

| code | files compiled | files with a candidate | pure (only compared, stepped or assigned) | with wide uses |
|---|---|---|---|---|
| simcity (ZX, fp) | 17 | 0 | 0 | 0 |
| z88dk examples | 76 | 26 | 10 | 69 |
| z80-bench programs | 25 | 2 | 0 | 3 |

Hand-written Z80 code already uses `u8`, so simcity has nothing to narrow. Of the 10 pure ints, 7 are flags only ever
assigned 0, 1 or 2, and 3 are counters with a `!= K` or `== K` guard, which `narrow-iv` does not accept (it takes
`<`, `<=`, and `> >= !=` against 0 or 1). The wide-use candidates, an index or an argument as well, are the ones that
lost above.

Narrowing by hand in the source gave, for z80 `+zx -O2`: `othello.c` `s_move` with `ok` and `side` as `unsigned char`
-48 bytes of 31,220 in sp mode and -32 in fp mode (about 0.1%); `dstar.c` `SetupLevel` with its `!= 36` counter as
`unsigned char` +12 and +8 bytes. Dhrystone's `Func_2` `Int_Loc` as `unsigned char`: 13,630,216 -> 13,572,216 cycles
(-0.43%), one byte smaller. Object-file bytes are a rough proxy and these are hand-picked functions.

A flag-int narrowing is sound without any range analysis and would save the word compare of a slot value, but at about
0.1% of a file and in 7 functions of 76 files it does not repay a pass. Do not reopen this without a different kind of
evidence: a program where such ints are common and the cycles are measured.
