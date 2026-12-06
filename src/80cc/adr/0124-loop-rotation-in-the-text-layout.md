# ADR 0124 — Loop rotation in the text layout

Status: **Accepted**. Gated: `--opt-disable=loop-rotate`.

## Context

A top-tested loop runs two jumps per trip: the exit test at the head and the
unconditional back jump. Rotating it, test at the bottom, runs one.

An AST rotation was tried first and gave -37 B over the CP/M library sample,
because it only fired when the first test was provably true. A rotation inside
the IR has to renumber blocks and perturbs every loop pass.

## Decision

`filter_loop_rotate` in `ir_lower.c` rewrites, in the final text,

    H: test; jp cc,X; body; jp H; X:

as

    jp H; B: body; H: test; jp !cc,B; X:

Nothing is copied, so the size does not change. The entry `jp` replaces the
back `jp`, and it is dropped when nothing falls into `H`. It runs before block
layout (ADR 0025) and before branch relaxation.

It fires only when
- the test is straight-line code ending in one `jp cc` (z, c, m, pe and their
  inverses, so the inversion is exact);
- the body ends in `jp H` with the exit label directly behind it;
- **no other conditional branch in the body targets `H`.** A conditional branch
  back to the head is already a bottom test and is often a short `jr`. Moving
  `H` to the far end of the body stretches it into a `jp`. Without this rule
  md5 on z180 got slower and larger.

## Consequences

Size, 858 cells: -320 B, 168 cells changed, the largest growth +10 B (md5 z180
fp) and most +1. Ticks, 858 cells: 650 faster, none slower, no failure; 2 % to
6 % on `ptrbench`, `rle`, `charbench`, `strbench`.

Rotation is a text pass because the IR loop passes (iv narrowing, LFTR, the
byte homes) all key on the header test and would lose their shape.

## Tests

`long_ir/looprot.c` — zero, one and many trips, `continue`, `break`, nested
loops, `&&` tests, a long counter, a pointer compare, a call in the test.
