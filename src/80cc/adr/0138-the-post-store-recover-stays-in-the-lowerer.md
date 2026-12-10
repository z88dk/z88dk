# ADR 0138 — The post-store `ex de,hl` recover is not dropped in the lowerer

Status: **Rejected**. 23 July 2026, same arc as ADR 0137. Reverted.

## Context

`spill_and_swap_unless_dead` (`ir_lower_analysis.inc.c`) emits a recover after
`store_hl`: `ex de,hl` on z80, `ld h,d; ld l,e` on gbz80. It exists so that
`commit_hl_word`'s `cache_hl(v)` is truthful. The lever was to skip the recover
and suppress `cache_hl` when the value looked unused, gated by
`--opt-disable=hl-recover-drop`. The predicate came from `cur_bb` /
`cur_op_idx` (`bb->live_out` plus the next op's `ir_op_uses`).

## What happened

It was believed that correctness did not depend on the predicate: the value is
in its slot, so any reader reloads. That was wrong. It **miscompiled `intbench`**
(crc 0xEE7E) on both paths:

- at the end of a block, where the value rides the `bb_hl_out` HL carry to a
  successor and is invisible to the IR's `live_out`;
- mid-block, where "leave v in HL and `cache_hl`" is a contract that the
  deferred-store, stack-transient and HL-carry machinery relies on beyond a
  next-op scan.

`long_ir` stayed 65 of 65 green. The runtime suite caught it: `intbench` passes
with the gate off and fails with it on.

## The opportunity was small

gbz80 only: corpus instructions −239 (−0.88 %). z80: −14 (0.05 %, noise). The
271 z80 `ex de,hl; ld hl,` cases have the next op read `v` from its slot while
HL addresses something else, so the recover feeds a real later consumer.

## Lesson

The `bb_hl_out` HL-carry dataflow is genuinely required. A value-commit's HL
residency cannot be skipped from IR-level liveness.

## To reopen

The gbz80 −239 looks reachable safely as a **post-render peephole**: drop a
dead one-way `ld h,d; ld l,e` before a label followed by a full HL reload. That
is sound because the reload is the unique successor's first instruction on every
path, and copt cannot do it because the label breaks its window. Not built.
