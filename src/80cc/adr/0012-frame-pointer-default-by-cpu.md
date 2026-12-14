# ADR 0012 — Default frame pointer

Status: Accepted

## Context

ADR 0011 describes the two frame modes: `-fframe-pointer` (IX is a frame pointer,
locals addressed `(ix+d)`) and `-fomit-frame-pointer` (no frame pointer, locals
addressed relative to SP). The historical default was sp (omit) on every CPU,
chosen for *correctness* (IX-clobbering library routines and the missing
per-function cost choice), not speed.

Whether fp or sp wins depends on whether the CPU has cheap stack-relative
addressing (z80/z80n/z180/eZ80 vs Rabbit/kc160), and on the function: a tiny
frame with one or two accesses pays the IX push/restore for nothing. Since
ADR 0011 the back end has a per-function sp re-render (`ir_lower_func_flip`):
a framed function is lowered against SP as well and the SP form is kept when the
IX-frame apparatus exceeds the data-access cost — always within a small
IX-access budget, and beyond it when the SP form is smaller
(`--opt-code-size`) or clearly faster by the estimate (Z80, Z80N, Z180, eZ80,
KC160, Rabbit, R800). That re-render removes the reason to default to sp
everywhere.

## Decision

Default to **`-fframe-pointer` (IX frame) on every CPU with IX/IY**. The CPU
setup in `main.c` forces `c_framepointer_is_ix = -1` on the CPUs without index
registers (8080, 8085, KR580VM1, GBZ80), so those stay sp-only.

Flags remain user-overridable on every CPU (ADR 0011):

- `-fomit-frame-pointer` selects sp-only.
- `--reserve-regs-ix` selects sp and removes IX as the spare index register;
  a later explicit `-fframe-pointer` overrides it.

The per-function sp re-render stays on, so the mode choice is made per function
rather than per CPU: functions with few frame accesses flip to sp, the rest keep
the IX frame.

## Consequences

- With the default fp, the sp re-render is what protects small/frameless
  functions (and Rabbit/kc160 functions where sp addressing is native).
- IX-clobber safety: fp keeps IX live across calls; the classic-lib
  callback-via-IX audit is recorded in `libsrc/classic/IX_SAVE_TODO.md`, and
  functions using helpers that clobber IX (`uses_acc`) stay sp. The remaining
  known clobberer is math48 (non-default library).
- Test infrastructure pins both modes explicitly: `long_ir` token rows are
  `std` = sp (`-Cc-fomit-frame-pointer`) and `_fp` = fp; the suite makefile
  exposes `SP=1` and `FP=1` hooks; bench scripts pass the frame flag for the
  sp cell. Without the explicit sp flag, sp scripts would silently become fp.

See ADR 0011 (index-register roles / reservation), ADR 0002 (register model)
and ADR 0177/0178 (DE-home work that motivated the fp default).
