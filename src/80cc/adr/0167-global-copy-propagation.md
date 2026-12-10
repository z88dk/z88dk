# ADR 0167 — A copy of an unwritten parameter is propagated across blocks

Status: **Accepted**. `copy-prop-global` is on by default; `--opt-disable=copy-prop-global` restores the
per-block rule. Test: `test/suites/long_ir/copyprop_global.c` (behaviour on six CPUs and with the pass off, plus an
asm check that the frame slot is gone).

## Context

`ir_opt_copy_prop` forwards an identity copy `vd <- vs` only inside one basic block. Dhrystone's `Func_1`
(`Ch_1_Loc = Ch_1_Par_Val; Ch_2_Loc = Ch_1_Loc;`, read in two blocks) kept the copy for every read outside the
first block, so the byte took a frame slot: a store, a reload and the address arithmetic for each. The pattern,
`local = parameter` read in more than one block, is common C.

## Decision

`ir_opt_copy_prop_global` propagates `vd <- vs` to every read when both are trivially stable: `vd` has no other
def, and `vs` is never written anywhere in the function (an unmodified parameter), so it holds the same value
wherever `vd` is read, loops included. A source that is itself a propagated copy resolves through the chain.
The scope matches the local pass (byte copies and pointer copies, never an address-taken, volatile or
in-place-parameter destination); call arguments and `IR_POSTSTEP` are left alone for the same reasons. DCE removes
the copy once nothing reads it. It runs straight after the local pass.

Not done: a source defined once in the entry block. That would also be sound, but it lengthens a live range that
was a register candidate, and no benchmark asked for it.

## Results (z80, speed preset)

Dhrystone 13,834,216 -> 13,630,216 cycles (-1.5%), 17 bytes smaller; `Func_1` keeps its byte in A with no frame.
It is smaller on every z80 preset (size 14,281,220 -> 14,077,220, -1.4%; minsize -1.4%), and no other z80-bench program
changes. Across the 7,270-file regression corpus 28 compiles change, 13 smaller and 1 larger in each of sp and fp mode
(-0.7% instructions over those); on the simcity ZX build and the z88dk examples it changes nothing, so the gain is
real but narrow. It is kept because it is 70 lines, never needs a size trade, and removes a frame slot outright.
The other 86 z80-bench programs are byte-identical, CoreMark included.

## What must not change

A parameter written after the copy, one whose address is taken, a copy redefined in a loop, and a pointer parameter
that is stepped through all keep their copy; `copyprop_global.c` covers each.
