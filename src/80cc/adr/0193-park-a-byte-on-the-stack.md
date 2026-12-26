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
have one definition and one later read, by a byte ADD, SUB, AND, OR or XOR in the same block (see below
for others), with nothing between that uses the stack, is wide, or touches another parked value.

The function is then rendered again. The slots come back if that render asks for a parked
byte's slot, if the pushes and pops differ in number, or if the function is not smaller. Without
`--opt-code-size` they also come back if the tick estimate went up.

Same CPUs as ADR 0050.

Gate: `--opt-disable=byte-park` (byte-identical output with it off).

## Cost

One more render for a function with a candidate.

A park is cheaper than its slot, but it can make the code around it dearer. The pop takes HL, so
bytes that were read by stepping one slot address (`dec hl`) need the address formed again, and a
word at the top of the stack that was read with `pop hl; push hl` is no longer there. Judged on
size alone, localbench and bitfieldbench lost 0.3 % to 0.9 % on r800 and z180. With the tick test no
benchmark on any CPU is more than 0.1 % slower. Gate for the test: `--opt-disable=byte-park-ticks`.

## Across a call

A byte that is live across a call has no register to ride: the callee may use them all. It is
parked the same way, `push hl; call f; pop hl` for a call result (the byte is in L) and `push af`
otherwise. Its reader may also be a widening, a copy, a store, a return or a compare with a
constant.

A call between the push and the pop is allowed only when every argument it takes was pushed after
the byte. `f(a, g())` pushes `a` before the call to `g`, and a byte parked in between would end up
among the arguments of `f`. A call that does not return, or returns twice, is not allowed.
`setjmp` is recognised by its name, because nothing sets `CallInfo.returns_twice`: the second
return would pop a cell that other calls have used since.

With an IX frame a byte is pushed with AF and read back through A only. The caller of a byte ALU
op may hold a value in HL there, which the sp-mode slot read would have used for the address.

When one byte of several does not work out, that byte gets its slot back and the others stay.

Gates: `--opt-disable=byte-park-call`, `--opt-disable=byte-park-fp`.

## Not covered

A byte read more than once, and two parked bytes read by the same op (`a = f(); b = g(); a ^ b`):
the pops would have to be ordered.
