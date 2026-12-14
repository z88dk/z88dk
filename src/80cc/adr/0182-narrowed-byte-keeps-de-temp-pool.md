# ADR 0182 — A narrowed byte keeps the DE temp pool

Status: **Accepted**. On by default, every CPU. Opt out of the narrowing itself with
`--opt-disable=and-byte-imm`; there is no separate gate for the pool and cache-read hooks.
Regression tests: `test/suites/long_ir/narrowop.c` (runtime rows on the standard matrix) and
`narrowop_r2ka_asm.ok` (checks the Rabbit `narrow_mix` body has the narrowed mask widened
into DE and exactly the two expected `sp+0` word stores).

## Context

`and-byte-imm` (ADR 0178) narrows a word `v & mask` with a byte-sized immediate to a
width-1 vreg. The allocator's PR_DE temp pool — width-2 single-use temps whose producer can
write straight into DE and whose only reader is the next binop's `src[1]` — rejected width-1
producers, so the narrowed temp spilled to a byte slot instead of being widened into DE by
its consumer. The byte store path (`store_a_byte`) clobbers HL on the sp path; lazy-spill
pass 1 then records reloads of the preceding shifted word temp, so pass 2 keeps its slot
store (and the accumulator stores between terms) even after the byte store itself is elided.
On Rabbit this showed up as a divbench regression from extra `ld (sp+0),hl` stores around the
constant-divide expressions.

A second, independent gap: `load_binop_operands` served operands from the HL/DE register
cache without calling `ss_note_cache_read`, so the lazy-spill dead-store dataflow assumed
those uses were slot reloads and kept stores that pass 2 did not read.

## Decision

- Extend the PR_DE temp pool to a width-1 `IR_AND` with an immediate mask (and the folded
  width-1 `IR_MOV` of a width-2 value) whose next op is a width-2 `IR_ADD`/`IR_SUB`/`IR_RSUB`
  reading it as `src[1]`.
- Because the pool is register-backed, `byte_dst_cache_ok` keeps the narrowed byte in A
  with no slot store; consumers use the existing A-cache widening paths (`ld e,a; ld d,0`
  for the DE operand, `ld l,a; ld h,0` for HL).
- The `gen_add` commutative-chain fastpath requires `!a_has(src[1])`: an A-cached byte
  operand is already cheap to widen into DE while preserving HL, so do not swap `src[0]`
  into DE and route the byte through HL.
- `load_binop_operands` records `ss_note_cache_read` for every operand served from the HL or
  DE register cache (`hl_has(src0)`, `hl_has(src1)`, `de_has(src1)`, and the non-pending
  `de_has(src0)` swap path).
- `try_tos_rmw_reg` accepts a width-1 `src[1]` on the CPUs it already covers: `load_to_de`
  zero-extends the byte into DE, matching the same in-place TOS update the word form took.

## Consequences

- The Rabbit/Rabbit 4K/6K/KC160 divbench constant-divide code returns to its word-form
  shape while keeping `and-byte-imm`'s gains on m4bitcount, cmpbench and localbench.
- The cache-read recording removes false-live stores elsewhere (queenbench fp, fixedbench
  sp are the visible cells), and the z80n TOS RMW path stays byte-identical to the word
  form.
- `--opt-disable=and-byte-imm` still restores the unnarrowed IR.
