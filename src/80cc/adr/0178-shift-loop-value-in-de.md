# ADR 0178 — A shift-and-test loop value lives in DE

Status: **Accepted**. On by default. Opt out with `--opt-disable=de-acc-retry`,
`--opt-disable=declean-bitop-reg`, `--opt-disable=declean-shift-home`,
`--opt-disable=declean-bcadd`, `--opt-disable=declean-home-byte`,
`--opt-disable=and-byte-imm`, `--opt-disable=de-param-acc`,
`--opt-disable=fused-dec-and`, `--opt-disable=declean-inc-bc`,
`--opt-disable=de-shift-inplace`. Regression tests:
`test/suites/long_ir/shiftloop.c` (behaviour on 15 builds; fp and sp asm checks that the
loop reads the value from E, shifts DE in place, and never parks it with push/pop) and
`test/suites/long_ir/maskstore.c` (a narrowed byte stored to a word) and
`test/suites/long_ir/kernighan.c` (the bit-clear loop on 15 builds; fp and sp asm checks
that the bit-clear is fused into DE/HL and the value stays out of its slot).

## Context

`m4bitcount`'s `popcount()` (`while (v) { c += v & 1; v >>= 1; }`) trailed x80cc by
1.44x. The value `v` stayed in its slot and was popped/pushed twice per iteration
(42 T): the count accumulator owned BC, the count update clobbers HL, and a word that
is only shifted and tested had no register home at all. x80cc keeps the value in BC
(shifted in place with `srl b; rra`), the count in HL (`add hl,de`) and DE as the
zero-extended bit scratch.

The allocator's candidate set could not express that shape: the accumulator picker
takes `v = v OP w` (not a shift), the general picker excludes accumulators, and the
index homes want a step shape. Worse, when the count's DE-accumulator pick was
rejected, the general phase never ran for that allocation — DE was already owned.

## Decision

- `de-acc-retry`: a rejected reduction-accumulator DE pick re-runs `ir_alloc` with
  that vreg vetoed for the accumulator class only (`ir_alloc_de_acc_veto`), so the
  general phase can offer DE to the loop value. The retry is transactional: it is
  kept only when a word home actually lands; otherwise the proven fallback allocation
  is restored and `whome_rejected` hands it to `[de-rearb]` exactly as before. A
  re-roll that forms no home can be markedly worse than the fallback (intbench +19 %
  in A/B), and this is what makes the retry safe. The kept home must also be the
  shift-and-test shape (`word_home_is_shift_loop`): a general home landing on any
  other shape is discarded and the fallback stands.
- Three region-proof widenings, each mirroring an emitter path that leaves DE intact:
  - `declean-bitop-reg`: a const AND/OR/XOR whose dst rides BC or an index register
    is committed by `ld bc,hl` / `push hl; pop <idx>` / HL itself.
  - `declean-shift-home`: a const shift of the home itself runs in HL/A (or the z80n
    in-place barrel) and the commit re-establishes DE. Excluded where the shift
    helper takes its value in DE (808x `l_asr_u`, vm1).
  - `declean-bcadd`: a word ADD with an operand in the BC home takes `add hl,bc` and
    never touches DE. A pending lazy spill is resolved first inside a word-DE region,
    so the emitter cannot fall through to the DE-staging generic path.
- `declean-home-byte`: a byte read of the word DE home reads E. The slot is stale
  once an in-loop def updates DE in place, and the residency tracker is separate
  from the generic DE cache.
