# ADR 0191: the end-pointer loop test is a pick

## Context

IVSR's LFTR replaces `i < N` with `p < p_end`. With `p_end` in a register the test is about
25 T. In a frame slot it is about 59 T, and counting a byte down there is cheaper. LFTR runs
before register allocation, so it cannot know which it will be.

## Decision

When LFTR fired in a function, `ir_lower_func` lowers a second clone with it vetoed and keeps
that one if its tick estimate is lower. Where it gives up IY, it must be at least 3 % lower
(ADR 0189: a near tie says nothing). interpbench's `vm_run` estimated 62,872 against 62,910,
lost IY and ran 2.3 % slower. A 3 % margin on every pick was tried: it lost more than it saved. Without LFTR, `countdown`
gets the loop where the index is otherwise unused.

The estimate weights a loop by the trip count on the block at its head. `countdown` leaves
the loop laid out from its body, so it now copies the header's trip count there.

Gate: `--opt-disable=lftr-pick`.

## Cost

A function with such a loop is lowered twice.
