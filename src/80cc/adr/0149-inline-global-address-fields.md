# ADR 0149 — Inline a large single-call function that is handed a global's address

Status: **Accepted**. On by default (`inline-single-addr`), covered by
`test/suites/long_ir/inlfield.c`.

## Context

ADR 0144 inlines a `static` function called once, but only up to an
`ir_inline_cost` of 12: past that, folding the body into the caller costs the
allocator more than the call saves, and no limit made 11 suites slower.
`recordbench` is the case that rule gets wrong. `churn(&S, 6000)` updates five
fields of one struct through its pointer parameter, about 18 accesses a
iteration. With `p` in IX each access is two 19 T loads (38 T) for a word; inlined,
`p` is the constant `&S` and the same access is one absolute `ld hl,(_S+2)`, 16 T.
x80cc inlines it and wins by 1.6x on z80 and 2.4x on 8080.

The two things inlining changes were measured apart, on copies of the benchmark
with inlining off: using `S` directly in the body gives the whole saving (z80
4.63M to 3.00M); making only the loop bound a constant gives none (4.63M).
**It is the addressing, not the constant endpoint.**

## Decision

A single-call `static` function over the cost limit is kept anyway when it has a
pointer parameter that the body **reads at least six times and never moves** (no op
assigns it, none post-steps it: `ir_param_field_base`). The call is inlined only
if the argument for such a parameter is the address of a global, `&g` or a global
array, possibly cast (`inline_arg_global_addr`). Any other call to it stays a call,
and the function is emitted as before.

The first version accepted any global-address argument and made `charbench` 15%
slower (24.64M to 28.46M): it passes a global buffer to functions that walk it with
a stepping pointer, where inlining buys no absolute offsets and costs allocation.
The never-moved, many-uses test on the parameter is what separates the two.

## Consequences

- z80 `recordbench` 4.63M to 3.00M (-35%), 3,535 to 3,465 bytes; 8080 7.10M to
  4.06M (-43%), 4,246 to 4,110 bytes. Both now beat x80cc (3.12M on z80). No other
  benchmark changes on z80 or 8080.
- The count of six is not tuned. It was chosen to admit field churn and refuse a
  stepping walk; a different threshold has not been measured.
- Only a global's address qualifies. A constant that is not an address, a local
  struct, or a pointer in a register is not inlined for this reason.
