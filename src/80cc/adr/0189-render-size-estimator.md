# ADR 0189: the render size estimate, and comparing renders by their real sizes

## Status

**Parked. Not merged.** The code is commit `a33b321d74` on the local branch
`80cc-frame-access` (2026-12-23). `master` still has the old estimator and the add-back. The
branch passed long_ir; the decision not to take it was about value, not correctness.

## Context

`lower_pipeline` renders a function several ways and keeps one, by size (`render_size`, which
sums `rearb_line_bytes`) or by estimated T-states. Three things were wrong with the size.

**1. The estimator missized many instructions.** It compared the whole operand string with
`"(hl)"`, so `ld (hl),e` scored 3 (real 1) and `ld (hl),N` 3 (real 2). It took `sub ixl` for a
16-bit add (6, real 2), knew little of the Rabbit, gbz80, 8085, VM1 and KC160 encodings, and
charged `ld hl,N; add hl,sp` 1 byte on four CPU families (only gbz80's copt shortens it, to 2).
Share of emitted instructions missized: r4k 28.4%, r2ka 13.0%, gbz80 7.6%, 8085 6.6%, vm1 4.9%,
8080 3.9%, z80 sp 3.6%, kc160 3.0%, z80n 2.1%, ez80 1.9%, z80 fp 1.8%, z180 1.6%.

**2. `rearb_bias` added back what `dead-slot-drop` saved** in each render before comparing, on
the grounds that the drop applies whichever render wins. It does not apply equally. gbz80
`my_strcmp`: keep-DE was really 53 B (drop saved 1) and move-DE 42 B (saved 21); they were
compared as 54 and 63, so the worse one won.

**3. The add-back hid part of the estimator's errors**, and `cse-alias-pick`'s margin was tuned
on the miscounted sizes. Fixing 1 and 2 alone made interpbench 11% slower in sp mode and on
gbz80 (`vm_run`: estimates 402 and 401, real 399 and 404, 25.7M against 28.7M ticks). The
rejected render loses the IY home, or on gbz80 the stack-parked one.

## What the branch does

- `rearb_line_bytes` is rewritten on operand classes. It agreed with z80asm on every form the
  long_ir and bench sources emit, on all 12 CPU configurations.
- The add-back is off (`--opt-disable=rearb-real-size` restores it).
- `cse-alias-home`: where the alias render holds a value in IY that the plain one does not, or
  the CPU has no index register, the plain render has to be clearly smaller.
- Tests: `long_ir/rearbsize.c`, `aliaspick_asm.ok`.

## Measured

Against the three frame-access commits without it (all 12 CPUs, long_ir and benches, no result
differences):

| | |
|---|---|
| long_ir size | about -1.3 KB outside kc160; kc160 -1.6 KB |
| listbench ez80 | -21% ticks, +16 B |
| strbench sp, ez80 | -5.5%, -21 B |
| divbench, several | about -2% |
| worst bench | bitfieldbench r2ka +1.0% |
| worst long_ir ticks | condinc ez80 +3.2%, boolcarry r4k +2.1% |
| worst long_ir size | shrmask 8085 +17 B |

The bench gains are renders landing differently, not better code generation. `cse-alias-home`
alone is -263 B and +0.017% ticks, with no gain over 2% outside the interpreter shape
(interpbench and `aliaspick`): it is a guard for that one shape.

## Why it was parked

The gains are perturbations of which render wins. The picks cannot be made reliable from static
estimates: ticks depend on which arm of a condition runs and how often a loop goes round, and
the estimate has neither. It rated the slower `vm_run` slightly faster.

## Still open if it is revisited

- **copt runs after the sizes are compared.** It removes `push rr; pop rr` (`#AF`) and
  `ex de,hl` twice (`#284`), which inflate one render and not another. Removing them in the
  post-render filter was tried and backed out: they never reach the output anyway, so it only
  moved picks, for a net loss (the hl and ex pairs -22 B, adding af, de and bc +91 B). Running
  copt on each candidate before measuring would be the exact way.
- `bcbytes` r4k: the tick estimate picks a bigger, slower render in a near tie.
- `homeexit`: `slot0-pick`'s 6 B margin was tuned on biased sizes; the real gain is 4 B.
- `gbwm_see_halves` (`ld l,X; ld h,Y` kills HL) is on only for `dead-ld-hl-const`. It was held
  back because the add-back made gbz80 `my_strcmp` worse; not retried since.
- A better direction than more margins: break near ties on structure (a value kept in a
  register inside a loop), let ticks decide only large differences.

## How it was measured

- **Estimator against the assembler.** The estimator sees text before copt, so compile the
  long_ir and bench sources with a pass-through `z88dk-copt` (`exec cat`) first in PATH, for
  each CPU. Keep one example of every instruction form, replacing symbols with a constant and
  branch targets with `ASMPC`. Assemble each set with `z88dk-z80asm -l`; a line's real size is
  the next line's address less its own. Compile `rearb_line_bytes` on its own, with the CPU
  macros mapped to a variable, and compare line by line, weighted by how often each form occurs.
- **A/B of two compilers.** Build each source on all 12 configurations with both, compare the
  `-S` output first, and build and run only what differs, recording bytes, ticks and the test
  result. Use one queue of at most as many jobs as cores.
- **VM1 is `z88dk-ticks -mvm1`.** `-mkr580vm1` runs nothing, and an A/B then passes vacuously.
