# ADR 0158 — Three regressions in m4vcfe and lexbench

Status: **Accepted**. `de-homeslot-loopread`, `jr-back-cond`, `slot0-adjacent`,
`bc-ranged-long` and `callbc-dehl-fresh` are on by default. Tests: `test/suites/long_ir/tosswap.c`
(fib keeps the DE home), `jrbackcond.c` and `slot0cond.c` (both with asm checks).

## Context

The 80cc columns of `BENCH_MATRIX.txt`, refreshed after ADR 0157, showed two
benchmarks slower than the previous refresh (at `c15a76f264`): m4vcfe +12 % to
+45 % on every CPU (z80 sp 1.45M -> 1.96M ticks) and lexbench +4 % to +7 %.
Both regressions came from commits already on master.

A bisect of m4vcfe (z80 sp, each commit built with its own headers and rules)
found three steps:

| ticks | commit | cause |
|---|---|---|
| 1.45M -> 1.51M | `f72e0ca8e5` loop rotation | the rotated bottom test is relaxed to `jr` |
| 1.51M -> 1.63M | the 80cc-inline merge (`inline-single`) | countup's counter takes IX in its caller |
| 1.63M -> 1.96M | `0536ba7a21` DE-home proof | a slot store on every trip |

lexbench: ADR 0154 already recorded it. With auto-fastcall, `classify()`'s
result outranks the buffer pointer for offset 0.

## Decision

1. **`de-homeslot-loopread`** (`mov_home_to_slot_ok`). `0536ba7a21` accepted
   `b = h` (h the word DE home, b a frame word) as DE-clean, so that fib's
   rotating pair keeps DE. In m4vcfe's `arithmetic()`, b is read only after
   the loop (`j = i ... return j`). Accepting the DE home then cost a slot store
   on every trip, where the BC home it displaced kept j in HL. The case now needs
   b to be read inside a loop. m4vcfe -16.9 % z80, -14.4 % 8080; nothing else
   changes; fib keeps `pop hl; push de; add hl,de; ex de,hl`. (Commit
   `7cdb48a70d`.)
2. **`jr-back-cond`** (`filter_relax_branches`). A conditional `jp` is relaxed
   to `jr` because the branch "wins whenever it falls through" (7 T against
   10 T). A loop's bottom test is taken on every trip but the last, and on
   z80/z80n a taken `jr cc` is 12 T. Such a branch now stays `jp` where
   `relax_uncond_ok()` would keep an unconditional `jp`, and never on the R800.
   It must be a branch back to a rotated body label (`_rb`), or a branch from
   block P to the head H of a loop with exactly one latch, over an IR back edge
   P -> H (H dominates P). Two narrower versions were rejected:
   - text direction alone (any backward branch): listbench +1 % (an inner loop's
     exit into the outer latch), interpbench +0.5 % (a switch's range check
     threaded back to the dispatch head);
   - the first placement of the check, which also stopped `dec b; jp nz` ->
     `djnz`.
3. **`slot0-adjacent`** (`ir_assign_slots`). The offset-0 score counts every
   operand. A call's result arrives in HL, and the op right after the call reads
   its first operand from there, not from the slot, so that read is no longer
   counted. Calls only, and not on ez80:
   - after any other def, the scorer gave offset 0 to a value read behind
     gen_call's `push bc` (which it does not model), and divbench and predbench
     lost 1-1.5 %;
   - on ez80 every slot is a cheap `ld hl,(hl)`, and lexbench lost 2 %.

## Tried and rejected

- **`slot0-cond`**: halve offset-0 weights per conditional branch, as the
  allocator's `[mwbc]` weighting does. It made sieve 4.5-5.9 % slower on every
  CPU and was not needed for lexbench.

## Addendum: `bc-ranged-long`, with the stale belief fixed

In a function that handles a long, BC is vetoed for the whole function (the
long ops stage their low half through BC). **`bc-ranged-long`** keeps a
candidate's BC class there when no op in its live range clobbers BC
(`vreg_bc_clean`) and the range is call-free; with no index home to offer
(8080, Rabbit, kc160) the general picker now runs for those candidates alone.

Its first version miscompiled `lcallflags`, `packregs` and `umaxd`. The cause
was one stale belief, in `gen_call`: after a pre-pushed call in a function with
a plain BC tenant, when no BC save was needed, the cache was invalidated because
the callee clobbered BC. That ran after the call's long result had been
committed with the low half stashed in BC and its store skipped on the DEHL
claim (`cur_dehl_dst_dead_safe`). The claim was dropped, and the next op read
the never-written slot. **`callbc-dehl-fresh`** keeps a fresh DEHL result claim
there, as `callbc_fresh_stamp` already did for a word result in BC. The path was
unreachable while the whole-function veto kept plain BC tenants out of long
functions.

Against both off, 41 benchmarks x 14 configurations: no failure, nothing slower;
m4vcfe -7.7 % z80, -12.2 % 8080, -26.3 % gbz80, -21.1 % r2ka, -20.6 % kc160;
md5 -1.2 % to -1.9 % on the Rabbits and kc160. Corpus -518 B over 123 builds.
long_ir: only the known failures. m4vcfe is now at or below the old matrix on
every CPU (z80 1.448M, 8080 1.511M, gbz80 1.570M, r2ka 0.746M). Test:
`jrbackcond.c` (asm check that count()'s counter steps in BC on z80 and 8080).

## Results

`jr-back-cond` and `slot0-adjacent` against off, 41 benchmarks x 14
configurations: no failure, and the only slower cell, lexbench on ez80 (+2 %),
is excluded since then. Faster: lexbench -5.0 % z80/z80n, -4.5 % 8080/z180,
-6.3 % vm1, -4.1 % r800; m4vcfe -3.7 %; strbench -1.6 %; rle -1.1 %;
m4bitcount -1.2 %; ptrbench -0.9 % (z80, fp, z80n). Corpus +503 B over 264
builds: every hot back edge kept as `jp` is one byte larger. long_ir: only the
known failures.

m4vcfe at `b471ce76c1`: z80 1.57M against the old 1.45M, 8080 1.72M against
1.51M; the rest was the inlined counter, fixed by the addendum.
