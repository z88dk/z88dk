# ADR 0150 — A loop counter in an index half

Status: **Accepted**. On by default (`cd-counter-idxhalf`, `idxhalf-step`), covered
by `test/suites/long_ir/idxcount.c`.

## Context

`lshiftbench`'s bit-serial CRC (`for (i = 0; i < 8; i++) { x <<= 1; if (...) x ^= K; }`
on an `unsigned long`) ran its counter in a stack slot:
`ld hl,4; add hl,sp; dec (hl); jr nz`, 44 T, about 65,000 times. The 32-bit shift,
xor and bit test each claim BC, DE and HL in the allocator's clobber model, so no
byte register can hold the counter across the body. The index halves (IXL, IXH,
IYL, IYH) are the one place left, and the index-half pass already exists. It did not
take this counter for two reasons.

1. The counter is a reversed-loop counter, kept a word so it can bid for BC
   (`IR_VREG_CD_COUNTER`). It is narrowed to a byte only at the very end of
   `ir_alloc`, after the index-half pass has looked and found a word.
2. The pass takes single-definition bytes only, for dominance. A counter has two
   definitions: its initial value and its step.

## Decision

1. A counter that did not win a register is narrowed to a byte **before**
   `assign_idxhalf_homes`, not after (`cd-counter-idxhalf`).
2. The pass also takes a two-definition byte of exactly one shape: one
   `LD_IMM` in the **entry block** and one `INC`/`DEC` of itself
   (`idxhalf_counter_shape`). The entry block dominates every use, so the half is
   valid wherever it is read, which is what the single-definition rule was for.
3. A byte in an index half that steps onto itself emits `dec iyl` or `inc iyl`
   directly and records Z, so the loop branch needs no test
   (`idxhalf-step`). Before, the step went through A: `ld a,iyl; dec a; ld iyl,a`.

The result is `dec iyl; jr nz,loop`: 20 T, 4 bytes, against 44 T.

## Consequences

- z80: `lshiftbench` 17.79M to 16.21M (-8.9%), 4,679 to 4,673 bytes. `m4memory`
  moves by 0.03%. No other benchmark changes on z80.
- sp mode only, and only where index halves exist (z80, z80n, ez80, r800). z180
  cannot use them, and in frame mode the slot is already `(ix+d)`.
- A counter initialised outside the entry block is not taken, which excludes a
  loop nested after other code. Widening that needs dominators in the allocator.
- `lshiftbench` is still 1.6x off sdcc on z80. What remains is that the loop-carried
  long lives on the stack and is popped and pushed every iteration; a DEHL home
  across a back edge is the next step and is not done.
