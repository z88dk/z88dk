# 80cc optimisation options

Every named optimisation the back end can turn off, and what turning it off
does. Two front doors onto one registry:

    zcc ... --opt-disable=name,name     a compiler flag, for a user
    IR_OFF=name,name zcc ...            the same registry, for a measurement

Both take a comma list and accept `all`. Every entry is **on by default**, and
every opt-out is intended to be byte-identical to the compiler before that
optimisation landed — that is the house rule (ADR 0004), and it is what makes
these usable for bisecting a miscompile.

These are optimisations only. A bug fix has no switch here, because turning it off
would bring the miscompile back. Turning an optimisation off can also hide a bug in
the code that depends on it rather than remove it: the two SM83 miscompiles fixed in
`1b038def4e` (the byte-home store-back at a loop exit, and a DE home across a
`*p++` through a stack slot) disappeared with `byte-resident` and `de-bcstore` off,
and were still bugs.

`pattern:<name>` disables one IR pattern-matcher production (ADR 0015).

Names marked **(measure)** exist mainly to attribute a size or tick change; the
rest are real optimisations.

## AST layer

Disabled through the same flag, but a separate bitmask — these run before the IR
exists (ADR 0010).

| Name | Turning it off means |
| --- | --- |
| `fold` | no constant folding on the AST |
| `prop` | no copy/constant propagation |
| `simplify` | no algebraic simplification of binops |
| `typecheck` | skip the AST type-consistency pass |
| `compoundify` | leave compound assignment as read-modify-write trees |
| `strength-reduce` | no AST-level strength reduction |
| `cse` | no common-subexpression elimination |
| `cse-synth` | no synthesised temporaries for CSE |
| `cse-synth-rhs` | synthesised CSE temporaries also collect from the right operand of `&&` / `||`, hoisting a load that only runs when the left does not decide the result |
| `licm` | no loop-invariant code motion |
| `dse` | no dead-store elimination on the AST |
| `dead-code` | keep statically unreachable statements |
| `inline` | do not inline `inline` functions or defer `static` ones (ADR 0144) |
| `inline-single` | do not inline a `static` function that has one call, whatever its size (ADR 0144) |
| `inline-auto` | do not inline functions that are not marked `inline` (ADR 0144) |
| `thread-jumps` | no jump threading across conditionals |
| `demote-poststep` | keep `p++` as a post-step instead of demoting it |
| `loop-reverse` | never reverse a counted loop to count down to zero |
| `trunc-push` | the index of a near pointer, and an explicit cast to a 16-bit integer, keep their 32-bit `+ - * & \| ^ - ~ <<const` arithmetic instead of computing it in 16 bits (so `p[i*N+j]` with `u32` operands calls the 32x32 multiply) |
| `mask-mul` | a product of two values masked to 16 bits or fewer, `((x >> s) & M) * ((y >> t) & N)`, calls the 32x32 multiply instead of `l_mulu_32_16x16` (CoreMark's `bit_extract` product) |
| `demand-narrow` | a long local read only through 16-bit casts (as `mask-mul` leaves CoreMark's `tmp`) is assigned the full 32-bit product instead of a 16x16 one |
| `signed-widen-mul` | `(long)s16 * (long)s16` calls the 32x32 multiply chain instead of `l_80cc_muls_32_16x16` (absolute values, `l_mulu_32_16x16`, sign fix) |
| `mult-unsigned` | a 16-bit multiply calls `l_mult` (on the Z80 a signed wrapper of absolute values and a negate) instead of `l_mult_u` |

## IR optimiser (`ir_opt.c`)

| Name | Turning it off means |
| --- | --- |
| `arg-reorder` | keep call arguments in source order even when all are side-effect-free, so a control-flow argument spills the earlier ones |
| `const-fold` | no IR constant folding |
| `dce` | no dead-code elimination |
| `prune` | keep unreachable basic blocks |
| `aggregate-promote` | keep fixed-offset fields of non-escaping local structs in memory |
| `st2ld-wide-keep` | a load wider than 4 bytes is forwarded from an earlier store or load of the same address into a copy, which lives in a frame slot |
| `coalesce-copies` | keep `IR_MOV` copies that could be coalesced away |
| `copy-prop-global` | a copy of an unwritten parameter (`char c = param;`) is read through the copy in the other blocks too, so the copy keeps a frame slot |
| `narrow-byte` | keep a word value wide when every use fits a byte |
| `narrow-load` | a 32-bit or 16-bit load read only through a truncate fetches the whole object and truncates |
| `long-mask-byte` | a 32-bit AND with a byte constant stays a four-byte AND instead of a byte AND zero-extended |
| `shr-arith-mask` | an arithmetic right shift masked into a byte stays a word shift |
| `bitop-bytes` | an OR of two byte-valued operands keeps a word result |
| `iv-narrow` | no narrowing of an induction variable |
| `ivsr` | no induction-variable strength reduction (ADR 0008) |
| `ivsr-mul` | a loop counter times a loop-invariant value (`k * N`, counter stepping by one) calls the 16-bit multiply every trip instead of keeping a running sum `s += N` (software-multiply CPUs) |
| `ivsr-anyinit` | a counter whose start value has more than one def outside the loop (the declaration initialiser and the for-init) is still a basic IV: the preheader's last def is the start value, provided no other outside def is on a cycle with the header — an initialiser is not, a nested loop's counter update is (it can sit outside the header..latch span when the loop body is not contiguous). Such a counter only steps a pointer over a **frame** array, where rebuilding the address is dear, and only with a strict `iv < bound` exit test that LFTR can replace; over a constant address or a pointer parameter, or with a `<=` test, the index is recomputed instead (the extra pointer spills and costs bytes and ticks) |
| `ivsr-zx` | a `uint8_t` counter that counts up from a literal to a constant bound no longer steps a pointer through its zero-extended index; the exit test keeps the byte compare either way |
| `ivsr-suppress-ez80` | ez80 is left out of the IVSR redundant-pointer suppression (the walking pointer is kept) |
| `ivsr-ez80-byte` | on ez80 a byte-bounded counter with a scaled (non-byte) index still suppresses the walking pointer it makes redundant |
| `ivsr-recompute` | CSE merges the `<<1` of an index that `ivsr-suppress` kept for address recompute, so two array addresses share one scaled index |
| `lftr` | no linear-function test replacement |
| `loop-trips` | no constant trip count on loop headers, so the T-state estimator weights every loop the same |
| `smax0` | LFTR's `max(0,n)` clamp for a signed variable bound is built as a logical shift, a subtract and an AND, instead of one sign test over a zero load |
| `cmp-noovf` | a signed 16-bit compare whose operands are both within +-16383 keeps the overflow repair (`ld a,h; jp po; xor 0x80; rla`) instead of reading the sign of the difference with `add hl,hl` |
| `const-diamond` | `v = c ? K1 : K2` keeps both arms and the jump over the second, instead of loading one constant ahead of the test and overwriting it |
| `symidx-mem-late` | keep a displaced indexed-global load instead of folding the displacement into the symbol address |
| `reassoc` | no reassociation of word-resident expressions |
| `word-resident` | no word-residency proposals at all (gates `reassoc` and `reduce-coalesce` too) |
| `gbz80-countdown` | on gbz80 a reversed-loop counter is narrowed to a byte slot straight away instead of staying a word that can bid for BC |
| `long-push-mask-test` | `if (x & MASK)` on a long is pushed like any other long consumer; by default that shape is left unpushed, because the lowerer fuses the test with the branch and reads the byte from the value's frame slot |
| `shl-cxor` | `if (x & TOP) d = (x << 1) ^ K; else d = x << 1;` is not fused into one shift-and-conditional-xor op (`IR_SHL_CXOR`); the two arms stay |
| `shl-cxor-expr` | the same fusion is not applied to the expression forms of the step (`ir_opt_shl_cxor_expr`); also off with `shl-cxor` |
| `shl-cxor-inplace` | the fusion does not accept arms that already update `x` in place (shifted value and result both `x`) |
| `shl-inplace` | `t = s << k; s = t OP imm` is not rewritten as `s <<= k; s OP= imm` when `t` has no other use |

## IR builder (`ir_build.c`)

| Name | Turning it off means |
| --- | --- |
| `f32-rhs-last` | a pure, non-volatile RHS of a register-float `-=` or `/=` is built after the lvalue read |
| `acc-f2int-store` | a double stored to an integer of two bytes or less is converted to a long and then truncated, not converted straight to an int |
| `noreturn` | a call to a `[[noreturn]]` function no longer ends its block, so the code after it is kept and the call is followed by the usual cleanup |
| `fnptr-prepush` | an indirect call through a plain smallc, stdc or callee pointer builds all its arguments, then the target, and pushes the arguments at the call, so the target is parked while HL builds them; a signed `char` argument is zero-extended instead of sign-extended |
| `port-byte-store` | a store to an `__sfr` port keeps its widened value and goes through HL (`ld a,l` then the store) on every CPU, instead of loading the byte into A |
| `bool-mul` | a value known to be 0 or 1 times a constant `C` is built as the shift-and-add chain for `C`, not as `(-v) & C` |
| `div-range` | a division by a constant larger than any value the left side can have (`c / 300` on a char) calls the divide routine, instead of giving 0 (or the left side, for `%`) |
| `div-pow2-assign` | `x /= 8` and `x %= 8` that reach the IR builder call the divide routine instead of shifting or masking |
| `hint-width` | a destination hint narrower than the expression's result is used as its home, so a 16-bit local written by a 32-bit expression is relabelled as 4 bytes (a miscompile; for bisecting only) |
| `inline-opt-cost` | an inline candidate whose raw op count is over the limit is judged on that count, not re-costed on its optimised body (done only when the raw count is within four times the limit) |

## Allocation (`ir_alloc.c`)

| Name | Turning it off means |
| --- | --- |
| `idx2` | no spare index register (or VM1 h'l') home for a loop-invariant word |
| `idx3` | no second index-half home (IY) for a word (needs `c_idx3_residency`) |
| `exx` | no alternate-bank (BC') home for a loop-invariant word (needs `c_exx_residency`) |
| `bc-handoff` | a BC-packed temp may not take BC at the op where an existing BC tenant dies; it must wait for the tenant's whole range to end |
| `ld-a-fwd` | a second `ld a,(_sym)` is kept even when A still holds it across a test and a single-entry block |
| `l-call-flags` | a `call l_*` runtime helper is assumed to read the flags, as any asm-linkage call is |
| `gb-word-mem` | gbz80 word `++`/`--` and zero/constant word stores go through HL and DE instead of `inc (hl)`, `ld (hl+),a` and immediate stores |
| `dsub-bc` | An 8085 signed compare with one operand already in BC copies the RHS into BC (push/pop if BC is live) instead of subtracting BC where it is |
| `hl-const-reuse` | a constant loaded into HL while HL holds a known constant is reloaded in full, instead of being dropped, stepped (`inc hl`/`dec hl`) or loaded one byte |
| `tos-rmw` | a stack-top slot read and write keep their `push hl` / `pop de` pair around a body that cannot see the stack |
| `slot-bitop-de` | a 16-bit and/or/xor of two (ix+d) word slots is staged through DE and HL even when DE is dead after it |
| `mask-shl-a` | a masked byte doubled as `ld l,a; ld h,0; add hl,hl` is not doubled in A first, even when A and S/P/V/H are dead after it |
| `dead-slot-drop` | a value whose frame slot the render never touched keeps the slot (only a wholly dead frame is dropped) |
| `dead-slot-wide` | a four-byte value whose every definition is pushed or left in DEHL keeps its frame slot when the render never touches it |
| `dead-slot-guard` | a frame whose four-byte slots were dropped is kept even when the re-rendered function is larger |
| `small-frame-fast` | small frames use the default forms: two `push af` for a 4-byte frame (not `ld hl,-4; add hl,sp; ld sp,hl` on z180 or four `dec sp` on ez80/kc160/r800), and the ld-form teardown on kc160 and for 5-byte frames (not `pop af` / `inc sp`) |
| `dead-idx-home` | a word homed in IX/IY keeps its copy, and the function its save and restore, when every read was served by HL |
| `dead-ld-hl-const` | an `ld hl,N` whose HL is never read is kept |
| `dead-sp-addr` | an `ld hl,N; add hl,sp` whose HL and carry are both dead is kept |
| `sp-addr-ofs` | a constant step after `ld hl,N; add hl,sp` (`inc hl`, `dec hl`, `ld de,M; add hl,de`) is not folded into `N` |
| `frame-imm` | a constant stored to a byte or word of a local forms the address in HL instead of `ld (ix+d),n` |
| `lea-ofs-copy` | a constant added to a copy of a local's address is not folded into the address |
| `hl-mem-carry` | a global word loaded for a branch test is reloaded in the block the branch reaches, instead of being taken from HL |
| `addr-fold` | `ex de,hl; ld hl,_sym; add hl,de` stays as is instead of becoming `ld de,_sym; add hl,de` where DE is dead after the add (not on VM1 or Rabbit) |
| `gb-store-a` | gbz80 HL-to-slot word stores go through DE (`ld de,hl; …; ld (hl),e; inc hl; ld (hl),d`) instead of A (`ld a,l; ld d,h; …; ld (hl+),a; ld (hl),d`) where A and E are dead |
| `gb-small-frame` | gbz80 frames of 1 or 2 bytes open with `add sp,-N` and close with `add sp,N` instead of `dec sp` / `push af` and `inc sp` / `pop bc` |
| `fp-de-store` | fp-mode word store from DE goes through `ld hl,N; add hl,sp` instead of two `ld (ix+d),r` |
| `dead-ex-de-hl` | an `ex de,hl` after which neither HL nor DE is read is kept |
| `ex-swap-dead` | the DE liveness walks count an `ex de,hl` whose next line replaces HL as a read of DE, not a write |
| `ex-pair-hl` | `ex de,hl; <rebuild HL>; ex de,hl` keeps its first swap when HL is replaced right after |
| `dead-ld-hl-a` | an `ld h,a; ld l,a` pair whose HL is rewritten before it is read is kept |
| `st-pop-de` | a word store through a pointer in HL pops a stack-parked value through HL (and reloads the pointer) instead of `pop de` |
| `cond-value` | `a && b` and `a || b` used as a value build each leg as a stored boolean instead of branching straight to a 0/1 join |
| `late-join` | the join block of an if/else or a value ternary is created before its arms, so a nested conditional's blocks lay out after it and a value cannot be carried in A across the join |
| `side-exit-carry` | a block with a conditional side exit hands its successors the register beliefs it holds at the end, even where an earlier exit held something else |
| `shl-copy-de` | a word `t = x << n; t + x` (and `t - x`) spills x and reloads it instead of copying it to DE |
| `mult-factor` | a word multiply by 2^a+2^b or 2^a-2^b stays `(v<<a) +- (v<<b)` instead of `((v<<(a-b)) +- v) << b` |
| `word-mem-rhs` | a word `a + g` or `a - g` on a single-use global load loads it first instead of reading it with `ld de,(g)` at the add |
| `word-mem-defer` | the global load for `a + g` must be the op just before the add |
| `step-cmp` | `x++ == K` keeps the old value of x and compares it, instead of comparing the stepped value with K+1 |
| `cmp-minus1` | a word compared with -1 loads the constant and subtracts it |
| `arg-pop-hl` | the first stack argument is read with `ld hl,2; add hl,sp; …` instead of pop/pop/push/push |
| `const-local` | a byte local assigned one constant keeps its byte slot, widened at each read |
| `prop-over-call` | a call forgets every propagated local constant, not only those whose address escaped |
| `byte-const-smallc` | a constant byte passed only to stacked smallc calls keeps a frame slot and is loaded through A |
| `stack-spill-base` | an array-element address is parked on the stack around the byte truncation of the value stored through it |
| `sub-as-add` | a word minus a constant is subtracted, not added as the negated constant |
| `sub-neg` | a byte subtract whose subtrahend is in A and dead spills it and reloads the minuend instead of negating A and adding |
| `rsub-byte` | a constant minus a byte whose result is truncated to a byte is computed in 16 bits (`ld hl,K; sbc hl,de`) instead of in A |
| `ret-cc-bc` | a conditional `ret` is a reader of BC, so a park before it is kept |
| `long-add-carry` | a long add of a constant that fits 16 bits (or a small negative) goes through `ex de,hl; ld bc,0; adc hl,bc; ex de,hl` instead of a skipped `inc de` or `dec de` |
| `slot-park-de` | a word stored to a frame slot and reloaded with D and E untouched in between goes through the slot instead of DE (frame-pointer mode, Z80 family) |
| `long-cmp-ixd` | a long ordered compare in frame-pointer mode stages both operands through the stack instead of comparing against the right-hand slot a byte at a time |
| `add-hl-de` | a word add with one operand in HL and the other in DE goes through BC when one of them also has a copy there |
| `printf-puts` | a literal-only `printf` statement stays a `printf` call: no `puts` rewrite and no merging of adjacent ones |
| `printf-puts-scan` | a literal-only `printf` becomes `puts` even in a file that also calls `printf` with arguments (which pays for `puts` on top of `printf`) |
| `callbc` | a call's word result never takes a BC home straight from the call, and a sign-fill arithmetic shift right still ends a BC pack span |
| `byte-resident` | no byte homes (C slotless, E slot-backed) |
| `word-resident` | no word (DE) home proposals |
| `de-home` | no general DE home for a loop-carried word |
| `deref-width` | a word dereference through BC/DE is priced as a byte `ld a,(bc)` rather than as a base read into HL |
| `de-rearb` | a word DE-home pick the render rejects is reverted to the allocator's snapshot only; the function is not lowered again without a DE-class home |
| `rearb-ticks` | the render without the rejected DE home is kept only when it is smaller, not also when its estimated T-states are much lower and it is not much larger |
| `idx2-reuse` | the idx2 slot is a single whole-function owner instead of reusing it across non-overlapping live ranges |
| `idx2-param-late` | with `--opt-code-speed`, a parameter first read after a loop it never touches no longer keeps the idx2 home from entry (a parameter is loaded in the prologue, so it must be the first occupant), which shut out a value the loop reads every trip. The parameter's later reads then reload it from its slot: optshape `frame-array` -10.8% ticks for +29 bytes. Off by default and under `--opt-code-size` |
| `reject-resolve` | rejecting a word DE-home pick restores the pre-pick plan without re-checking its register overlaps, so a parameter homed in BC from entry and a loop counter homed in BC both stay resident and a store reads the pointer from the counter's BC (kc160 `idx2paramlate`) |
| `st-imm-hl-carry` | a pointer computed by one op and used as the base of the very next constant store (`dst[k] = 0`) gets a frame slot or a BC home instead of riding HL into the store, and so can take BC from a loop-invariant value (optshape `stride-store` -13% ticks) |
| `udiv-const` | with `--opt-code-speed`, a 16-bit `x / K` or `x % K` for K = 3, 7 or 10, unsigned or signed, calls the library routine `l_divu_by_K` / `l_divs_by_K` instead of the generic divide helper: shift-add sequences in HL, DE and A (BC preserved), about 2.5 times faster (a Rabbit uses one `mul` for 10). One 3-byte call a site, plus the routine (about 65 bytes) once if used. Off by default, under `--opt-code-size`, and on kc160 (its helper is the `div` instruction), 808x and gbz80. This switch turns the call off even with `--opt-code-speed` |
| `tail-forward` | a call in tail position whose arguments are the function's own trailing parameters, in order and never written or address-taken, jumps to the target after the normal frame teardown instead of re-pushing the arguments, calling and returning (`return memcpy(d, s, n)` from a function taking `(d, s, n)` is 3 bytes: `jp memcpy`). Smallc caller-pops convention only, direct non-variadic targets; not for callee-pops, fastcall, sdcc, banked, interrupt, critical or `-debug` functions |
| `idx2-call-ez80` | on ez80 in sp mode a value is not given an index home across calls |
| `idx2-fp-calls` | in fp mode a function with calls gets no index home for a dereference-base parameter |
| `idx2-fnptr` | a plain smallc-ABI function-pointer call blocks the index-register home (the pre-relaxation rule); fastcall/sc1 dispatch and far calls always block it |
| `idx-long` | a function holding a 32-bit value, or a BC-staged offset add, gets no index-register home at all |
| `idxhalf-accum` | a loop-carried byte accumulator (first def in the entry block, updated in the loop) gets no index-half home; only single-def bytes and counters do (sp mode, z80/z80n/ez80/r800) |
| `cd-counter-ehome` | a reversed-loop counter that won no register is not given E (the low byte of DE) as a byte home where nothing else in the loop uses DE |
| `yield-total` | a compared counter yields BC to a deref base for the index register even when the two homes are worth less together |
| `ez80-hl-ihl` | on ez80 a word read through HL is the byte pair through A, not `ld hl,(hl)` |
| `ez80-long-ihl` | an ez80 four-byte load through HL reads the high word with the byte walk instead of `ld hl,(hl)` |
| `ez80-word-st` | an ez80 word or long stored through HL is two single-byte stores with `inc hl` between them, not `ld (hl),rr` |
| `ez80-shl-copy-de` | an ez80 sp-mode word shift that feeds an add or subtract of the original reloads it from its slot instead of copying it to DE |
| `de-keep-hl` | a DE load that must keep HL saves it with `push hl`/`pop hl` even from an index home or an `(ix+d)` slot |
| `iy-lone-temp` | in frame-pointer mode, an IY pack whose only tenant is one one-use temp computed from single-definition values is kept (push hl;pop iy and push iy;pop hl) instead of parking the temp on the stack |
| `byte-bc-home` | on the Z80 family (not 8080/8085/gbz80/Rabbit/eZ80), a byte may be homed in B and C across blocks, two at once, in functions without calls; off restores the single-block C home |
| `shr-byte-src` | on the CB-shift CPUs, a word-wide constant logical `>>` whose source fits a byte shifts the low byte alone (`srl l`, or rotate and mask) instead of the 16-bit `srl h; rra` chain |
| `shift-djnz` | a variable-count byte shift whose counter is B uses `djnz` (top-tested) instead of `dec b; jr nz`; with `--opt-code-size` every variable byte shift loop is tested at the bottom, which saves a byte or two and costs a taken jump on entry |
| `pack-be32` | a big-endian four-byte read assembled by shifts and ORs (`p[0]<<24 \| p[1]<<16 \| p[2]<<8 \| p[3]`) is a four-byte load plus a byte reverse, as the two-byte form already is, instead of four byte loads, shifts and a four-byte OR walk |
| `pack-regs` | a shift-and-OR of zero-extended bytes or words held in variables (`((u32)a<<24)\|((u32)b<<16)\|((u32)c<<8)\|d`, `((u16)x<<8)\|y`, `((u32)hi<<16)\|lo`) is built in registers by the PACK8 and JOIN16 operations, not as full-width terms merged through memory |
| `pack-b2h` | a byte shifted left by 8 in a word (`(int)b<<8`, already one byte-to-high-half operation) counts as a lane of the register pack |
| `byte-direct-l` | a frame byte that is read once and widened to a word is loaded straight into L (or E), not through A |
| `byte-direct-st` | a frame byte stored through a pointer is loaded straight into E, not through A |
| `sdiv-bias` | the rounding bias of a signed word division by 2, 4, 8 or 16 (`x + ((x >> 15) & mask)`) is added only when x is negative, by a test and one or a few `inc hl`, not built through A |
| `cse-imm` | two single-definition constants of the same width and value are not treated as one operand by CSE, so `K >> n` written twice is computed twice |
| `licm-min-size` | under `--opt-code-size`, loop-invariant expressions of fewer than 6 nodes are left in place instead of hoisted into a temporary (AST layer) |
| `licm-store-addr` | the address inside a store target (`s[i][j] ^= x`) is not hoisted out of a loop it does not change in, only the right-hand side is |
| `licm-store-addr-trips` | a store target's address is hoisted out of a counted loop that provably runs at most two trips, where the setup and the frame slot cost as much as the recompute |
| `pack-chain` | an accumulate-and-shift chain on one variable (`r=a; r=(r<<8)\|b; r=(r<<8)\|c; r=(r<<8)\|d`) is split into separate values and redistributed into the flat shift-and-OR form, so the register packs above apply to it |
| `pack8-direct` | a byte pair packed into a word is read straight from its frame slots into the two register halves (IX slots in fp mode, one walked slot address in sp mode), without zero-extension |
| `tos-de-keep-hl` | a word slot at the top of the stack is loaded into DE with `pop de; push de` while HL is kept, instead of saving HL around a slot-address read |
| `bitop-promote` | an AND/OR/XOR of two bytes that is widened to a wider int is no longer sign-extended when its operands cannot be negative (`(long)(a\|b)` of unsigned bytes gave 0xffffffff); mixed-signedness OR/XOR promotes both operands first |
| `bit-hi0` | a word AND/OR/XOR whose second operand fits a byte skips the high-byte half of the sequence (the operands are swapped to put the byte one second; not on Rabbit, and no swap on ez80 in sp mode) |
| `shl8-byte-src` | a word `<< 8` or more of a value not yet in a register pair reads only its low byte (`ld h,a; ld l,0`), not the whole word and a dead `ld h,0`; not on Rabbit or kc160, which load the word natively |
| `asr-nonneg` | a signed `>>` of a value that fits a byte is treated as the logical shift, so the byte routes can narrow it (`0x80 >> n`) |
| `and-byte-shr` | a word AND with a byte-fitting operand narrows its other operand when a right shift produced it, and the AND itself narrows to a byte |
| `and-byte-imm` | a word AND with an immediate mask inside one byte (`v & 1`) narrows to a byte when at most one word-value read (ADD/SUB operand, SHL/SHR value, widening MOV) would have to re-widen it; a spilled temp is stored as a byte instead of staging the word through DE, while an index read several times keeps its word home (widthbench) |
| `home-swap` | two placed homes are never exchanged even when the swap wins |
| `stack-spill-multi` | a word read more than once, or nested inside another parked word, stays in a frame slot instead of being parked on the data stack and read back with pop/push |
| `stack-spill-reuse` | a parked word that has later readers is not read back from the stack while a register still holds it |
| `byte-park` | a byte stored to its frame slot and read back once by a byte ALU op keeps the slot instead of riding the data stack (`push af` .. `pop hl; and h`) |
| `byte-park-call` | a byte that is live across a call, or whose one read is a widening, copy, store, return or compare with a constant, keeps its frame slot instead of being parked (`push hl; call f; pop hl`) |
| `byte-park-fp` | with an IX frame a byte is not parked on the stack and keeps its `(ix+d)` slot |
| `byte-park-ticks` | without `--opt-code-size`, bytes stay parked when the function got smaller even if its tick estimate went up |
| `idx-add-keep-de` | an add of a register operand into an index-register home forgets that DE still holds the operand |
| `arg-widen` | a byte argument to a stack slot is no longer zero-extended where it is produced, so one byte argument sends the whole call back to the slot path |
| `arg-hi-dc` | a byte pushed for a char parameter is zero-extended even though the callee never reads the high byte |
| `push-idx-keep` | a pre-pushed call argument is treated as clobbering IX and IY, so an index-register home does not survive it |
| `slot0-weight` | the value given frame offset 0 is chosen by static access count, not loop-weighted, and may be a register-resident value |
| `size-gintsp` | under `--opt-code-size` a word slot at sp+1..8 is read with the inline address walk, not `call l_gint<N>sp` |
| `size-slot-order` | under `--opt-code-size` frame slots keep their first-fit order instead of the most-accessed words at the top |
| `arg-hoist` | a byte argument that needs computing is no longer built before a trivial argument pushed ahead of it, so its operands can sit under the pushes |
| `mov-same-idx` | a word copy between two vregs homed in the same IX/IY register is emitted as `push iy; pop hl; push hl; pop iy` instead of nothing |
| `tight-homes` | home intervals stay whole-function instead of narrowing to the live range (stage 1 of the ranging arc, ADR 0027) |
| `prepush-straddle` | a value written inside a pre-pushed argument group and read after its call keeps a BC, B or C home (the restore after the call overwrites it) |
| `byte-remat-arith` | a single-use global byte feeding a byte add or subtract is loaded and spilled to a slot instead of read at the operation |
| `byte-remat-conv` | a single-use global byte feeding a zero- or sign-extend is loaded and spilled to a slot instead of read at the extend |
| `remat` | no rematerialisation of constants and symbol addresses |
| `bc-ranged-long` | where no index home is on offer (8080, Rabbit, kc160, or IX in use) the general BC picker no longer runs for candidates whose live range the long ops avoid |
| `hcall-const-hl` | a two-register helper call no longer takes its first argument from HL with the constant second argument rematerialised (`ld de,K`), so the constant is held in a register instead |
| `fc1-const-hl` | a direct `__z88dk_fastcall(1)` call with nothing pushed no longer takes its argument through HL with the constant rematerialised; the constant keeps its own home |
| `slot0-adjacent` | the call result is no longer moved off frame-slot offset 0 to make room for the pointer (not applied on ez80 in any case) |

## Lowering (`ir_lower*.c`)

| Name | Turning it off means |
| --- | --- |
| `wide-mem-store` | a four-byte result stored to a global by the next operation, and read again later in the block, keeps a frame-slot copy instead of being read back from the global |
| `f32-prepush-groups` | a float result is not pushed when produced if a call's argument group opens and closes before its helper (the result is stored in a frame slot instead) |
| `f32-prepush-pop` | a helper result is not pushed when produced if the helper itself takes the previously pushed operand off the stack (the result is stored in a frame slot instead) |
| `retry-ir-restore` | a re-render of a function starts from the operand order the previous render left, not the order before the first render |
| `frameless-reset` | a function's early passes see the previous function's frameless state, as if it were their own |
| `wide-mem` | a double (and a float, long or fixed-point value read as the register operand of a helper, a call or push argument, a store, a move or a return) read once from a global is loaded at its definition and kept in a frame slot, not read in place where it is used |
| `acc-phi` | a wide value that every predecessor of a join block leaves in the accumulator is stored by each and reloaded at the join |
| `rabbit-hl-ind` | Rabbit does not read a word at HL plus a signed byte with one `ld hl,(hl+d)` |
| `ix-indirect` | an sp-mode function with any indirect call saves IX, even when the call does not dispatch through it |
| `jp-next` | keep an unconditional `jp` that jumps to the label directly below it |
| `ss-evidence` | lazy spill keeps a spill store unless a hook proved every later use cache-served, instead of keeping it only for the slot reads the render emitted |
| `ss-keep-hl` | lazy spill does not consider the stores of word call results (and other commits that keep the value in HL), so a dead one stays |
| `ss-byte` | lazy spill leaves byte values out, so a dead byte store to a frame slot stays |
| `gb-hl-to-de` | gbz80 moves a word from HL to DE with the synthesised `ex de,hl` even when DE holds nothing to keep, instead of `ld d,h; ld e,l` |
| `ldsi-addr` | 8085 slot addresses use `ld hl,N; add hl,sp` instead of the LDSI form |
| `ldhi-addr` | 8085 pointer-plus-constant uses `ld de,N; add hl,de` instead of the LDHI form |
| `de-call-asm` | an asm-linkage call (no `_` prefix), `call l_jphl`, `l_case` and `l_setjmp` are taken to read DE, as before the emitter's per-call record covered them |
| `ds-fp-store` | a word stored straight to an `(ix+d)` slot by a producer is counted as a slot read, so dead-store never drops it |
| `home-exit-de` | a DE word home read after its loop is flushed to its slot at the exit block and reloaded, instead of staying in DE (and, when the exit only returns, never flushed) |
| `sp-flip` | a framed function is never re-lowered against SP (fp mode only) |
| `sp-flip-size` | under `--opt-code-size` a framed function is flipped to SP only within the cheap IX-access budget, never because the SP form is smaller |
| `sp-flip-ticks` | in an ordinary build a framed function is flipped to SP only within the cheap IX-access budget, never because the SP form has fewer estimated T-states (the Z80, Z80N, Z180, eZ80, KC160, Rabbit and R800) |
| `home-rearb` | after a demotion the freed register is not offered to the next candidate |
| `home-exit-dead` | flush a DE home at a loop exit even when it is dead there |
| `remat-lea-ez80fp` | on ez80 in fp mode a frame-slot address gets a slot instead of being rematerialised |
| `remat-lea-call` | a frame-slot address in a function that makes a call gets a slot instead of being rematerialised |
| `lea-call-args` | any call in a function makes every frame address count as needed, even when all its uses fold to `(ix+d)` |
| `shr-narrow-dehl` | a truncated long `>>` whose source is already in DEHL moves every byte down and clears the high word, not just the kept bytes |
| `bc-call-meta` | use only the older C-symbol heuristic for dead BC parks at calls, not the direct call's preserve metadata |
| `bswap-fuse` | a four-byte load through HL followed by its byte reverse is a load and a separate six-instruction reverse, not one read in reverse order |
| `bswap-bc` | a four-byte byte reverse is the six-instruction swap through A in DE:HL, not four moves that leave the result in DE:BC |
| `bswap-fold` | a byte reverse of a byte reverse is two operations, not a copy |
| `shift-product-fold` | `((unsigned long)x << a) >> b` is one shift of `x`; a truncation sees through a covering mask and a right shift of a zero-extension |
| `mul-const-shift` | a 16x16->32 multiply (`l_mulu_32_16x16`, or `l_long_mult` on the 8080 family and gbz80) by a constant is a shift; where the multiply is software, `2^p+1` is a shift and an add, and so is `2^p+1` times a power of two shifted straight back down |
| `inline-const-mul` | a static function that multiplies its parameters is inlined at a call that passes a constant there, though it is too big to inline everywhere |
| `auto-fastcall` | a static function with one parameter, every reference to it a later call, is given `__z88dk_fastcall` (argument in HL / DEHL) |
| `auto-fastcall1` | with `IR_AUTO_FASTCALL1=1` set, a two-parameter static function is given `__z88dk_fastcall(1)` (opt-in: a net loss today, ADR 0155) |
| `fastcall1-direct` | a `__z88dk_fastcall(1)` call whose two word arguments need nothing pushed loads DE/HL through the stack instead of as binop operands |
| `tos-rmw-bc` | an in-place word add/subtract on the top-of-stack slot stages a BC-held operand through DE instead of `add/sbc hl,bc` |
| `fastcall-slot-drop` | a register argument in a register home keeps its frame slot even when the render never reads it |
| `fastcall-frameless` | a fastcall function is never frameless and always sets up IX in fp mode, even when its argument has no slot |
| `sp-flip-growth` | an SP form that is estimated faster is taken however much larger it is, instead of only when it costs at most 64 bytes for each 1 % of the function's estimated time it saves (`--opt-code-speed` ignores the limit) |
| `sp-flip-fastcall` | a fastcall function is not tried in the sp rendering |
| `fastcall1-fast` | a `__z88dk_fastcall(1)` entry always stashes HL in BC and places both arguments through DE, even when each could take one push or one move |
| `fastcall1-keep` | after the `__z88dk_fastcall(1)` fast entry the lowerer forgets that a pushed argument is still in DE/HL |
| `fastcall1-noslot` | a pushed `__z88dk_fastcall(1)` argument whose slot is never read keeps the slot and the push |
| `rearb-ticks-guard` | the DE re-arbitration takes a 3 %-smaller vetoed render even when its tick estimate is much higher |
| `fastcall1-push` | a `__z88dk_fastcall(1)` call whose second argument needs computing keeps the first in a register or slot while the second is built, instead of pushing it and popping it into DE |
| `pop-teardown-6` | a 5- or 6-byte frame is reclaimed with `ld hl,N; add hl,sp; ld sp,hl` (and `ex de,hl` around it) instead of `pop af`/`inc sp` |
| `rearb-margin` | the DE re-arbitration needs the vetoed render's tick estimate to be 8 % lower, instead of no higher, to take it |
| `rt-pushpop` | the render tick estimate counts an adjacent `push R; pop R` pair, which copt deletes |
| `bb-order` | blocks keep the builder's id order, so a block whose forward predecessor has a higher id is lowered before it and starts without the HL/BC/DE beliefs it could have carried |
| `bb-order-pick` | the renumbered block order is kept without a second render and the estimate comparison |
| `fastcall1-swap` | a `__z88dk_fastcall(1)` call whose second argument is in BC or a constant still pushes the first and pops it into DE, instead of `ex de,hl` |
| `fastcall1-backout` | an automatically applied `__z88dk_fastcall(1)` is kept even when the callee would keep both arguments in its frame and the stack form renders no slower |
| `fastcall1-slotted` | a `__z88dk_fastcall(1)` argument with a register home that also keeps a slot sends the entry to the general placement instead of a push and one move |
| `apf-ticks` | in fp mode a fastcall function whose frame is only its pushed arguments always drops IX, however much slower the sp-relative accesses are |
| `cond-inc` | `n += (a && b)` builds the 0 or 1 and adds it, instead of incrementing n on the true path |
| `strlen-fold` | strlen of a string literal is a call, not a constant |
| `fabs-inline` | fabs and fabsf16 of a 32-bit IEEE, 32-bit MBF, 64-bit MBF or float16 value are a library call, not a sign bit clear |
| `fabs-fa-clear` | fabs of a 64-bit MBF value calls the library routine, not a sign bit clear in the accumulator (--opt-code-size also calls) |
| `shift-const-bsxa` | z80n shift of a constant by a variable count loads the constant and count via HL and DE, then swaps, instead of loading the constant straight into DE |
| `switch-unreachable` | a switch case or default that is __builtin_unreachable still gets its compare |
| `size-glong` | with `--opt-code-size`, a four-byte load through HL is `call l_glong`, not the inline byte sequence |
| `size-slot-long` | with `--opt-code-size`, a four-byte frame-slot load or store (sp-relative) is `ld hl,N; call l_80cc_load32` / `l_80cc_store32`, not the inline address setup and byte walk; on the 8085 it also replaces the LDSI + LHLX form (11 bytes against 6) |
| `ldhi-offset` | 8085: a pointer-field offset of 4..255 is added with `ld de,hl+n; ex de,hl` (3 bytes, 14 T), not `ld rr,n; add hl,rr` |
| `pure-call` | a call in statement position to a function with no effect but its result is not made; its arguments are still evaluated (ADR 0145) |
| `pure-sef` | a call to a pure function counts as having no side effects when its arguments have none, so a call under a constant zero multiplier or mask (`0 * f(x)`, `0 & f(x)`) is dropped |
| `pure-attr` | a function marked `pure`, `const`, `[[reproducible]]` or `[[unsequenced]]` is taken as having no effect but its result, wherever its body is; the libc headers mark the read-only functions this way (ADR 0173) |
| `pure-local-stores` | a function that writes its own local arrays through pointers that do not leave it can still be pure (ADR 0174) |
| `licm-call` | a call to a pure function whose arguments do not change in a loop that has no store or impure call, and that is made on every path out of the loop (or on every trip, once the test of a loop that tests at the top has passed, when it is made behind a copy of that test), is made once before the loop; the callee reads only memory nothing else changes meanwhile, so a flag polled through a function must be `volatile` (ADR 0171) |
| `countdown` | a loop index read only by its exit test, starting at 0 and stepping by 1, counts a copy of the bound down to zero (ADR 0145) |
| `dead-loop` | a loop that computes nothing and whose values are dead is removed, including delay loops over locals (ADR 0145) |
| `loop-blockop` | a constant-count byte copy or fill loop (`for (i = 0; i < N; i++) d[i] = s[i];`) becomes `IR_MEMCPY` / `IR_MEMSET` (ADR 0190) |
| `lftr-pick` | a function whose loop test was turned into an end-pointer compare is also lowered without that, and the cheaper by estimate is kept: an end pointer that gets no register can cost more than counting down (ADR 0191) |
| `tos-swap` | `t = b; b = a` with `b` the word at the top of the stack is `pop` and `push` (ADR 0145) |
| `tos-pair` | `t = b; b = a; a += t` on the top two stack words is `pop hl; pop de; push hl; add hl,de; push hl`; off with `tos-swap` too (ADR 0145) |
| `tos-bound-cmp` | a `ptr < end` loop test whose `end` is the top word of the stack reads it with `pop hl; push hl` and subtracts through HL, not through an address walk: 12 T and 3 bytes less per iteration |
| `hl-pin` | a `ptr < end` loop whose bound is spilled and which nothing else writes HL in loads the bound into HL once, in the preheader, and tests with `sub l / sbc a,h`; a write to HL found while lowering, or an unused pin, re-lowers the function without it (ADR 0146) |
| `hlpin-reset` | a violation found in one render attempt vetoes `hl-pin` for the rest of the function; the other retries (dead store, dead frame, home demote) no longer clear the veto |
| `div-byte-const` | unsigned 16-bit `/` and `%` by a constant 2..255 call `l_divu_16_16x8` (HL = dividend, E = divisor) instead of `l_div_u`, skipping its zero test and width dispatch; not on 8080/8085/vm1/gbz80 (no such helper) or kc160 (its helper has an 8-bit quotient) (and the compound `/=` and `%=`, which used to call `l_div_u`) |
| `long-shift-inline` | plain 8080, speed mode: inside a loop, a constant long shift whose residual is 1..3 (left) or 1..2 (right) bits is done through A instead of calling `l_lsl_dehl` / `l_lsr_dehl`; outside loops it stays a call, since one-off shifts cost more bytes than they save (md5) (the 8085 already had its own `rl de` form) |
| `inline-single-addr` | a `static` function called once is inlined whatever its size when the call passes the address of a global (`&g`, or a global array) for a pointer parameter the body uses at least 6 times and never moves (ADR 0149); every other large single-call function keeps the cost-12 limit |
| `cd-counter-idxhalf` | a reversed-loop counter that did not win a register is narrowed to a byte before the index-half pass, so IXL/IXH/IYL/IYH can hold it (sp mode, z80/z80n/ez80/r800; ADR 0150) |
| `idxhalf-step` | a byte in an index half steps in place with `inc`/`dec iyl` (and leaves Z set) instead of load, step and store through A (ADR 0150) |
| `bc-home-zero` | a word the lowerer believes BC holds is zero-tested with `ld a,b; or c`, not through HL |
| `bc-home-cmpk` | a word the lowerer believes BC holds, compared with a byte constant for a branch, goes through HL (`ld hl,bc; ld a,l; sub K; or h`) instead of `ld a,c; sub K; or b` |
| `de-clean-ne0` | the DE-home proof accepts a branch-fused `counter != 0` test on a BC counter (what `countdown` leaves) as DE-clean |
| `de-clean-slotpark` | the DE-home proof accepts `t = b` (a frame word read into a stack transient) as DE-clean |
| `de-clean-homeslot` | the DE-home proof accepts `b = a` (the word DE home stored to a frame word) as DE-clean, and `gen_mov` stores DE straight to the slot through HL |
| `call-sp-cleanup` | use `pop bc` chains instead of HL-based stack cleanup when the result does not occupy HL |
| `bc-save-arg` | BC is saved around a call even when its only tenant is that call's own argument or result |
| `acc-drop-wide` | a wide (float / long long) result is stored to its slot even when the next op reads it from the accumulator and it dies there (only the binop/compare push case drops it), and a wide call argument is always reloaded from its slot |
| `acc-int-literal` | an integer literal used as a 5/6/8-byte double operand or cast to one is converted at run time instead of becoming a double constant |
| `clrlsb` | a long or long long `x & (x - 1)` is a decrement and an AND, not `l_long_clrlsb` / `l_i64_clrlsb` |
| `i64-unit-step` | a long long add or subtract of 1 or -1 loads the constant and calls `l_i64_add`/`l_i64_sub`, not `l_i64_inc`/`l_i64_dec` |
| `acc-pool-operand` | a pool constant operand of a 5/6/8-byte double add/sub/mul/div is loaded into a vreg (and its slot) instead of being read by address |
| `acc-drop-slot` | a double / long long whose every store is dropped still gets a frame slot |
| `acc-mirror` | a compare or long long subtract whose right operand is in the accumulator and left is not reloads the right operand instead of calling the mirrored helper |
| `acc-prepush` | the operand a double / long long binop or compare pushes is stored at its def and reloaded at the op, instead of being pushed when computed (sccz80 order) |
| `acc-prepush-call` | a long long / double operand pushed at its def is no longer kept on the stack across a call whose arguments are pushed and popped in between (`n * fact(n - 1)`); it is stored to a slot and reloaded, as before |
| `acc-late-push` | an int widened to a long long / double that the next div, mod or compare takes in the accumulator is widened first and stored to its slot, then reloaded after the other operand is loaded and pushed, instead of widened after that push |
| `acc-inline-widen-push` | a zero-extended 16 or 32-bit int that its long long consumer pushes at once is built in the accumulator (`l_i64_uint2i64` / `l_i64_ulong2i64`) and copied to the stack by `l_i64_push`, instead of being pushed as four words with the high ones zero |
| `acc-i64-loadpush` | a long long operand that is pushed from its frame slot (a call argument, or the pushed side of a binop or compare) is loaded into the accumulator by `l_i64_load` and copied to the stack by `l_i64_push`, instead of pushed straight from memory by `l_80cc_i64_loadpush` |
| `acc-i64-x` | a long long multiply, divide or modulo whose left operand was not pushed at its definition loads it into `__i64_extra` (`l_80cc_i64_loadx`) and calls the `_x` entry (`l_80cc_i64_div_x`, ...), instead of pushing it for `l_i64_div`, which copies it back off the stack. The 8080-class multiply has no `_x` entry |
| `acc-prepush-x` | the left operand of a long long multiply, divide or modulo that is produced before its right operand is copied into `__i64_extra` (`l_80cc_i64_savex`, or written there directly for a zero-extended int) instead of pushed, when no call or other multiply, divide or modulo lies between |
| `acc-commute-widen` | a commutative long long op (add, and, or, xor, multiply) whose zero-extended `unsigned`/`unsigned long` operand is built before a call that produces the other operand is reordered so the widen follows the call: the call result stays in the accumulator and the widened value goes to the stack or `__i64_extra`, with no call in between |
| `acc-conv-hl` | a word converted from the float accumulator is always stored, and a value whose next op converts it to double is stored though the conversion reads it from HL |
| `reg-int-literal` | an integer literal used as a 4-byte / 2-byte float operand or cast to one is converted at run time (l_f32_sint2f) instead of becoming a float constant |
| `hcall-commit` | a word result of a helper call is always stored to its slot (not dead-aware) |
| `remat-imm32` | a 4-byte constant read only as helper-call arguments keeps its def and slot instead of being rebuilt at each read |
| `f32-prepush` | a 4-byte value whose only use is a later helper's stacked argument is pushed at its def only in the narrow Lever A case (sp mode, nothing between), not across balanced calls or in fp mode |
| `cmp-byte` | an unsigned `<`, `<=`, `>`, `>=` of two byte values is widened to 16 bits and compared with `sbc hl,de` instead of `ld a,x; cp y` |
| `cmp-k-signed` | (not on the 8085) a signed word compare against a constant is not done byte-wise through A (`sub K_lo; ld a,hi; rla; ccf; rra; sbc a,K_hi^0x80`), so it goes through `sbc hl,de` and the overflow correction |
| `cmp-unsign-dec` | a down-counting loop variable with a guarded decrement does not count as non-negative, so its compares keep the signed sign correction |
| `f32-prepush-nostash` | a 4-byte operand pushed at its definition for a helper call copies its low half to BC before pushing, instead of pushing HL |
| `hcall-arg-nostash` | a 4-byte result read only as the register operand of the helper call after it copies its low half to BC first |
| `f32-hcall-reg` | a 4-byte result whose helper's other operand is already staged is kept in DEHL for the helper's register operand |
| `long-mem-rhs` | a long ADD/SUB/AND/OR/XOR whose operand is a global read once by the load just before it reads that global in place instead of loading and parking it |
| `long-rmw-walk` | on 8080-family and gbz80, a long `g op= h` on two globals whose result feeds only the store back to g walks both a byte at a time through A instead of loading, combining and storing |
| `bc-save-group` | the BC save at a pre-pushed call's first argument considers the rest of the block, not just the call it belongs to |
| `add-k-reg` | a constant added to a word held in BC or DE is staged through `ld hl,bc; ld de,K; add hl,de` instead of `ld hl,K; add hl,bc` |
| `cmp-k-load` | a word compare against a constant whose operand is not in a register or an index slot is staged through `ld de,K; and a; sbc hl,de` instead of loading it to HL and subtracting the immediate bytes through A |
| `iv-narrow-unsigned` | a loop counter narrowed to a byte is still compared as a signed byte (`xor 0x80; cp K^0x80`) rather than with an unsigned `cp K` |
| `frame-byte-trunc` | a width-2 value truncated to one byte materialises the whole word through HL first instead of reading the one byte directly |
| `byte-half-direct` | a byte taken from a word held in BC or DE copies the whole word to HL first instead of reading `c`/`b`/`e`/`d` |
| `ret-thread-pair` | an unconditional `jp` to a bare `ret` right after a conditional `jp` stays a `jp`, even when the conditional's target is not the next label |
| `st-byte-nostash` | a byte store through a base already in HL copies the byte to E first, instead of storing from A |
| `rotl-bitop` | a bitwise op with a constant between two 16-bit byte swaps keeps both swaps, instead of applying the swapped constant without them |
| `rmw-narrow` | a word read-modify-write that changes one byte (`*p \|= 0x100`) loads and stores both bytes |
| `cf-late` | constant folding is not repeated after byte narrowing, so a narrowed constant stays a truncation held in a register or slot |
| `cf-st-sym` | a constant byte stored to a global symbol stays in a register instead of being an immediate store |
| `bswap-store` | a 16-bit byte swap feeding a word store is swapped in registers, instead of storing the bytes in reverse order |
| `slot-long-ldir` | a long stored from a frame slot to a pointer is four `ld a,(hl) / ld (de),a` pairs, not a block copy |
| `bswap-load` | a word loaded through a pointer and then byte-swapped is swapped in registers, instead of loaded with its bytes in reverse order |
| `barrel-load-de` | a z80n constant shift loads its value into HL and swaps it to DE, instead of loading DE directly |
| `barrel-push` | a z80n shift result pushed as the next call argument is swapped into HL first, instead of pushed from DE |
| `alloc-barrel-de` | the operand of a z80n constant shift is not given the DE home, so it is built in HL and swapped |
| `sym-addr-walk` | consecutive constant stores to nearby bytes of one global reload HL with the address, instead of stepping it with inc/dec |
| `swap-swap` | two 16-bit byte swaps in a row are both emitted, instead of cancelling |
| `rmw-hl` | a byte read-modify-write of a global reads and writes through absolute addresses, instead of one `ld hl,g` shared by the load and the store |
| `rmw-hl-step` | a byte `++`/`--` of a global reads and writes through absolute addresses, instead of sharing `ld hl,g` |
| `inc-mem-ret` | `inc-mem` treats every `ret` as reading A, so a memory step in a function returning in L keeps `ld a,MEM; inc a; ld MEM,a` |
| `inc-mem-call` | `inc-mem` treats every direct call as reading A, so a memory step before a call keeps `ld a,MEM; inc a; ld MEM,a` |
| `hl-park-dead` | a `push hl` ... `pop hl` pair stays in the finished text when nothing between them writes HL or stores through a register |
| `builtin-callee` | a `memcpy`, `memset`, `strcpy` or `strchr` builtin that is not inlined calls the plain library function and cleans up its arguments, instead of the `_callee` one (never on gbz80) |
| `long-add-swap` | a long add whose second operand is in registers pushes it and loads the first, instead of adding the first from its stack slot; the direct add no longer tells the lazy spill that its register operand was not a slot read |
| `fnptr-ret` | a call through a `__z88dk_fastcall`, `__z88dk_fastcall(1)` or `__sdcccall(1)` pointer puts the target in IX or IY where there is one, and saves that register, instead of pushing the return address and the target for a `ret` |
| `keep-a` | a change of HL also drops the record of what A holds, so a byte in A is stored and reloaded around code that only uses HL, as in `*p++ = c` |
| `poststep-tos` | `i++` / `i--` with its old value used, on the top stack word, goes through the slot address and DE instead of `pop hl; inc hl; push hl; dec hl` |
| `shr-inline-808x` | on the 8080 and VM1 a 16-bit `>>` by a constant calls `l_asr` / `l_asr_u` instead of shifting inline through A (under `--opt-code-size` only counts whose inline form is no longer are inline) |
| `mem-inline-808x` | on the 8080, 8085, VM1 and gbz80 a constant-count `memcpy` above 3 bytes, or a `memset` or `= {0}` above 8, calls the library instead of counting the bytes in an inline loop (under `--opt-code-size` the 8080 family always calls it) |
| `mul-pushpop` | a word times 2^n+1 keeps `push hl; ... ex de,hl; pop hl` around the shift instead of adding the copy already in DE |
| `cse-ebb` | the arithmetic CSE table is reset at every block instead of carried into a block with one predecessor |
| `br-known` | a branch on a value the same block already branched on is kept, instead of folded to a jump or dropped |
| `const-diamond-bare` | the constant diamond skips a branch whose condition is a bare byte with no computation in front of it |
| `cmp-byte-de` | an unsigned byte compare whose second operand is already in A takes the widened 16-bit compare instead of parking it in E |
| `cmp-byte-narrow` | a compare of a zero-extended byte with a word temp defined only by byte constants widens both and compares as words, instead of reading both as bytes |
| `st-byte-keep-hl` | with an IX frame, the address of a byte store `p[n] = k` is parked on the stack around the load of `k` instead of riding HL into the store |
| `slot0-fp` | in an IX frame (not ez80) the hottest word local is not placed at the top-of-stack slot, so a first-fit slot class takes offset 0 by chance |
| `slot0-pick` | when the top-of-stack seeding fired, the function is not also rendered without it, so the seeded layout is kept even where the unseeded one is smaller (the unseeded render is kept when it saves more than 6 bytes, or any bytes with `--opt-code-size`) |
| `slot0-808x` | on 8080, 8085 and VM1 the top-of-stack seeding is not re-rendered without it, so a seed that makes a loop much slower is kept; the callee-cost and unknown-loop-trip scoring that judges it is off too |
| `cmp-unsign-sign` | a signed compare is made unsigned only when each operand fits a byte or is bounded by the loop, not when a dominating compare proves it non-negative |
| `countdown-word` | a reversed-loop counter (phantom zero guard) is narrowed to a byte up front, so it cannot bid for BC |
| `countdown-fp` | with an IX frame, a reversed-loop counter that won BC keeps it even when the function needs the frame for other values, instead of narrowing to a byte slot |
| `countdown-b` | a reversed-loop counter in BC that only sees `ld K`, `dec` and the latch test stays a BC word instead of living in B for `djnz` |
| `sink-trunc` | a word-to-byte truncation is not moved down next to the byte store that reads it, so the byte lives across the address arithmetic |
| `ivsr-share` | two derived induction addresses with the same base, index, scale and step each get their own stepped pointer |
| `trunc-store-bc` | a byte store of a word held in BC loads the byte through A and E instead of storing `c` straight through HL |
| `self-ops` | no block-local value-equivalence folds (`1*x`, `(x+y)-y`, `x&~x`, `x^x`, `0 op x`) |
| `self-div` | `x/x` is not folded to 1 and `x%x` to 0 (division by zero is undefined, so x is assumed nonzero) |
| `cse-alias` | arithmetic CSE keys on the operand vreg as written, so a value computed from a copy (or a repeated `&sym`) of an earlier operand is not matched with the first computation |
| `cse-alias-pick` | a function where `cse-alias` rewrote something is not lowered a second time, through every stage, without it (ADR 0175), so the alias result is kept even when the plain one is the same size or smaller |
| `pair-bitop` | a word AND/OR/XOR/NOT with its result in BC stages operands through HL and DE instead of working byte-wise through A |
| `cmp-pair-bytewise` | a branch-fused word compare between two register-pair words (BC, the DE word home, an index pair) is done half by half through A, so neither is staged through HL; the region proof counts it DE-clean |
| `pair-mov` | a MOV between register-pair words while a word DE home is live is two byte moves, not a trip through HL |
| `pair-sub-home` | `home = x - y` on the word DE home, with x and y in register pairs, is a byte-wise subtract through A straight into E and D |
| `home-test-zero` | a zero test of the word DE home reads `d` and `e` through A (`ld a,d; or e`) and counts as DE-clean in sp mode |
| `pair-forms-cover` | a DE home admitted only through the register-pair forms is kept only if a pair `SUB` or `MOV` defines it, its region covers every loop block that touches it, and every def outside the region is an `LD_IMM` or `MOV`; otherwise the proof is as it was before the forms (a compare alone made a plain `s += i` loop 10% slower, and a region over an inner loop alone made `josephus_no_mod` twice as slow) |
| `param-copy` | a word parameter that a loop writes and compares or subtracts against another word is copied into a fresh local at entry, so the allocator can give it a register pair; skipped when any loop contains a call (ADR 0176) |
| `de-home-step` | `i++` / `i--` of a word DE home goes through HL (`ld hl,de; inc hl; ex de,hl`) instead of `inc de`, and ends the DE-home region |
| `dehome-dead-exit` | a general DE home is not kept resident in a loop whose leaving edge follows a redefinition of the home, even when the home is dead at the exit |
| `switch-chain` | a small word switch calls `l_case` with a case table instead of an inline `dec hl` / zero-test chain, even when the chain is no larger |
| `switch-table` | a dense word switch (3 or more cases over a span of at most 256) calls `l_case` or uses the compare chain, searching one case at a time, instead of a bias, a bounds check and an indexed table of targets with `jp (hl)` |
| `switch-table-speed` | a table dispatch is taken only when it is no bigger than the `l_case` call and its table, instead of up to 8 bytes bigger (`--opt-code-size` always uses the strict rule) |
| `lhlx-bc` | an 8085 word reload into BC stays a byte walk plus `ld hl,bc`, instead of LDSI + LHLX |
| `byte-ret` | a constant byte return stays `ld a,N` / `ld l,a` instead of `ld l,N` |
| `byte-mask-ident` | a byte `and 0xff`, `or 0` or `xor 0` is kept as an op instead of becoming a copy |
| `long-asr-const` | a constant arithmetic long `>>` calls `l_asr_dehl` instead of moving bytes and shifting inline |
| `iv-narrow-latch` | a down-counter tested in the loop latch is not narrowed to a byte |
| `step-z` | a byte inc/dec does not hand its Z flag to the following zero test |
| `long-shl-tos` | an in-place long `<< 1` on the top-of-stack slot walks the four bytes in memory |
| `tos-rmw` | a long updated in place on the top of the stack keeps its load-copy and replacement pops |
| `long-shl-tos-cache` | the top-of-stack long shift does not leave its result cached in DE:BC |
| `step-mem` | a byte frame slot stepped onto itself goes through A instead of `inc/dec (mem)` |
| `long-shr-bc` | a bit-only long `>>` of a DE:BC-cached value fetches the low half into HL and stashes it back |
| `long-zx-fold` | a zero-extended word or byte feeding a long AND/OR/XOR is built in DEHL instead of read from the frame |
| `byte-store-reg` | a byte held in L is stored to its frame slot through A instead of `ld (ix+d),l` |
| `long-fold-sp` | the zero-extend / byte-shift fold into a long bitop or add is used in frame-pointer mode only; sp-addressed code builds the operand |
| `byte-clean` | the byte clean-up after narrowing is skipped altogether |
| `byte-lsr-rot` | a logical byte right shift of 3 to 7 bits is a run of `srl a` instead of rotates and a mask |
| `ret-byte-l` | a byte truncated and returned straight away is also copied through A (`ld a,l`) although only L is returned |
| `ldimm-dead-store` | a constant whose slot store is dead is loaded with `ld de,K; ex de,hl` instead of `ld hl,K` |
| `byte-ext-src` | a byte op reading a widened byte reads the widened word, not the byte it came from |
| `frame-byte-trunc-sp` | in sp mode the low byte of a word in the frame is read by loading the whole word, as in fp mode before the byte read |
| `ld-direct` | a byte read from `(hl)`, `(ix+d)` or `(iy+d)` into a register pair half goes through A (`ld a,(ix+4); ld e,a`) even where A is dead afterwards |
| `iv-widen-use` | a word counter whose only wide use is a word add into one carried accumulator is not kept as a word with a zero high byte; it narrows or stays a full word |
| `declean-ldimm` | a constant load into a BC-resident word is not treated as keeping a DE home clean |
| `cmp-hi-zero` | an unsigned compare of a word known to be 0..255 against a byte constant is done as a 16-bit compare, not a byte compare of the low half |
| `idx-add-bc` | an add of a BC-resident word into an index-register home goes through DE instead of `add iy,bc` |
| `kc160-iy` | kc160 does not use IY as a reduction-chain home |
| `poststep-count` | an integer count stepped by `n--` in a loop test is treated as a deref base, so it never gets a DE home |
| `de-param` | a parameter is never offered a general DE home |
| `de-param-retry` | a parameter whose DE home the lowerer rejected is not re-allocated without DE, and keeps the fall-back render |
| `de-acc-retry` | a reduction accumulator whose DE home the lowerer rejected is not re-allocated without DE, so a general candidate (a loop value that is only shifted and tested) cannot take the pair |
| `declean-bitop-reg` | a const AND/OR/XOR whose dst rides BC or an index register counts as DE-clean, since the commit (`ld bc,hl` / push-pop) never touches DE |
| `declean-shift-home` | the DE home shifted by a constant counts as DE-clean: the shift runs in HL/A (or the z80n barrel in DE) and the commit re-establishes the home; exported for the 808x/vm1 helpers that take the value in DE |
| `declean-bcadd` | a word ADD with an operand in the BC home counts as DE-clean: the `add hl,bc` path loads the other operand into HL and never touches DE |
| `declean-home-byte` | a byte read of the word DE home reads E directly instead of the (possibly stale) slot |
| `de-param-acc` | a parameter that is also a reduction accumulator (`value &= value - 1`) is offered the general DE home (the accumulator picker rejects parameters) |
| `fused-dec-and` | a single-use `t = home - 1` followed by `home = home & t` is emitted as one byte-wise DE/HL/A sequence (the SUB half emits nothing) |
| `declean-inc-bc` | a BC- or index-homed counter stepped in place (`inc bc` / `inc ix`) counts as DE-clean inside a general word DE-home region |
| `de-shift-inplace` | a small logical constant shift of the word DE home (`home >>= k`) shifts in place (`srl d; rr e` per bit) instead of round-tripping through HL |
| `de-poststep` | a word DE home is stepped by `n--` through its slot, not in place (`ld hl,de / dec de`) |
| `de-bcstore` | a byte store of a spilled value through a BC pointer is not DE-clean, so it drops a DE home |
| `flush-keep-hl` | flushing a DE home in sp mode overwrites a value riding HL instead of saving it |
| `loop-escape` | an edge to a lower-numbered block whose target does not dominate it counts as a loop, so every block from the entry to the edge's source is treated as in-loop and its values are held live to the end |
| `bc-split` | a reversed-loop counter that lives in B alone leaves C free: a byte (the `crc` of a bitwise CRC) takes C beside it, on every CPU rather than only the Z80 family |
| `byte-home-calls` | a byte home in B or C may sit in a function with calls, provided none falls inside the byte's live range and a B-only counter leaves C free (CPUs outside the Z80 family) |
| `byte-home-calls-z80` | on the Z80 family the byte home beside a call is allowed only when no single-block word temporary competes for the BC that `ir_bc_pack` would use |
| `de-localptr` | a local walking pointer (a strength-reduced array index or `p = buf`) may take the DE pointer home, not only a parameter |
| `de-ptr-init` | the pointer's `LD_SYM` initialiser writes DE directly and marks the home resident, so the loop entry does not reload it from an unwritten slot |
| `de-ptr-lea` | a pointer initialised by a frame `LEA` may take the DE pointer home; `gen_lea` writes the address into DE and marks the slot stale |
| `de-evict-byte` | a walking-pointer DE-home candidate does not evict a byte home in E/D when its benefit is larger; on CPUs with no index register a byte loop counter otherwise blocks the DE pointer home |
| `de-ptr-anyinit` | the pointer's init may sit outside bb0 when its block dominates every other reference (an outer loop re-initialises the walker each trip); off means entry-block inits only |
| `de-ptr-trunc-store` | a word-to-byte truncation whose only reader is the store through the DE pointer is fused to `ld a,c / ld (de),a` and counts as DE-clean |
| `de-ptr-bcstep` | `inc`/`dec` of a BC-homed word is DE-clean under the pointer home, so the counter step does not end the pointer's region |
| `ivsr-lea` | IVSR steps a pointer whose base is a frame `LEA`; off restores the old `ivsr-suppress-lea` suppression, which rebuilt the address from `sp` every trip |
| `de-ptr-wstore` | a store through the pointer DE home counts as DE-clean only for a byte value (`ld (de),a`); a word value goes through DE, so the home is flushed and dropped first (CoreMark's `core_list_reverse` stored the previous node through the wrong address) |
| `de-ptr-cmp` | `ld a,e; sub l; ld a,d; sbc a,h` against a word bound keeps DE intact, so the loop test does not end the region |
| `cmp-imm-bound` | the pointer-home loop test against a constant or symbol bound subtracts it as an immediate (`sub lo; sbc hi`), not through HL |
| `de-ptr-deref` | a byte read through the resident pointer home is `ld a,(de)` without needing the register cache to name it |
| `de-ptr-lazy` | a pointer home dead on every edge out of its region is not written to its slot at the loop entry |
| `de-ptr-exit-dirty` | in a returning exit block the home is marked as held only in DE, so the first op that clobbers DE writes it back |
| `de-remat-clean` | a rematerialised address def nobody in its block reads emits nothing, so it does not count as a DE clobber |
| `de-zx-c` | widening a byte held in C or B into HL goes through A and leaves DE intact |
| `de-home-step-in-place` | a DE home stepped by a small constant is `inc de`/`dec de` instead of a trip through HL |
| `de-ptr-calls` | a function with calls may still keep its one walking pointer in DE, when no call falls inside the pointer's live range |
| `callbc-dehl-fresh` | after a call returning a long held in DEHL, BC is restored and its cache dropped, so the result's stamp is lost before its first use and a skipped store goes missing |
| `de-homeslot-loopread` | a word copy `b = a` is given a DE home even when `b` is only read after the loop, which costs a slot store on every trip |
| `dead-slot-autopush` | a wholly dead frame with an auto-pushed parameter keeps every slot instead of dropping the ones that can go |
| `home-dst-live` | a value homed in BC or DE is not always written back to its home, so a later op that reads the home register can see a stale value |
| `jr-back-cond` | a conditional branch back to a loop head is relaxed like any other, instead of being priced as an unconditional jump (`jr cc` taken is 12 T against `jp cc`'s 10 T on z80/z80n) |
| `nop-drop` | the `IR_NOP`s the passes leave behind are kept, so a NOP between a def and its reader sends the value through a slot |
| `bc-hibyte` | the xor of a zero-extended, shifted byte into the high byte of a word is not fused into `xor h; ld h,a`; the byte is built in a register pair and xored as two bytes (`hl-hibyte` has the same effect) |
| `hl-hibyte` | as `bc-hibyte`: either name turns the fused high-byte xor off |
| `bc-hl-region` | a word homed in BC that a loop processes in HL gets no HL region, and with it no counter-in-B form |
| `bc-hl-djnz` | the HL region's counter does not live in B (`ld hl,bc; ld b,K; ... dec b; jp nz`, relaxed to `djnz`); it is stepped in E as `dec e; jr nz` |
| `bc-inplace` | a word homed in BC for the whole function is not shifted or bit-operated in place on C/B; it goes through HL |
| `de-home-read` | a read of a word whose DE home is resident does not take DE; it falls through to the ordinary load, which reads the slot (stale inside the region; for bisecting only) |
| `dehl-region` | a loop that keeps a long in DE:HL is not given a DE:HL region (the long is entered and left through its slot or the stack) |
| `dehl-region-808x` | the DE:HL region is not used on the 808x CPUs |
| `dehl-cnt-b` | a loop counter the base rule rejects may not live in B for a DE:HL region |
| `ehome-exit-dead` | a byte E home that no edge out of its region reads again still has its slot written back; by default the slot stays unwritten |
| `home-step-z` | `inc`/`dec` of a byte home does not record that Z reflects the stepped byte, so a zero test straight after it reloads the byte (`ld a,r; or a`) |
| `idx-copy-halves` | on z80 and z80n a copy of an index register into DE or BC is `push iy; pop de` (25 T) instead of the two half-register loads (16 T, one byte longer) |
| `postpp-keep-hl` | a post-incremented loop-carried pointer is stored with the store that swaps the value into DE (trailing `ex de,hl`), not the one that keeps HL |
| `poststep-test` | `while (n--)` on a word in its frame slot is not fused into one step-and-zero-test (low byte tested first); it loads, steps, stores and tests through HL |
| `poststep-test-tos` | the fused `while (n--)` step on the top stack word goes through the slot address, not `pop hl; ld a,h; or l; dec hl; push hl` |
| `rdel-shift` | on the 8085 a 32-bit left-shift step rotates the high word with the single `rl de` (RDEL) instruction; off, it uses the byte rotates |
| `shl-cxor-bc` | a word homed in BC that takes the fused shift-and-conditional-xor is shifted in HL, not in place with `sla c; rl b` (16 T against 27 T) |
| `shl-cxor-tos` | a long at the top of the stack rewritten in place by the shift-xor is peeked (pop, pop, push, push) and stored, not popped and pushed back |

## Text layer (ADR 0013, ADR 0025)

| Name | Turning it off means |
| --- | --- |
| `dead-pair-load` | a pair load overwritten before any read stays in the text |
| `tail-merge` | duplicate instruction tails are not merged (per function) |
| `tm-fallthrough` | tail merging does not treat a run that falls into a label as ending in a jump to it, so it cannot merge with an identical run that does |
| `dehl-stash-dead` | in fp mode a stored 4-byte value keeps its `ld bc,hl` stash even when the next code-emitting op is a helper call, or a copy that is its last use, that reads it from HL:DE |
| `tm-thread` | a jump to a label whose block is a lone `jp` is not sent straight to that target after tail merging |
| `block-layout` | no trace movement to delete a jump |
| `block-layout-rounds` | block layout runs once, so a trace ending in a jump that another move replaced stays put |
| `block-layout-hop` | a jump over a trace nothing falls into, to a label right behind it, stays: the trace is not moved out behind the next unconditional terminator |
| `loop-rotate` | no loop rotation: a top-tested loop keeps its test at the head and runs a back jump on every trip |
| `loop-entry` | no loop entry threading: a loop whose first test the preheader already decided still runs that test |
| `idx-long-load` | a long field read through an IX/IY base goes through HL and a byte walk, not through its two displacements |
| `big-slots-last` | large frame objects keep their first-fit slot order, so a local buffer can push scalar slots out of the short sp reach on gbz80, Rabbit, kc160 and 8085 |
| `ld-sym-bc` | the address of a symbol bound for a BC home goes through HL and `ld bc,hl`, not straight into BC |
| `st-imm-gp` | a constant byte stored through a BC or DE pointer goes through HL (`ld hl,bc; ld (hl),K`), not `ld a,K; ld (bc),a` |
| `byte-de-slot` | a byte read from an sp-mode frame slot into DE goes through L and `ex de,hl`, not straight into E with D zeroed |
| `st-word-de` | a word stored through a slot-backed, BC or rematerialised pointer takes its value through HL and `ex de,hl`, not straight into DE |
| `ld-mem-hl-cmp` | a word load whose DE-homed result is only read by the next swapped compare lands in DE, so the compare moves it into HL with `ex de,hl` |
| `defassign-verify` | not an optimisation: no stderr warning for a local that is read but never written on any path (`IR_DEFASSIGN_VERIFY=1` widens it, `=2` aborts) |
| `idx-cmp-mem` | a fused `*a == *b` branch reads an IX/IY-homed pointer through HL (`push iy; pop hl; cp (hl)`) instead of `cp (iy+0)` |
| `idx-step-inc` | a step of 1 or 2 on an IX/IY-homed word is `ld de,k; add iy,de` instead of `inc iy` / `dec iy` |
| `shl-add-pair` | `(x << n) + x` and `(x << n) - x` on longs reload x from its slot instead of saving it on the stack across the shift |
| `long-mult-sr` | a long constant multiply other than 2^a, 2^a+1 and 2^a-1 is expanded to a shift/add chain instead of calling l_long_mult_u |
| `mulchain-de` | a constant-multiply shift-add chain reloads its multiplicand every term instead of keeping it in DE |

## Keeping this file true

`scripts/check_options.sh` fails if a registry name has no row here, or a row names an
option that no longer exists. Run it with any change that adds or removes an
`opt_disabled` call.
