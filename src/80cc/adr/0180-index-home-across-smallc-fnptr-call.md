# ADR 0180 — An index-register home survives a plain function-pointer call

Status: **Accepted**. On by default. Opt out with `--opt-disable=idx2-fnptr`
(and the existing `idx2`, `idx2-fp-calls`, `idx2-call-ez80` gates).
Regression test: `test/suites/long_ir/idx2fnptr.c` (runtime on all CPU/frame
rows, plus an asm check that the sp-mode z80 build homes the struct pointer in
IX).

## Context

`func_idx2_self_use` rejected any function containing an indirect `IR_CALL`
(`fnptr_vreg >= 0`) in both frame modes. Two cases genuinely need the
restriction:

- A fastcall / `__sdcccall(1)` indirect call loads the function pointer into
  the spare index register (`idx2`: IX in sp mode, IY in fp mode) to free HL
  for the argument (`push hl; pop ix/iy; call l_jpix/l_jpiy`), so the dispatch
  itself clobbers the register.
- Far accesses/far function-pointer calls use the far helpers (IX/`l_farcall`).

A plain smallc-ABI indirect call has no such conflict: it loads the pointer
into HL and dispatches through `call l_jphl` (`jp (hl)`, or `call (hl)` on
Rabbit 4000+), touching neither index register. Rejecting it also blocked the
`idx2` home for struct-pointer parameters dereferenced around callbacks (for
example stdcbench's `cvu_get_huffman_recursive` / `cvu_get_huffman_iterative`,
whose `state->input()` is a plain function-pointer call), so every field access
reloaded the pointer into BC and rebuilt the address with `ld de,K; add hl,de`.

## Decision

`func_idx2_self_use` returns true only for:

- far loads/stores/symbols and `far_fnptr` calls; and
- indirect calls whose `CallInfo` is `IR_ABI_FASTCALL` or has `SDCCCALL1`
  (the dispatch paths that load the function pointer into idx2), or any
  indirect call when `--opt-disable=idx2-fnptr` is set.

A plain smallc indirect call no longer blocks `idx2_home_available`. All the
existing acceptance rules are unchanged: `idx2_home_realizable` still requires
in fp mode with calls a read-only dereference-base parameter with enough field
accesses to repay the save/restore, and in sp mode a read-only parameter or
counter; CPU exclusions (`IS_RABBIT`, `IS_KC160`, and `IS_EZ80` in fp) stay.

The callee of a plain C function pointer follows the same callee-saved IX/IY
ABI as a direct call (the library IX/IY-safety decision in
`func_call_clobbers` covers both), so a value homed in IX/IY is preserved
across the call exactly as it is across a direct call. Other IY/IX homes
(LRA, IY packs) remain governed by `op_clobbers`, which still models an
indirect call conservatively as clobbering all registers; only the idx2 home
is admitted across it.

## Consequences

- A struct pointer read around a callback can stay in IX/IY across the call
  (fp mode: IY; sp mode: IX, saved in the prologue by `frame_has_saved_ix`).
- Functions containing a fastcall/sc1 indirect call still get no idx2 home and
  `ixind` keeps pinning the IX save/restore rules; `fnptr_fastcall` covers the
  dispatch.
- `--opt-disable=idx2-fnptr` restores the pre-relaxation rule.
- Test `long_ir/idx2fnptr.c` compares the indirect-call walker against a
  direct-call reference on all CPU/frame rows; the asm check requires the
  sp-mode z80 `step_indirect` body to use `(ix+` (old compiler uses `ld hl,bc`
  / `add hl,de`).
