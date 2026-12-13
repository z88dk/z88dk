# ADR 0177 — A walking pointer into a frame array lives in DE

Status: **Accepted**. On by default, every CPU. Opt out with `--opt-disable=NAME` for `ivsr-lea`,
`de-ptr-lea`, `de-ptr-anyinit`, `de-ptr-trunc-store`, `de-ptr-bcstep`, `de-ptr-wstore`. Regression
test: `test/suites/long_ir/deptr_lea.c` (behaviour on 12 builds, and a z80 asm check); `stkbase_asm`
now accepts the new store form; `seqloops` covers the post-step counter home (below).

## Context

`m4memory` (`for (i = 0; i < 1000; i++) memory[i] = (unsigned char)i;` over a local array, inside
a pass loop) trailed x80cc by 1.5x. x80cc keeps the index in DE and a walking pointer in HL:
`ld (hl),e / inc de / inc hl`. 80cc rebuilt `ld hl,0 / add hl,sp / add hl,bc` on every trip
(32 T), because `ivsr-suppress-lea` declined to step a pointer whose base is a frame address.
With the suppression off it was slower still (2.02M against 1.74M ticks): the stepped pointer sat
in the stack-top slot (`pop hl / push hl`) while DE and HL were free.

The loop-regalloc pointer home (`CF_DE_PTR`) is the machinery for this, and four things kept the
pointer out of DE:

1. `de_ptr_realizable` accepted only `LD_SYM`, `LD_IMM`, `MOV` and a small `ADD`/`SUB` as the
   init, not the frame `LEA` that a local array's address is.
2. It required the init in the entry block. Loop-invariant motion hoists the `LEA` to bb0, but the
   pointer is copied from it (`MOV`) in the body of the outer loop, which is where it starts again
   on every pass.
3. The region proof (`op_de_clean`) counted the `CONV_TRUNC` that feeds the byte store dirty, and
   the `inc bc` of the counter dirty whenever a DE home was active.
4. The byte store through the pointer took `ld hl,de / ld (hl),c` instead of `ld a,c / ld (de),a`.

## Decision

- A pointer initialised by a frame `LEA` may take DE. `gen_lea` writes the address into DE
  (`ex de,hl`) and marks the slot stale, as `gen_ld_sym` does for an array symbol (`de-ptr-lea`).
- The init may be outside bb0 when its block dominates every other reference to the pointer
  (`def_block_dominates_refs`; `de-ptr-anyinit`). This covers the loop-invariant `LEA` copy, and
  the shapes the lowerer can write straight into DE (`LD_SYM`, `LD_IMM`, a small `ADD`/`SUB`).
- A word to byte truncation whose only reader is the store through the DE pointer is fused:
  `ld a,c / ld (de),a`. The truncation, and `inc`/`dec` of a BC-homed word, are DE-clean under the
  pointer home (`de-ptr-trunc-store`, `de-ptr-bcstep`).
- A word stored through the pointer home is not DE-clean: the home is flushed and dropped first,
  so the store cannot address through the previous pointer (`de-ptr-wstore`).
- `ivsr-suppress-lea` is inverted to `ivsr-lea`: IVSR now steps a pointer whose base is a frame
  address by default. Nothing else in the suite changed when it was off (below), so the suppression
  was only ever costing this case.

The inner loop of `m4memory` is now `ld a,c / ld (de),a / inc bc / inc de` and the compare.

## Consequences

z80, 80cc, `test/suites/m4memory`: 1,737,574 to 1,298,133 ticks (-25%), 3307 to 3306 bytes. All 12
CPU builds pass. The gap to x80cc (1.14M) falls from 1.52x to about 1.14x. All 36 other bench
suites (`*bench`, `m4*`) are identical in ticks and size, and a clean `long_ir` run passes. With
the wider gate (below) the 41 bench suites are again byte- and tick-identical between the narrow
and wide compilers.

## A rejected pick re-allocates, and a counter can move to IY

Widening the init gate to every shape broke `seqloops` `rle()` on kc160, and the cause was not
the init itself. A rejected DE pick makes the lowerer veto the local-pointer class and re-run
`ir_alloc`. With the vetoed pool the IY pack claims IY for a loop reduction, and the index
arbiter then homes the integer post-step counter (`o++`, an `IR_POSTSTEP` subject) in IY over the
whole function. `gen_poststep` knew only the slot forms and the word-DE home, so it read the
counter from its slot — a register home has none — at one byte below the frame (`(ix-9)` with an
8-byte frame).

`gen_poststep` now reads an index-homed operand with `emit_idx_word_to_reg` (`lea hl,iy` on the
eZ80, `ld hl,iy` on the Rabbits, `push`/`pop` elsewhere) and steps the home with `inc`/`dec
<idx>`. The gate is widened as first intended: the bug was in the lowering, not in the init
shape. `seqloops` now covers it on all 15 builds — kc160 sp and fp failed before the fix and pass
after it.

## Not done

A 16-bit shift by one through A (`m4bitcount`), the allocator's preference for HL as the working
register when three words are live, and inlining of small static functions with loops (`m4gcd`).
