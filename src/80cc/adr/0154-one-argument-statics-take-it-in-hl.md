# ADR 0154 — A one-argument static function takes its argument in HL

Status: **Accepted**. On by default (`auto-fastcall`), covered by
`test/suites/long_ir/autofc.c`. Item 5 of `REGALLOC_GAPS_PLAN.md`, first step.

## Context

Every call pushes its arguments, the callee reads them back off the stack, and the
caller pops them. For a function nothing outside the file can call, the convention
is ours to choose. 80cc already implements `__z88dk_fastcall` (one argument in HL,
or DEHL for a long; normal return), so a static function with one parameter can
simply be given it.

The use scan (`use_total` / `use_calls`, `prior_refs`) that ADR 0144 relies on says
when that is safe: every reference to the name in the file is a call, none comes
before the definition, and no inline asm names it. Then every caller is lowered
after the definition and sees the convention, and no pointer to the function
exists that a caller of a pointer would push for.

## Decision

`auto_fastcall` (declparse.c), at the start of a function definition: a static
function with exactly one parameter (1, 2 or 4 bytes, not floating, not a
struct, not `long long`), not variadic or K&R, carrying no other convention
(`__z88dk_callee`, `__sdcccall(1)`, banked, naked, critical, interrupt, …), whose
every reference is a later call, gets `FASTCALL` on its type and symbol.

`__sdcccall(1)` would also cover two arguments (the second in DE), but it changes
the return registers and stack cleanup too, and its gbz80 form differs; it is the
next step, not this one.

### Three bugs in the fastcall entry, found by this

Hand-written `__z88dk_fastcall` functions are rare, and turning it on for every
eligible static exposed three ways the entry placed the argument wrongly. All three
are fixed for explicit fastcall functions too:

1. **Index-register home** (`queenbench` hung): a read-only argument the allocator
   homed in IX was treated as an HL home, so IX was never loaded. The entry now
   moves it in with `emit_hl_to_idx_word`.
2. **Register home with a slot** (`histbench` wrong result, sp mode): a BC home over
   part of the function still reads the slot elsewhere, and the slot was never
   written. The entry now stores the argument to its slot first when it has one.
3. **No slot at all** (`dsword_fp`, fp mode): a pushed parameter reloads a
   clobbered register home from the caller's slot; a fastcall argument has none,
   and `slot_off` returned −1, so the fp reload read `(ix-3)`, below the frame.
   `ir_home_requires_slot` now gives a fastcall argument with a register home a
   frame slot (`fastcall-arg-slot`); ADR 0155 widened this from "when the
   function makes calls" to every BC/DE home, drops the slot again where the
   render never reads it, and restates the numbers for all fourteen configurations. The alt-bank
   (exx) home is not offered to a fastcall argument at all; its entry has no move.

## Consequences

Benchmarks, `auto-fastcall` off → on, ticks and bytes:

| CPU   | faster / slower | geomean ticks | bytes |
|-------|-----------------|---------------|-------|
| z80   | 13 / 5          | 0.984         | −165  |
| 8080  | 17 / 2          | 0.990         | −220  |
| 8085  | 14 / 4          | 0.994         | −134  |
| gbz80 | 16 / 3          | 0.991         | −141  |
| vm1   | 17 / 1          | 0.987         | −230  |

Largest gains: `predbench` −4.9 % z80 / −4.2 % 8080, `shiftbench` −2.7 % z80.
Regressions: `lexbench` +4.4 % z80, +4.8 % 8080, +6.9 % vm1; `charmulbench` 8085
+4.4 %; `vecbench` 8085 +2.2 %. In `lexbench` the call no longer pushes, so the
accesses between the old push and the call count towards the slot-0 choice
(`ir_slots.c`), and the call's result now outranks the walking pointer for the
cheap top-of-stack slot. Discounting a use that directly follows its definition
(served from HL) was tried as `slot0-adjacent`: 5 cells faster, 7 slower, and
`lexbench` unchanged, so it was dropped.

`examples/` and `support/benchmarks` (z80 and 8080): 3 programs change, all
smaller (−28 B, 14 functions). Few functions there are `static`; library and
modern application code use it far more.

The callee still pushes the incoming HL to give the argument a slot when the
argument is spilled, which is the existing fastcall entry; a function that uses the
argument once could take it straight from HL.
