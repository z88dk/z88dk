# ADR 0193: park a short-lived byte on the stack

## Context

In sp mode a byte that has no register goes to a frame slot: `ld hl,N; add hl,sp; ld (hl),a`
and the same again to read it, about 10 bytes and 56 T on the z80. ADR 0050 parks words with
push and pop instead. Bytes were left out.

A free register is often not available. In z80-bench's `test_flag`, DE is rebuilt as an
index and B is half of a live pair for the whole life of the byte.

## Decision

`push af` where the byte is made, `pop hl; and h` (or `pop af`) where it is read.

The choice is made from a finished render, not from the IR. The lazy-spill pass already
drops many byte stores because A still holds the value, and parking one of those would add
code. So a byte is a candidate only when the render stored it and read it back. It must also
have one definition and one later read, by a byte ADD, SUB, AND, OR or XOR in the same block,
with nothing between that uses the stack, is wide, or touches another parked value.

The function is then rendered again. The slots come back if that render asks for a parked
byte's slot, if the pushes and pops differ in number, or if the function is not smaller.

Same CPUs as ADR 0050. Not where IX addresses the frame.

Gate: `--opt-disable=byte-park` (byte-identical output with it off).

## Cost

One more render for a function with a candidate. The worst tick changes in the repository
benchmarks were on r800: bitfieldbench +0.9 % (-5 bytes) and localbench +0.7 % (fp -21 bytes);
z180 loses 0.3 % on the same two.

## Not covered

A byte that lives across a call, one read more than once, and one read by a store or a compare.
