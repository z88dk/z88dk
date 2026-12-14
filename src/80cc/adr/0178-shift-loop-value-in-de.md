# ADR 0178 — A shift-and-test loop value lives in DE

Status: **Accepted**. On by default. Opt out with `--opt-disable=de-acc-retry`,
`--opt-disable=declean-bitop-reg`, `--opt-disable=declean-shift-home`,
`--opt-disable=declean-bcadd`, `--opt-disable=declean-home-byte`. Regression test:
`test/suites/long_ir/shiftloop.c` (behaviour on 15 builds; a z80 fp asm check that the
loop reads the value from E, shifts DE, and never pops the value from the stack).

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

## Consequences

z80, 80cc, `test/suites/m4bitcount`:

| | before | after |
|---|---|---|
| fp ticks | 1,795,992 | 1,609,830 (-10.4 %) |
| fp bytes | 3,517 | 3,534 (+17) |

The sp form is unchanged: the `& 1` temp is spilled in sp and its word store stages
through DE, so the region still fails there. Of the 41 bench suites × sp/fp only
`m4bitcount` fp changes; with the opt-outs the compiler is byte-identical to the
previous one (ADR 0004). A clean `long_ir` run passes, including the new `shiftloop`
test.

## Not done

- The sp half: narrow a masked value (`x & K`, K ≤ 0xFF) to a byte so its store goes
  through A instead of the DE-staging word store.
- `popcount_kernighan`'s shape: the value is both a parameter and an accumulator;
  the accumulator picker rejects parameters and the general picker rejects
  accumulators.
- The shift itself is `ld hl,de / srl h / rr l / ex de,hl`; an in-place
  `srl d; rr e` home-def would save another 8 T per iteration.
- A general DE home on an incrementing counter renders a loop-top rehome from the
  stale slot on Rabbit/kc160 (`ld hl,(sp+0); ex de,hl` resets the counter every
  trip). The retry never selects one now, but the underlying home fault is
  unaddressed and away from this feature.
