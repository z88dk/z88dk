# ADR 0176 — Word values in register pairs are compared, moved and subtracted half by half

Status: **Accepted**. On by default, every CPU. Opt out with `--opt-disable=NAME` for `cmp-pair-bytewise`,
`pair-mov`, `pair-sub-home`, `home-test-zero`, `pair-forms-cover`, `param-copy`. Regression test:
`test/suites/long_ir/pairloop.c` (behaviour on 11 builds, and a z80 asm check).

## Context

`m4gcd` trails x80cc by 2x. x80cc does a 16-bit compare, subtract and move byte by byte through A
on any register pair, so a loop's three words stay in BC, DE and HL. 80cc did them in HL
(`sbc hl,de`, `ld hl,bc`), which made HL the working register for everything, so one of the
three words was parked in a stack slot at 20-35 T per access.

Three separate things stopped the loop staying in registers:
1. A compare, move or subtract between two pairs staged an operand through HL, and the DE word
   home's region proof (`op_de_clean`) counted none of them DE-clean, so the home was dropped.
2. The allocator gives a written parameter no BC home (BC has no slot, so a reload after a call
   would read the caller's stale slot), so `a` and `b` in `gcd(a, b)` could not both be registers.
3. The home's own zero test (`while (b)`) was DE-clean only in frame-pointer mode.

## Decision

- `cmp_pair_bytewise_shape_ok`, `pair_mov_shape_ok` and `pair_sub_home_shape_ok` describe a
  branch-fused compare, a MOV and `home = x - y` between BC, the DE word home and an index pair.
  One predicate each, used by the emitter and by both region proofs (`op_de_clean_static_inner`
  and `op_de_clean`: the render calls the second, which has no structural cmp+branch clause, so
  it needs `branch_test_kind`). The emitters (`try_pair_mov`, `try_pair_sub_home`, the existing
  compare fold) read and write the halves directly: `ld a,e / sub c / ld a,d / sbc a,b`.
  The index-pair operand needs index halves; that is checked per operand, not per CPU.
- `home-test-zero`: a zero test of the DE home reads `d` and `e` through A.
- `ir_opt_param_copy`: a width-2 parameter that a loop writes and meets another word in a compare
  or subtract is copied to a fresh local at entry and renamed; the local can take BC. Not done
  when a loop contains a call, and not for a bare move (a rotation of three words copied them
  all and none reached a register).
- A home admitted **only** through these forms is kept only if a pair `SUB` or `MOV` defines it,
  its region covers every loop block that touches it, and every def outside the region is an
  `LD_IMM` or `MOV` (`home_region_covers_loops`). Otherwise the proof runs as before. Without
  this: a plain `s += i` loop moved from IY to a DE home and ran 10% slower; `josephus_no_mod`
  ran twice as slow (the tick estimate in the DE re-arbitration prefers the DE render, wrongly);
  and a NEG before the loop left the home's slot stale for the preheader's re-home (`byterange`).

A fastcall(1) prologue bug found on the way: with a 4-byte frame z180 allocates with
`ld hl,-4 / add hl,sp / ld sp,hl` while an unpushed HL argument is live. `small_frame_form` is now
told HL is live for the whole fastcall(1) fast entry.

## Consequences

`m4gcd` is 9-44% faster on every CPU. `ptrbench` gains 0.1-0.6% on the Z80 family. No other
benchmark in the suite changes on any CPU. The forms fire only where a home is defined by a pair
subtract or move; a counter, an accumulator or a pointer walk is unaffected.

## Follow-up: word stores through the pointer home

The forms let loops that walk a pointer in the DE home (`while (p) { ...; p = tmp; }`) meet the
region proof for the first time. The proof counted every offset-0 store through that pointer
DE-clean, which holds for a byte (`ld (de),a`) but not a word: the value goes through DE, so the
home was overwritten and the next read of it used the stored value as the address. CoreMark's
`core_list_reverse` miscompiled on the z80 size and minsize and every sm83 preset. A word value
now makes the store dirty (`de-ptr-wstore`); `ptrwstore` in long_ir covers it.

## Not done

A 16-bit shift by one through A (`m4bitcount`), a DE or IY home for a stepped pointer
(`m4memory`), and the prologue that still stores both gcd parameters to slots before the loop.