- `and-byte-imm`: a word AND with an immediate mask inside one byte (`v & 1`)
  narrows to a byte. The existing `and-byte-shr` rule covers a mask in a vreg but
  not an immediate one, and the word form is what blocked the sp region: a spilled
  `v & 1` temp stores through DE. Narrowed, the store goes through A, and the
  word ADD zero-extends the byte operand. It narrows only when at most one
  *word-value read* would re-widen the byte (`vreg_word_value_uses`: ADD/SUB
  operands, a SHL/SHR value operand, a widening MOV; shift counts and call
  arguments do not count). A value read several times was widened once into a
  word home and costs `add hl,bc` per use; narrowed, every read re-widens —
  widthbench's `k & 63` has two address ADDs in `mix_char` and an ADD plus two
  widening MOVs in `mix_store`, and narrowing those alone cost +1.75 % on
  widthbench_sp (+0.46 % with only the ADD/shift count). Values that feed calls
  (callbench's `k`) still narrow.
- The store fix the widening forced: `gen_st_mem` chose a byte store from the
  *source* vreg's width, so a narrowed byte stored to a wider element (`int t[i] =
  v & 255`, or the same through a global) wrote one byte and left the high byte
  stale. The byte-store paths now key on the destination element
  (`kind_scalar_width(op->mem.elem) <= 1`); a word destination takes the word
  store, which zero-extends. `and-byte-shr` could already reach this path, so the
  miscompile is pre-existing — `and-byte-imm` only made it common (localbench
  failed its host-verified checksum until this was fixed).
- The same narrowing exposed a stale-slot read in the SHL/SHR >= 8 direct
  slot-read fast paths: when the narrowed byte stayed in A with its store
  skipped as dst-dead, `((uint8_t)y & 0x18) << 8` read the uninitialised frame
  slot (`ld h,(ix-1)`). Both fast paths now require the source to be absent from
  the A cache, byte home and index-half home, so the A-cache reader path serves
  it. Regression: `long_ir/shl8mask.c`.

- `de-param-acc` + `fused-dec-and` + `declean-inc-bc`: `popcount_kernighan`'s
  `value &= value - 1` makes the value both a parameter and a reduction
  accumulator — the accumulator picker rejects parameters and the general picker
  rejected accumulators, so the value stayed in its slot. A parameter
  accumulator is now offered the general DE home (`de-param-acc`), and the
  adjacent `t = home - 1; home = home & t` pair is fused into one byte-wise
  sequence (`ld h,d; ld l,e; dec hl; ld a,e; and l; ld e,a; ld a,d; and h;
  ld d,a`; the SUB half emits nothing) so the temp never spills. The counter is
  BC-homed and `inc bc` counts as DE-clean inside the general word home.
- `de-shift-inplace`: a logical constant right shift of the home by 1..4
  (`value >>= 1`) shifts DE in place (`srl d; rr e` per bit, 16 T for `>>1`)
  instead of the HL round trip `ld hl,de; srl h; rr l; ex de,hl` (28 T).

## Consequences

z80, 80cc, `test/suites/m4bitcount`:

| | before | after |
|---|---|---|
| sp ticks | 1,796,016 | 1,378,187 (-23.3 %) |
| sp bytes | 3,537 | 3,552 (+15) |
| fp ticks | 1,609,830 | 1,378,163 (-14.4 %) |
| fp bytes | 3,534 | 3,532 (-2) |

The sp form needed `and-byte-imm`: with the word `v & 1` temp spilled, its store
staged through DE and the region still failed; narrowed, the store goes through A
and the sp loop forms the same DE-home body as fp (the function even drops its frame
pointer). Step 1+2 alone gave fp 1,795,992 -> 1,609,830; step 3 narrows both and
brings sp level with fp.

Corpus A/B (41 suites × sp/fp, 80cc z80, branch head -> this branch): 17 cells
change, net -6,991,875 ticks. m4bitcount is -23.3 %/-14.4 %; the other movers are
localbench -1.3 %/-1.9 % (frame aggregates), cmpbench -1.7 %/-2.8 %,
bitfieldbench -0.6 %, divbench_sp -0.34 %, rle -0.05 %, against small
regressions predbench +0.4 %, callbench_sp/fp +0.25 %, matrixbench_sp +0.37 %
(fp -0.09 %). Widthbench is unchanged (byte- and tick-identical): its `k & 63`
index is read as a word value several times, and the gate above leaves it
word-wide. With `de-param-acc`, `fused-dec-and`, `declean-inc-bc` and
`de-shift-inplace` disabled the compiler is codegen-identical to the previous
commit on every cell. (The narrowing's own opt-out is `and-byte-imm`; the store
fix is unconditional, but it only changes stores that were previously
miscompiled. Narrowed temps keep the DE temp pool — ADR 0182.)

The general home exposed a pre-existing eZ80 lowering bug: `instr_effects` did
not know the eZ80 `lea`, so the invalidate-by-default rule dropped the DE value
belief after any index-register read and a later read of the home reloaded its
stale slot (ivnarrow_exits, ez80_z80: the exit `gi = i` read garbage). `lea`
now records that it writes only the destination pair. A clean `long_ir` run
passes, including the new `shiftloop`, `maskstore` and `kernighan` tests.

## Not done

- A general DE home on an incrementing counter renders a loop-top rehome from the
  stale slot on Rabbit/kc160 (`ld hl,(sp+0); ex de,hl` resets the counter every
  trip). The retry never selects one now, but the underlying home fault is
  unaddressed and away from this feature.
