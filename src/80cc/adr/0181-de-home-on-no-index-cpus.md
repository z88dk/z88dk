# ADR 0181 — The DE pointer home on CPUs without an index register

Status: **Accepted**. On by default, every CPU. The byte-home eviction is gated by
`--opt-disable=de-evict-byte`; the re-entry reset is unconditional. Regression test:
`test/suites/long_ir/deptr_lea.c` now adds gbz80 and vm1 asm checks for the nested walker,
plus the existing runtime rows.

## Context

The frame-array walker (ADR 0177) was tuned on the Z80, where the outer pass counter can
live in an index-register half (`IYL`/`IYH`) and the walking pointer keeps DE. On CPUs with
no index register (GBZ80, KR580VM1) two allocator paths stopped the same loop from getting
its DE home and left the IVSR-stepped pointer spilled to a slot:

- The outer pass counter is a byte candidate. With no index half available it takes the
  byte home in E, and the general DE-home phase refused to promote any word candidate
  because `E`/`D` share the DE pair.
- `ir_alloc` can call itself recursively after narrowing a reversed-loop counter
  (`IR_VREG_CD_COUNTER`). The re-entry cleared `vreg_to_phys` but inherited the outer
  pass's `word_home_vreg`/`de_home_general`/`de_home_is_ptr` and its pre-pick snapshot, so
  the general DE phase was skipped and the pointer stayed spilled.

Both shapes are the `m4memory` nested `memory[i] = (unsigned char)i` loop inside a pass loop.

## Decision

- In `unified_arbitrate`'s general DE-home phase, when a byte home occupies E or D and the
  winner is a walking-pointer candidate (``CF_DE_PTR``), compare the byte candidate's
  benefit with the DE candidate's benefit. If the DE benefit is larger, demote the byte home
  to its slot and take DE. This happens after the pre-pick snapshot is taken, so a rejected
  DE pick restores the byte home with the rest of the baseline. Gate: `de-evict-byte`.
  General word DE homes never evict a byte home (a derived-IV DE pick alongside an index
  home exposed a latent bug in `ivpair`).
- At the top of `ir_alloc`, release any pre-pick snapshot and clear
  `word_home_vreg`, `de_home_general` and `de_home_is_ptr` so a re-entrant allocation starts
  clean.
- A CD counter narrowed to a byte keeps its `IR_VREG_CD_COUNTER` flag, and
  `byte_home_realizable` rejects that flag: the narrowed counter stays a byte slot
  (`dec (hl)`), as on the CPUs where this already happened by accident of a stale
  pick.
- `op_de_clean`'s `declean-bcadd` rule now requires two register operands
  (`src[1] >= 0`): an immediate `ADD` with a BC operand takes the generic DE-scratch
  path (`ld de,K; add hl,de`), so it is not DE-clean. `ivpair` exposed this once the
  pointer DE home was admitted alongside an E byte home.

## Consequences

- GBZ80 and VM1 nested frame-array walkers keep the pointer in DE with `ld (de),a / inc de`
  beside the BC index.
- The Z80/8080/8085 and Rabbit/KC160 paths keep the byte-slot counter (`dec (hl)`);
  only the no-index-register DE blocker changes.
- `deptr_lea_gbvm_asm.ok` fails if either CPU's `fill_nested` body loses its DE store.
- `--opt-disable=de-evict-byte` restores the old E-blocking decision.
