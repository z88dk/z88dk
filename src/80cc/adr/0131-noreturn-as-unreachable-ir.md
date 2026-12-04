# ADR 0131 — `noreturn` makes the code after a call unreachable

Status: **Accepted**. Gated: `--opt-disable=noreturn` leaves the call as an
ordinary one (the diagnostic stays).

## Context

`[[noreturn]]`, `_Noreturn` and `__attribute__((noreturn))` were parsed and
ignored. A call to `exit`, `abort` or `longjmp` still got its argument-cleanup
`pop`s, the saved-BC `pop`, and whatever followed, including a `ret` and an
epilogue that can never run. The library headers had no way to say it either: the shared headers are read
by other compilers and C modes as well.

## Decision

1. **The attribute is a Type flag, `NORETURN`,** set by the attribute parser or
   by a leading `_Noreturn` (`attr_set_noreturn`, at file scope and in a
   declaration). Later declarations keep it.
2. **A call to a `NORETURN` function ends its basic block.** After
   `op->call`, `ir_build` marks the call (`CallInfo.noreturn`), emits an
   `IR_RET` with `imm = IR_RET_UNREACH` (0x756e72) and opens a new block for
   anything that follows, with a dummy zero result vreg so the expression still
   has a value. `ir_opt_prune_unreachable` removes the blocks nothing reaches.
3. **The lowerer drops what cannot run.** For a noreturn call it emits no
   caller-cleanup pops, no saved-BC `pop` (both the `bc_saved` path and the
   pre-pushed-argument path), and the `IR_RET_UNREACH` return emits nothing.
4. **A noreturn function that can return is diagnosed.** After the prune,
   a reachable `IR_RET` that is not `IR_RET_UNREACH` warns `invalid-noreturn`
   at that op's own file and line, not the end of the function.
5. **Headers use `__Z88DK_NORETURN`,** defined as `_Noreturn` only under
   `__80CC` and placed before the type (`extern __Z88DK_NORETURN void __LIB__
   exit(int)`): a trailing `_Noreturn` is not parsed. `exit`, `exit_fastcall`
   and `l_longjmp` carry it.

## Consequences

An argument push that was pre-pushed before a noreturn call leaves a `push bc`
that is never popped: the `pop` is skipped (correct, nothing runs after it),
but the matching save stays. Accepted, it never executes past the call.

A noreturn function whose end is reached without a `return` reports the line of
the last statement, since the implicit return carries a stale line.

## Tests

`test/suites/long_ir/noreturn.c` (behaviour, with a `longjmp` target),
`noreturn_asm.c` (no cleanup after the call, including a leading `_Noreturn`)
and `noreturn_diag.c` (the "can return" warning and its line).
