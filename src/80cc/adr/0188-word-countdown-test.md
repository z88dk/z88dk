# ADR 0188: `while (n--)` on a word in its frame slot

## Context

A word counter that lives in a stack slot or an `(ix+d)` slot, stepped and tested by
`while (n--)`, lowered as load, `dec hl`, store, `inc hl`, `ld a,h; or l`: four slot
accesses and 95 to 106 T a pass on a Z80 (md5's byte loop, the outer loop of crc16 and crc32,
puff). The frame access is 19 T a byte through `(ix+d)`.

## Decision

`gen_poststep` takes a `POSTSTEP -1` whose result feeds only the next op, a `BR_ZERO`, and whose
stepped word is a plain slot (not volatile, address-taken or in a register), and emits both:

    ld a,(n) ; dec (n) ; or a ; jr nz,L     low byte was not zero: done
    or (n+1) ; jp z,exit                    both were zero: leave
    dec (n+1)                               borrow
    L:

about 55 T a pass. In sp mode the address is formed once in HL and `(n+1)` is `inc hl`; the 8085
forms it with `ld de,sp+N; ex de,hl`, so it is not used while DE holds a value. The word must
not be read at the exit target (its live-in set): on the exit edge only the low byte has stepped,
where C leaves n at 0xFFFF. A loop that reads n afterwards keeps the old sequence. The consumed branch is skipped.

The lines on the borrow path are tagged `;cold`, and `render_ticks` leaves them out of the
estimate. Without that the frame-mode estimator priced the rare path as if it ran every pass,
moved z180 zx0 from the IX frame to sp mode on a 1.5% margin, and lost 2.5%.

Where the word is at the top of the stack, on the CPUs that use pop and push for that slot:

    pop hl ; ld a,h ; or l ; dec hl ; push hl ; jp z,exit

7 bytes against 14 to 17, and faster on every pass.

Gate: `--opt-disable=poststep-test`.
The stack-top form alone: `--opt-disable=poststep-test-tos`.

## Consequences

Against the build before it, z80-bench crc16 -3% to -7% (gbz80 -14.5%), crc8 -4% to -8% (gbz80
-18.6%), crc32 -2% to -4% (gbz80 -8.6%), puff -2% to -7%, zx0 up to -13% on gbz80; in-repo md5
-1.6% to -6.2%, strbench -0.3% to -1.1%. aes256 and every other benchmark are unchanged in
cycles. One row is worse: r6k strbench +0.9% (+5 B), where the frame-mode estimate is within 0.2%
and picks the slower mode.

Not done: the increment form (`n++` with a zero test), a counter in a register pair that
already has a one-instruction step, and a stepped word that is live at the exit.

Tests: long_ir `poststepfuse` (borrow across 256 and 257, a zero start, n read in the body, n live
after the loop, two loops; sp and IX-frame forms, asm checks that the fused sequence is and is not
used, and a gate-off run).
