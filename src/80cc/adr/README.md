# 80cc Architecture Decision Records

These ADRs describe **how the 80cc back end works and why** — the durable design,
as distinct from the many `*_PLAN.md` files (which are transient, per-effort
working notes). Read these to understand the compiler; read the plans only for
the history of a specific optimisation.

80cc is one of z88dk's C compilers: a small-C front end feeding an SSA-ish
intermediate representation and a retargetable 8-bit back end (z80, z80n, z180,
ez80, rabbit, gbz80, 8080, 8085, kc160).

| ADR | Topic |
|-----|-------|
| [0001](0001-ir-backend-pipeline.md) | IR-based back end and the compilation pipeline |
| [0002](0002-z80-register-model.md) | The z80 register reality and the vreg → physical-register model |
| [0003](0003-register-residency.md) | Register residency: region-home-or-slot, the orchestrator, and live-range packing |
| [0004](0004-soundness-and-gating.md) | Soundness: `op_clobbers`, `IR_VERIFY`, revert-to-slot, `require_slot`, and byte-identical gating |
| [0005](0005-helper-clobber-table.md) | The runtime-helper clobber table (`__preserve_regs`) |
| [0006](0006-multi-cpu-retargeting.md) | Multi-CPU retargeting (CPU-agnostic pipeline; CPU knowledge in the lowerer) |
| [0007](0007-kind-width-type-model.md) | The type-kind / width model on VRegs |
| [0008](0008-ivsr-strength-reduction.md) | Induction-variable strength reduction (IVSR) and LFTR |
| [0009](0009-wide-value-accumulator.md) | Wide (6/8-byte) value handling via a memory accumulator (`__i64_acc` / FA) |
| [0010](0010-ast-vs-ir-optimisation-layering.md) | AST-level and IR-level optimisation: a deliberate two-level split |
| [0011](0011-index-register-allocation.md) | Index-register (IX/IY) allocation by frame mode, and reservation |
| [0012](0012-frame-pointer-default-by-cpu.md) | Default frame pointer: IX frame wherever IX exists, with the per-function sp re-render dropping it when cheaper; no-IX CPUs force sp |
| [0013](0013-peephole-text-layer.md) | The peephole / assembly-text layer: copt (80cc_rules.1 only) + the post-render text filter (dead-label elision, defc relocation, operand-rewrite jump threading) |
| [0014](0014-volatile-behaviour.md) | Volatile behaviour: VREG_VOLATILE locals, `mem.volatile_` derefs, the `;volatile` copt stamp |
| [0015](0015-ir-pattern-matcher.md) | The IR pattern-matcher engine: declarative production table (templates + check/apply + exclude_cpus), side conditions written once |
| [0016](0016-two-pass-lowering-and-carry.md) | Two-pass lowering: cross-BB register carry (bb_hl_out / byte-home), lazy spill (store-on-clobber), and rematerialisation |
| [0017](0017-ranged-residency-ssot.md) | Ranged residency: a home-per-interval table as the single source of truth (amends 0003) |
| [0018](0018-operand-residency-de-cache.md) | **Rejected** — operand residency via a DE cache (both the single-BB cache and the cross-BB carry) |
| [0019](0019-cross-function-tail-merging.md) | **Rejected** — cross-function tail merging and shared epilogue helpers (banking) |
| [0020](0020-narrowing-a-pushed-argument.md) | **Rejected** — narrowing the producer of a byte-wide pushed argument |
| [0021](0021-per-value-spill-heuristics.md) | **Rejected** — per-value spill/placement heuristics (the decision is interference, not value kind) |
| [0022](0022-widening-the-long-stack-park.md) | **Rejected** — widening the long stack-park pass (its gate is def-uniqueness, not use count) |
| [0023](0023-bytewise-word-store.md) | **Rejected** — the bytewise word store (it must drop a belief the pair form keeps) |
| [0024](0024-byte-home-for-a-single-use-temp.md) | **Rejected** — relaxing the byte-home use-count gate (E is slot-backed; one byte home per function) |
| [0025](0025-post-render-code-layout.md) | Post-render code layout: tail merging, then block layout, then branch relaxation (amends 0013) |
| [0026](0026-index-home-as-addressing-mode.md) | The index home is an addressing mode, not only a value carrier (amends 0011) |
| [0027](0027-truthful-home-intervals.md) | **Accepted** — each home narrows to its true live range (stage 1 of 0017); 20 cells smaller, none larger |
| [0028](0028-trip-count-weighting.md) | **Rejected** — weight costs by derived trip counts instead of `4^depth`: the constant is wrong by 10-100x but the fix loses, +845 B (48 cells smaller, 81 larger) and +0.066 % ticks (54 faster, 70 slower), `lexbench` gbz80 +8.51 % |
| [0029](0029-de-cache-fold-brick.md) | **Rejected** — the fail-safe DE cache fold miscompiled 17 cells; deleted, −114 lines |
| [0030](0030-debug-locals-in-frame-slots.md) | Under `-debug`, a named local is forced to a coherent frame slot (address-taken), with offsets emitted post-lowering |
| [0031](0031-stepped-pointer-param-in-bc.md) | A stepped pointer parameter may live in BC (promoted after the `frameless_ok` fix) |
| [0032](0032-gbz80-word-cost-row.md) | The measured gbz80 cost rows (SLOT+BC), shipped — and why the regression that held them back was a failed recovery, not a ranking tie |
| [0033](0033-relaxing-unconditional-jumps.md) | Relaxing unconditional jumps is per-CPU; `IR_JR_UNCOND` overrides it (amends 0025) |
| [0034](0034-one-owner-for-the-allocation.md) | `ir_alloc` is the only writer of the plan; the render reports typed rejections (amends 0003) |
| [0035](0035-claims-are-priced-in-isolation.md) | Why a *more correct* cost input made things worse twice — nothing prices the displaced claim |
| [0036](0036-charging-a-param-eviction-for-framelessness.md) | **Rejected** — charging a param eviction for framelessness; the win came from applying it in sp mode |
| [0037](0037-pricing-the-eviction-in-t-states.md) | **Rejected** — pricing the BC eviction in the arbiter's own unit; worse on both axes, and the same eviction is ±12 % across CPUs |
| [0038](0038-the-8085-is-not-a-z80.md) | **Rejected** — 8085 is priced as a z80 and should not be; the correct rows are recorded, and they make the output worse |
| [0039](0039-ldsi-slot-addresses-on-8085.md) | **Accepted** — 8085 slot addresses via LDSI: −366 B, −0.95 % ticks, nothing larger or slower |
| [0040](0040-frame-slot-addresses-rematerialise.md) | **Accepted** — frame-slot addresses rematerialise instead of spilling; the CPU test hid a property test |
| [0041](0041-a-dead-store-is-blocked-only-by-a-channel-reader.md) | **Accepted** — a dead store is vetoed only by a channel reader, not any sharing reader; −1200 B |
| [0042](0042-a-narrowing-result-stays-in-hl.md) | **Accepted** — a long→int narrowing result stays in HL; −285 B over 38 cells, none larger |
| [0043](0043-a-pushed-long-param-is-carried-past-the-prologue.md) | **Accepted** — a pushed long param is carried in DE:HL past the prologue; emu.c −60/−51 B |
| [0044](0044-a-call-argument-qualifies-a-byte-remat.md) | **Accepted** — a call argument qualifies a global byte remat; emu.c −131/−272 B, invisible to the corpus |
| [0045](0045-xor-a-rides-the-backward-flag-sweep.md) | **Accepted** — `xor a` for `ld a,0`, decided by a backward flag sweep; −230 B, none larger |
| [0046](0046-the-a-cache-invalidates-by-default.md) | **Accepted** — the A cache invalidates by default, so an incomplete recogniser loses bytes not correctness |
| [0047](0047-de-liveness-follows-branches-but-not-calls.md) | **Accepted**, superseded in part by 0084 — DE liveness follows branches. Its "calls and `ret` stay conservative" half no longer holds |
| [0048](0048-the-8085-de-park-is-decided-on-rendered-text.md) | **Accepted** — the 8085 DE park is decided on rendered text, because the residency cache cannot see the future; its DE-liveness question is re-answered by 0084 |
| [0049](0049-bc-liveness-follows-branches.md) | **Accepted** — BC liveness follows intra-function branches; −248 B, none larger, nothing slower |
| [0050](0050-stack-transient-spill-is-an-sp-mode-trade.md) | **Accepted** — stack-transient spill is sp-mode only, and the CPU test genuinely is the question |
| [0051](0051-8085-k-flag-trip-counters.md) | **Accepted** — 8085 `jp nk` for private trip counters: the counter starts at N-1 and the latch drops the `ld a,h; or l` zero-test; -156 B over 52/60 8085 cells, 0 larger. Counters that are read, or fit a byte, are out of scope |
| [0052](0052-fold-an-offset-into-a-rematerialised-symbol.md) | **Accepted** — fold a field offset into a rematerialised `&symbol`; 7 B becomes 3 |
| [0053](0053-narrow-a-constant-shift-to-the-bytes-that-survive.md) | **Accepted** — narrow a width-4 constant shift to the bytes a CONV_TRUNC keeps; −257 B, none larger |
| [0054](0054-the-8085-reads-a-word-deref-with-lhlx.md) | **Accepted** — the 8085 reads a word deref with LHLX/LDHI — 3 B/20 c against 6 B/36 c |
| [0055](0055-a-deref-through-a-symbol-base-becomes-absolute.md) | **Accepted** — a deref through a `&symbol` base folds to an absolute load; 4 B and ~20 T a site |
| [0056](0056-signed-compares-that-need-no-sign-correction.md) | **Accepted** — 50 of 153 signed compares need no sign correction; monotonic is not bounded |
| [0057](0057-the-offset-fold-is-half-a-change.md) | **Accepted** — the deref-offset fold regresses alone (+77 B) and pays only with the idx-deref rung |
| [0058](0058-bc-and-the-index-home-can-be-swapped.md) | **Accepted** — the greedy never prices the pairing; swapping BC and the index home wins 76 on reg_set |
| [0059](0059-revisit-a-yielded-index-home.md) | **Accepted** — a param that yielded the index home takes it back if the counter never collected it |
| [0060](0060-the-iy-packs-do-not-need-the-bc-veto.md) | **Accepted** — the IY packs self-guard, so the BC veto never applied to them |
| [0061](0061-call-split-eviction-is-coupled-to-prepush-narrowing.md) | **Accepted** — `cs-evict` defaults to `prepush-narrow`, because its opportunity only exists once narrowing admits the candidates |
| [0062](0062-a-deref-base-may-take-the-index-home.md) | **Accepted** — a deref base may take the index home, and the win is the evicted value becoming cheaper |
| [0063](0063-the-prepush-narrowing-is-a-pair.md) | **Accepted** — pre-push narrowing works with `bc-save-live`; alone it regresses |
| [0064](0064-the-accumulator-margin-is-three.md) | **Accepted** — the accumulator's contention margin is 3x, and a modelled zero means blind, not free |
| [0065](0065-the-deref-offset-term.md) | **Accepted** — the deref-offset term is what tells an index home from a GP pair |
| [0066](0066-a-home-dear-to-fill-cannot-take-a-parameter.md) | **Accepted** — a home that costs too much to fill cannot take a parameter; idx_ben prices accesses, not filling |
| [0067](0067-opening-an-index-home-costs-every-exit.md) | **Accepted** — opening an IY home costs every exit; the cycle model is structurally blind to it |
| [0068](0068-the-index-half-home-is-gated-on-net-bytes.md) | **Accepted** — the index-half home is gated on RAW net bytes, threshold 4 by sweep |
| [0069](0069-a-bare-pop-hl-clears-the-address-belief.md) | **Accepted** — a bare `pop hl` clears the address belief; this was the vm1 wrong-answer class |
| [0070](0070-a-carried-span-needs-the-loop-extended-interval.md) | **Accepted** — flat op order is not control-flow order; a carried span needs the loop-extended interval |
| [0071](0071-the-call-split-eviction-floor.md) | **Accepted** — the eviction floor is magnitude, not ratio; below it the model is inside its own error |
| [0072](0072-the-commutative-swap-is-refused.md) | **Rejected** — the commutative swap in addition resurrects an elided store; md5 −6 % against emu.c +75 B |
| [0073](0073-ask-slot-off-not-the-spill-slot.md) | **Accepted** — ask `slot_off`, not `vreg_spill_slot`; the wrong query cost structbench +10.5 % |
| [0074](0074-the-gameboy-has-no-ex-de-hl.md) | **Accepted** — the in-place rewrite is excluded on gbz80: no `ex de,hl`, and both firing benches are better without it |
| [0075](0075-the-rabbit-multiply-is-a-call-not-a-loop.md) | **Accepted** (copt fold) — Rabbit's `l_mult` already uses `mul`; the cost is the call. A store-reload fold ships; inlining the multiply was measured and **withdrawn** |
| [0076](0076-the-iy-pack-cannot-be-arbitrated-against-the-pools.md) | **Refused** ×3 — `RC_DE_ACC`/`RC_IDX2` and `ir_iy_reduction_pack` use different models for `idx_ben`; a late home cannot survive the word-home revert |
| [0077](0077-ldhi-pointer-plus-constant-on-8085.md) | **Accepted**, default on — LDSI's sibling: `ld de,N; add hl,de` → `ld de,hl+N; ex de,hl` on the 8085, with the same three hazards |
| [0078](0078-z80n-add-hl-a-for-zero-extended-bytes.md) | **Accepted**, default on — z80n `add hl,a` for a zero-extended byte; also records `add hl,nn` and `push nn` **refused** as size-neutral. Its closing recommendation (tell the sweep which calls and returns really take DE) landed as 0084 |
| [0079](0079-the-cpu-sweep-is-finished.md) | **Accepted** — closes the CPU sweep: `tst`, kc160 divide and the z80n immediate forms **refused** with numbers; its ez80 `lea` row was wrong and is superseded by 0081 |
| [0080](0080-a-memory-increment-is-one-instruction.md) | **Accepted**, default on — `ld a,MEM; inc a; ld MEM,a` → `inc MEM` on every CPU; the win needs a branch-following A-liveness walk |
| [0081](0081-ez80-frame-addresses-are-ix-relative.md) | **Accepted**, default on — supersedes 0079 item 1: in fp mode the address is IX-relative and the offset is known, so `lea hl,ix+d` replaces `ld hl,N; add hl,sp`. The `#SP2L` copt fold also needed this change |
| [0082](0082-an-escaped-local-is-not-a-constant.md) | **Accepted**, not gated — `ir_opt_const_fold` kept a local's constant belief across a call that took its address (`int a=0; bump(&a); return a+x;` → `x`). This affected both frame modes |
| [0083](0083-a-write-through-a-pointer-names-no-symbol.md) | **Accepted**, not gated — the same hole as 0082 in four more places. `*p = a + x; t = a + x;` handed `t` **the pointer** because OP_ASSIGN's `(deref (lv=p))` destination used the spelling for a compound assignment. Also affects `ir_opt_cse` across an escaping call and `cse-synth` / `licm` across an indirect store. Corpus +497 B |
| [0084](0084-de-is-not-read-by-every-return-or-call.md) | **Accepted**, default on (`de-ret`, `de-call`) — `instr_effects` treated every `ret` and `call` as reading DE. A `ret` reads DE only when the function returns in DE. A `call` reads it only when the emitter places an argument there. The call site records this per symbol. Unthrottles `[de-park]`, `[ldsi-addr]`, `[ldhi-addr]`, `[z80n-add-a]`. Supersedes half of 0047 and implements the recommendation from 0078 |
| [0085](0085-the-widen-belongs-in-the-register-the-consumer-wants.md) | **Accepted** — a zero-extended byte is widened in the register its consumer needs; the census refuses five smaller zero-extension shapes |
| [0086](0086-a-dead-gameboy-hl-restore-does-not-cross-a-loop-backedge.md) | **Accepted** — Game Boy omits an HL restore before a local loop jump whose target replaces HL |
| [0087](0087-the-ez80-prologue-uses-the-full-ix-frame-offset.md) | **Accepted**, default on — a framed eZ80 prologue allocates from IX with the full frame size, including any auto-pushed parameter |
| [0088](0088-indexed-word-rmw-address-restoration-is-a-small-rung.md) | **Sized** — one histbench site in 8 CPU/frame cells, 40 B total; no emitter change |
| [0089](0089-addition-swap-has-no-scalar-two-pass-gate.md) | **Rejected** — a sound addition swap gate needs a second pass-1 render; md5 −6 % but binary-trees +28 B and emu.c +75 B |
| [0090](0090-the-short-word-right-shift-is-a-size-regression.md) | **Accepted**, every CB-shift target (z80/z180/ez80/gbz80/kc160) — `ld a,l; (srl h; rra) × count; ld l,a` makes the step 3 bytes instead of 4; widening was −178 B/40 cells/0 larger. The original "no corpus size change" was wrong. The ADR corrects this: the rung is worth −44 B on z80 alone |
| [0091](0091-the-dead-l-store-before-an-a-chain-shift.md) | **Accepted** — the `ld l,a; ld a,l` round trip in front of an A-chain shift is dead and drops as a pair; −18 B/14 cells/0 larger. copt removes `ld a,l` after 80cc, so both lines remain at peephole time |
| [0092](0092-a-masked-shift-in-a-loop-gives-up-the-top-byte-route.md) | **Accepted**, z80/z180/gbz80 only — `(x >> n) & M` takes the A-chain at n==2 always and n==3 in a loop; the curves cross at n==4. The trade reverses on ez80 (+2.44 %) and kc160 (+4.63 %). Report a trade per CPU, never an average |
| [0093](0093-indexed-word-rmw-drops-the-bc-address-park.md) | **Accepted** — an indexed word read-modify-write no longer parks its address in BC (`idx-rmw-de` opts out) |
| [0094](0094-bc-call-does-not-check-preserves-regs-bc.md) | **Accepted**, no code change — `[bc-call]` ignores `__preserves_regs(b,c)`, currently harmlessly |
| [0095](0095-sdccdecl-byte-constants-rematerialise-at-push.md) | **Accepted** — literal byte arguments of `__z88dk_sdccdecl` calls rematerialise at the push (`sdccdecl-byte-const`) |
| [0095](0095-variable-byte-shifts-use-the-byte-loop-where-it-pays.md) | **Accepted**, z80/z180/ez80/gbz80/kc160 — variable-count promoted byte shifts narrow only with proven source bounds; −65 B/720 cells, 10 smaller, none larger; z80n/Rabbit excluded by tick regressions |
| [0096](0096-gbz80-sp0-word-reads-use-pop-push.md) | **Accepted**, GBZ80 SP mode — use pop/push only for non-volatile word loads from `sp+0`; `gbz80-tos-read` restores the old path |
| [0097](0097-sp0-word-stores-use-three-routes.md) | **Accepted**, default-on only for GBZ80 — SP+0 word stores choose among dead DE, safe AF, and register-preserving write-only routes; other CPUs retain baseline until no-regression |
| [0099](0099-local-aggregate-fields-stay-in-registers.md) | **Accepted**, default on — promote fixed-offset scalar fields of private local structs; 24 localbench cells faster and smaller, none of 720 size/tick cells regressed |
| [0100](0100-loop-carried-scalars-do-not-displace-call-safe-values.md) | **Rejected** — `IR_BC_STEP_SCALAR` and `IR_BC_STEP_CALL` do not justify a loop-counter residency rule; the call-containing probe was −7 B net over 504 cells, with one +4 B cell |
| [0101](0101-idx2-live-range-reuse.md) | **Accepted** — the idx2 slot hosts non-overlapping live ranges instead of one whole-function owner; measures zero today (BC's own multi-occupant check already claims every real case first), kept for future shapes |
| [0102](0102-ivsr-induction-pointer-in-idx2.md) | **Accepted**, ez80/kc160/rabbit only — a second IVSR-reduced walking pointer can home in idx2; −495 B/−9.94M ticks over 44 cells, one disclosed regression (cost-model overvaluation, not contention) |
| [0103](0103-8085-bc-word-reload-uses-lhlx.md) | **Accepted**, default on (`lhlx-bc`) — an 8085 BC word reload followed by `ld hl,bc` uses LDSI+LHLX instead of the byte walk. Not the ADR 0038 cost rows, and not the live-DE address form ADR 0039 left alone |
| [0104](0104-constant-byte-return-loads-l.md) | **Accepted**, default on (`byte-ret`) — a constant byte return is `ld l,N` instead of `ld a,N` / `ld l,a`. Zero stays with `xor a`. The exit-path reload stays refused |
| [0105](0105-framework-test-c-cost.md) | **Accepted** — the shared `test.c` cost every cell ~160 B; six changes (string remat, dead callee spill, control-flow args first, jump-to-next, IX save, BC hand-off); `test.c` 754 -> 596 B fp, -85735 B over 682 matrix cells; forward-across-edge refused |
| [0106](0106-sinking-a-loop-carried-init-to-its-first-use.md) | **Rejected** — sinking a loop-carried init to its first use frees DE/BC for the bound clamp in `index_walk_int`, but costs +389 B net over 720 cells (359 cells larger); two miscompiles on the way, both fixed, the size loss not |
| [0107](0107-long-constant-multiply-and-shift-add-are-size-aware.md) | **Accepted** — a long constant multiply is expanded inline only for 2^a and 2^a +/- 1 (the call is 9 B, so other constants outline); long `(x << n) +/- x` keeps x on the stack |
| [0108](0108-word-compares-adds-and-index-homes-against-constants.md) | **Accepted** — shortest forms for word compare against a constant, constant add to a BC/DE word, inc/dec of IX/IY homes and `cp (iy+0)`; -401 B (cmp-k-load) and -166 B (add-k-reg) over the corpus; IY threshold change refused at +1089..+1664 B |
| [0109](0109-guarded-decrements-count-as-non-negative.md) | **Accepted** — a down-counting loop variable with a guarded decrement counts as non-negative so its compares drop the sign correction; console -27 B |
| [0110](0110-bc-save-grouping-and-f32-helper-operands.md) | **Accepted** — a BC save covers the call it guards, and f32 helper operands skip the dead `ld bc,hl`; -104 B corpus, `startrek --math32` -368 B sp / -328 B fp; per-op BC liveness refused (miscompiles enigma fp) |
| [0111](0111-long-operations-on-global-operands.md) | **Accepted** — a long ADD/SUB/AND/OR/XOR on a global reads it in place; `a += b` 58 -> 32 B on Z80, 61 -> 25 on 8080, 67 -> 22 on gbz80; one stack-parking miscompile found and tested; 8085 `lhlx` route refused (29 B vs 25) |
| [0112](0112-differential-fuzzing-and-arrays-always-alias.md) | **Accepted** — a gcc-reference fuzzer found about 37 miscompiles (23 % of programs wrong -> 1 in 3000); recurring bug classes recorded; arrays and structs always count as aliased, costing `startrek` fp size and `m4doors` 2-4 % speed |
| [0113](0113-liveness-aware-copt-engine-inside-80cc.md) | *Proposed* — run copt's rule engine inside 80cc with a `%dead` liveness precondition so the hand-written text-sweep rungs (about 1,320 lines of C) become rules; prototype on four rungs, byte-identical output required |
| [0114](0114-byte-clean-up-after-narrowing.md) | **Accepted** — a byte op reading a widened byte reads the original byte, a byte `and 0xff` is a copy, sp reads the low byte of a framed word alone; `widthbench` -4.2 % ticks on z80 sp, corpus -844 B over 168 cells, `umchess` fp +6 B; the distance heuristic and the `CONV_TRUNC` form refused with numbers |
| [0115](0115-rabbit-sub-hl-de-and-the-exact-relax-model.md) | **Accepted** — `sub hl,de` only on Rabbit 4000+ (a helper call on r2ka/r3k), and an exact `jr` size model for register-only forms; -486 B, r2ka -2.5 % T |
| [0116](0116-a-long-carried-through-a-loop.md) | **Accepted** — inline constant long `>>`, D,E,B,C right shifts, top-of-stack long shift and read-modify-write, latch-tested counters narrowed to a byte; `lshiftbench` z80 -34 % T, corpus -5787 B |
| [0117](0117-literal-printf-and-dead-instructions.md) | **Accepted** — literal-only `printf` becomes `puts` and adjacent ones merge; frame-slot word store from DE through `(ix+d)`; dead `ex de,hl`, `ld h,a; ld l,a` and `ld hl,N; add hl,sp` dropped; z88dk-ext survey with xcc; corpus -5512 B |
| [0118](0118-index-home-parameters-and-value-context-short-circuit.md) | **Accepted** — two parameters no longer share the spare index register (Z80 miscompile from PR 3181), `&&`/`||` as values branch to a 0/1 join (`cmpbench` Z80 2071 -> 1247 B), side-exit register beliefs are per edge |
| [0119](0119-word-operands-kept-in-registers.md) | **Accepted** — x*(2^a+1) copies x to DE across the shift, x*(2^a+2^b) is factored, a single-use global word is read with `ld de,(g)` at the add; survey z80 fp -3.4 %, corpus -3740 B / 0 larger |
| [0120](0120-stepped-compares-and-constant-long-adds.md) | **Accepted** — `x++ == K` compares the stepped value, long plus a 16-bit constant is a skipped `inc de`, a frame-slot park goes through DE, long compares read the right operand from its slot; survey z80 fp gap to sdcc 6.2 % |
| [0121](0121-signed-constants-sign-extend-on-conversion.md) | **Accepted** — an unsuffixed decimal outside signed int is long; signed overflow wraps and a wider conversion sign-extends; a long argument stays a long; a pointer difference is a signed element count. Not gated |
| [0122](0122-a-reversed-loop-counter-bids-for-bc.md) | **Accepted** — a reversed-loop counter stays a word so it can bid for BC and is narrowed to a byte if it spills; a BC counter of 1 to 255 is `ld b` / `djnz` (`dec b` / `jp nz` on 808x); skipped on gbz80, ez80 sp and where an IX frame is needed anyway; a trip count of 1 drops the loop. Corpus -652 B / 3 larger; never narrowing lost +4736 B |
| [0123](0123-a-narrowed-loop-counter-stays-exact.md) | A narrowed loop counter stays exact: the test must end the loop, the step runs once, a stored counter is not narrowed, a fused compare flushes the byte home |
| [0124](0124-loop-rotation-in-the-text-layout.md) | Loop rotation in the text layout: test at the bottom, no copy; not when another conditional branch already closes the loop |
| [0125](0125-a-loop-entered-past-a-decided-test.md) | A loop entered past a test the preheader decided: -4772 B, 41 cells slower; the in-place variant was refuted |
| [0126](0126-a-long-through-an-index-base.md) | A long through an index base: `(iy+d)` halves, 16 B to 12 B per load; and the in-place long subtract guarded against a stale slot |
| [0127](0127-big-frame-objects-go-last-in-sp-mode.md) | Large frame objects go last in sp mode (gbz80, Rabbit, kc160, 8085): scalars stay inside the short sp-relative reach; `read.c` 1576 to 1408 B on gbz80 |
| [0130](0130-struct-return-by-value.md) | **Accepted** — a struct is returned through a hidden last argument that is the real destination (`t = f()`, `struct S t = f()`, `return f()` build in place; a frame temp only without one); the callee copies through it and returns it in HL; under fastcall the last declared argument stays in HL and the pointer is stacked; `__sdcccall` and variadic are errors. Not gated |
| [0131](0131-noreturn-as-unreachable-ir.md) | **Accepted** — a call to a `noreturn` function ends its block with `IR_RET_UNREACH`, the lowerer drops the cleanup pops and the dead return, a function that can return warns at that op's line; `__Z88DK_NORETURN` in headers. Gated: `--opt-disable=noreturn` |
| [0132](0132-aggregate-initialisers-and-hoisted-locals.md) | **Accepted** — a compound literal is a hidden local hoisted in front of its statement (so it is evaluated before, not at, its point of use); a local struct list carries one node per field with placeholders; bitfields count per field; `: 0` takes no space. Not gated |
| [0133](0133-attribute-model.md) | **Accepted** — both attribute spellings fill one bag applied to the Type; `noreturn`, `nodiscard` and `deprecated` have effects and default-on warnings, the rest are parsed and ignored. Not gated |
| [0134](0134-the-front-end-reads-a-token-stream.md) | **Accepted, in progress** — the parser reads a tokeniser fed line by line from the old `line[]` input; a bridge (`cmatch`, `amatch`, the L3 shims) keeps `lptr` and the token cursor in step; the plan removes the bridge in eight phases. 169 legacy matcher sites and 62 `lptr` uses outside `lex.c`/`preproc.c` remain. Not gated |
| [0135](0135-default-compiler-80cc.md) | *Proposed* — `zcc` defaults to 80cc and `-compiler=sccz80` opts out; the library, examples and `test/feature` build with 80cc; the suites run sccz80, 80cc sp and 80cc fp. On branch `80cc-default`, not in this tree. 5,179 of 5,179 library C files compile; no 80cc-built library has been linked or run, and size and compile time are unmeasured |
| [0136](0136-the-bc-low-stash-after-a-wide-store-stays.md) | **Rejected** — removing the `ld bc,hl` stash after a width-4 store; HL survives to the last read at 0 of 1482 `emu.c` sites, the other 1446 clobber it, and the 36 no-read sites are worth 2 B and 0 B |
| [0137](0137-no-commit-time-guard-on-the-bc-low-stash.md) | **Rejected** — a commit-time cache guard on `ld bc,hl`; copt #GB1-7 already removed the md5 cases, the guard fires twice in the corpus, and both firings follow a `pop bc; pop bc` that clobbers BC without invalidating the cache, so it would miscompile |
| [0138](0138-the-post-store-recover-stays-in-the-lowerer.md) | **Rejected** — dropping the post-store `ex de,hl` recover from IR liveness; miscompiled `intbench` (`bb_hl_out` carry); gbz80 −239 instructions, z80 −14 (noise). A post-render peephole is the safe route, not built |
| [0139](0139-dead-slot-drop-stays-at-two-bytes.md) | **Rejected** — extending dead-slot drop to 4-byte values; suite −1268 B but md5 8080 +320 B, `longmemrhs` fp +94 B, and 19 `long_ir` miscompiles on the unchecked whole-frame path; a second attempt found two causes outside the lever. The 2-byte form stays |
| [0140](0140-unconditional-jp-to-jr-is-not-relaxed-on-z80.md) | **Rejected for z80, Accepted for Rabbit** — `jp` to `jr` is −211 B but +0.15 % ticks with 58 of 58 cells slower on z80; on Rabbit, after two `ticks.c` fixes, −121 B and 174 of 174 cells faster |
| [0141](0141-no-cse-of-symbol-address-loads.md) | **Rejected** — CSE of `IR_LD_SYM`; +150 B over 391 cells and `sieve` z80 fp +16 % ticks, because symbol addresses are already rematerialised and merging only lengthens live ranges |
| [0142](0142-ir-lea-is-not-cse-eligible.md) | **Rejected** — adding `IR_LEA` to `cse_eligible` broke 30 of 501 `long_ir` tests (remat); **Accepted** instead, matching rematerialised LEAs by `(slot, displacement)` in `addr_desc_same_group`: `localbench` sp −43 B, 378.3 M to 348.2 M ticks |
| [0143](0143-outlining-bulky-sequences-is-not-a-speed-lever.md) | **Rejected** — outlining DEHL loads and stores into helpers: md5 −19.2 % size but +15.3 % slower, crcbench +20.8 % slower; each call costs about 27 T on the same byte-walk |
| [0144](0144-inlining-at-ir-level.md) | **Accepted** — inline functions are spliced in at the IR level from a cloned callee; static inline is deferred; unmarked call-sized bodies are inlined (-0.60 % over long_ir); single-call static and hot-loop cases not done |
| [0145](0145-dead-calls-dead-loops-and-counting-down.md) | **Accepted** — calls to pure functions with an unused result are not made; effect-free loops are removed; a loop index read only by its test counts down; a stack word read then overwritten is pop/push (fib3 z80 45.1M → 21.8M ticks, past sdcc) |
| [0146](0146-loop-bound-in-hl.md) | **Accepted** — a `ptr < end` bound at the top of the stack is read with pop/push; when nothing else in the loop writes HL the bound is loaded once before the loop and tested in registers, found by watching the emitted lines and re-lowering on a write (charbench z80 27.55M → 24.64M ticks) |
| [0147](0147-divide-by-byte-constant.md) | **Accepted** — an unsigned 16-bit `/` or `%` by a constant 2..255 calls `l_divu_16_16x8` (HL = dividend, E = divisor), skipping `l_div_u`'s zero test and width dispatch; not 808x/gbz80/kc160 (~24 T per call) |
| [0148](0148-long-shift-inline-8080.md) | **Accepted** — on 8080 in speed mode, a constant long shift's 1..3 (left) / 1..2 (right) residual bits are unrolled inline, only inside loops; unrestricted it grew md5 by 2.2% (crcbench 8080 190.3M → 133.2M, lshiftbench 29.9M → 21.3M) |
| [0149](0149-inline-global-address-fields.md) | **Accepted** — a large single-call static function is inlined when handed the address of a global for a pointer parameter it uses at least six times and never moves, so field accesses become absolute; the win is the addressing, not the constant bound (recordbench z80 4.63M → 3.00M, 8080 7.10M → 4.06M) |
| [0150](0150-counter-in-index-half.md) | **Accepted** — a reversed-loop counter that gets no register is narrowed before the index-half pass and may take IXL/IYL even though it has two definitions (entry-block init plus self-step); it steps with `dec iyl` (lshiftbench z80 17.79M → 16.21M) |
| [0151](0151-shift-of-widened-product.md) | **Accepted** — `((unsigned long)x << a) >> b` is one shift of `x`, and a truncation sees through a covering mask and a right shift of a zero-extension: `(x*64 >> 8) & 0xffff` is a 16-bit `x >> 2` |
| [0152](0152-constant-widening-multiply.md) | **Accepted** — a static function that multiplies its parameters is inlined at calls that pass a constant; the 16x16->32 multiply by a constant becomes shifts (and an add where the multiply is software, including the 8080 family and gbz80 through `l_long_mult`); `fixedbench` z80 31.31M → 14.81M, 8080 52.22M → 25.34M |
| [0153](0153-boolean-values-added-to-a-counter.md) | **Accepted** — `cse-synth` no longer hoists from the right operand of `&&` / `||`, and `n += (a && b)` increments on the true path instead of adding a built 0/1; `cmpbench` z80 4.59M → 3.53M, 8080 5.44M → 3.63M |
| [0154](0154-one-argument-statics-take-it-in-hl.md) | **Accepted** — a one-argument static function whose every reference is a later call is given `__z88dk_fastcall`; fixes three fastcall-entry bugs (index-register home, ranged BC home, missing slot in fp); geomean ticks −0.6 to −1.6 % on z80/8080/8085/gbz80/vm1, `lexbench` +4 to +7 % |
| [0155](0155-fastcall1-two-arguments-in-de-and-hl.md) | **Accepted** — `__z88dk_fastcall(1)`: last parameter in HL, the one before it in DE, on every CPU; automatic use on two-parameter statics, opt-in until ADR 0157, now on by default (`--opt-disable=auto-fastcall1`); fixes a DE clobber in `try_tos_rmw_reg` and a missing slot for register-homed fastcall arguments |
| [0156](0156-drop-nops-before-allocation.md) | **Accepted** — `nop-drop`: IR_NOPs removed before allocation so a value whose reader sat behind one rides HL; `home-dst-live` fixes a BC/DE-homed result skipped as dead while the next op read the home; `dead-slot-autopush`; copt `#NDK`/`#NDL` |
| [0157](0157-helper-argument-behind-a-constant.md) | **Accepted** — `hcall-const-hl` (+`fc1-const-hl`): in `x; K; helper(x, K)` or a fastcall(1) call the constant load moves up to a chain boundary and emits nothing, so x rides HL into the helper; shared structural remat test for allocator and lowerer |
| [0158](0158-m4vcfe-and-lexbench-regressions.md) | **Accepted** — three master regressions: `de-homeslot-loopread` (DE home stored per trip), `jr-back-cond` (hot loop bottom test stays `jp` on z80/z80n), `slot0-adjacent` (a call result's first read is from HL); `bc-ranged-long` + `callbc-dehl-fresh` (BC beside long ops); `slot0-cond` rejected |
| [0159](0159-rearb-margin.md) | **Accepted** — `rearb-margin`: `de-rearb` takes the vetoed render when its tick estimate is no slower (was 8% faster); m4josephus -4.5% on z80/z80n/r800, nothing slower over 574 cells; `rt-nest` estimator model not kept (no measured effect) |
| [0160](0160-estimate-skips-push-pop.md) | **Accepted** — `rt-pushpop`: the render tick estimate does not count a `push R; pop R` pair that copt (#AF) deletes; it made `rearb-ticks-guard` refuse the faster IY render of sieve_count (sieve +0.5% vs master -> -0.5%) |
| [0161](0161-block-order.md) | **Accepted** — `bb-order` + `bb-order-pick`: blocks are renumbered behind their forward predecessors so the lowerer can carry HL/BC/DE into them; the new order is kept only when the estimate says 5% faster; lexbench Rabbit gap +1.4% -> +0.3%, listbench up to -8% |
| [0162](0162-narrowing-wide-arithmetic.md) | **Accepted** — `trunc-push`, `mask-mul`, `demand-narrow`: 32-bit arithmetic whose result only reaches 16 bits (a near pointer's index, a masked product, a local read only through 16-bit casts) is computed in 16 bits; CoreMark -13.1% and -11.6% |
| [0163](0163-multiply-helpers.md) | **Accepted** — `signed-widen-mul` (new `l_80cc_muls_32_16x16`, library rebuild needed) and `mult-unsigned` (`l_mult_u` for every 16-bit multiply): CoreMark -3.8% and -2.6%, stdcbench -4.2% |
| [0164](0164-ivsr-multiplies-and-byte-counters.md) | **Accepted** — `ivsr-mul` (counter times a loop-invariant becomes a running sum) and `ivsr-zx` (a byte counter indexes through a zero-extension): CoreMark -8.5%, stdcbench -7.8%, aes256 -10.8%; the chained second round and byte-counter LFTR were rejected |
| [0165](0165-store-address-hoisting.md) | **Accepted** — `licm-store-addr`: the address inside a store target is hoisted with the rest of the invariants; CoreMark -5.3%, linsolve -2.4%, puff +1.0% |
| [0166](0166-switch-table-speed.md) | **Accepted** — `switch-table-speed`: a table up to 8 bytes over the `l_case` alternative is taken unless `--opt-code-size`; CoreMark -3.0% |
| [0167](0167-global-copy-propagation.md) | **Accepted** — `copy-prop-global`: a copy of an unwritten parameter is propagated across blocks; Dhrystone -1.5% |
| [0168](0168-licm-of-arithmetic-chains.md) | **Rejected** — hoisting loop-invariant arithmetic chains: helped only Dhrystone, +9 insns on one example |
| [0169](0169-global-cse-of-pure-chains.md) | **Rejected** — CSE of chains across blocks: helped only Dhrystone; ~450 lines with its own bugs |
| [0170](0170-range-narrowing-needs-a-byte-home.md) | **Rejected** — narrowing a constant-stepped int to a byte on range alone: no free byte register, slower and bigger |
| [0171](0171-loop-invariant-pure-calls.md) | **Accepted** — `licm-call`: a loop-invariant call to a pure function is made once, before the loop; crcbench 107M → 2.2M, fixedbench 14.0M → 0.28M |
| [0173](0173-pure-attribute-and-read-only-libc.md) | **Accepted** — `pure-attr`: a function marked pure counts as pure, and the libc headers mark the read-only ones with `__z88dk_pure` |
| [0174](0174-pure-function-may-write-its-own-locals-through-pointers.md) | **Accepted** — `pure-local-stores`: a pure function may write its own local arrays through pointers that do not escape; interpbench z80 28.7M → 4.9M |
| [0175](0175-cse-alias-pick-compares-whole-pipelines.md) | **Accepted** — `cse-alias-pick`: both candidates go through bb-order, slot0 and DE re-arbitration before the size comparison; interpbench z80 -9.8 % ticks |
| [0176](0176-register-pair-word-forms.md) | **Accepted** — word compares, moves and subtracts between BC, the DE home and an index pair go half by half through A, and a written parameter is copied to a local so it can take a pair (m4gcd -9..-44% on every CPU) |
| [0177](0177-frame-array-walker-in-de.md) | **Accepted** — a walking pointer into a frame array lives in DE: `gen_lea` writes the address into DE, a dominated init outside bb0 is accepted, the byte store fuses to `ld (de),a`, and IVSR steps frame-address bases (m4memory -25%) |
| [0178](0178-shift-loop-value-in-de.md) | **Accepted** — `de-acc-retry` re-allocates without a rejected accumulator pick so a shift-and-test loop value can take DE (transactional: restored if no home lands); three DE-clean rules and an E byte read make the popcount loop `ld a,e / add hl,bc / ld hl,de:srl h:rr l:ex de,hl` (m4bitcount fp -10.4%) |
| [0179](0179-ivsr-multi-def-counter.md) | **Accepted** — `ivsr-anyinit`: a counter may have several defs before the loop when no other out-of-span def is on a cycle with the header; the preheader's last def is the start value. A relaxed counter steps a pointer only over a frame base and only with an LFTR-replaceable `<` test (stdcbench -6.2%/+32 B; corpus -18.6M ticks/-18 B). Validation fixes: a nested-loop counter update is not an initialiser (rle), and a DE pointer home must not admit a word store from a narrowed byte (maskstore/8085) |
| [0180](0180-index-home-across-smallc-fnptr-call.md) | **Accepted** — a plain smallc-ABI function-pointer call (`call l_jphl`) does not touch the spare index register, so an idx2 home survives it; only fastcall/`__sdcccall(1)` dispatch and far helpers block the home. Gate `--opt-disable=idx2-fnptr` |
| [0181](0181-de-home-on-no-index-cpus.md) | **Accepted** — a byte home in E/D yields to a higher-benefit word DE-home (gate `de-evict-byte`), and `ir_alloc` resets its DE-home pick/snapshot on re-entry (CD-counter narrowing) |
| [0182](0182-narrowed-byte-keeps-de-temp-pool.md) | **Accepted** — a narrowed `v & mask` byte feeding the next word ADD/SUB keeps the DE temp pool (written straight to E/D), `load_binop_operands` records its HL/DE cache reads for lazy spill, and a byte TOS RMW src zero-extends |
| [0183](0183-slot-sharing-mov-keeps-hl-across-passes.md) | **Accepted** — a width-4 slot-sharing MOV treats a coherent DEHL-cached source as a no-op and materialises a stale shared slot through C/B/E/D byte stores without clobbering HL, keeping both lazy-spill passes' HL cache belief identical |
| [0185](0185-dehl-loop-region.md) | A long held in DE:HL across a counted loop |
| [0186](0186-shift-carry-xor-fold.md) | Shift by one, xor a constant on the bit shifted out |
| [0187](0187-bc-hl-loop-region.md) | A BC word rides HL across a counted loop |
| [0188](0188-word-countdown-test.md) | `while (n--)` on a word in its frame slot |
| [0189](0189-render-size-estimator.md) | **Parked, not merged** — accurate render size estimate and no dead-slot add-back; on branch `80cc-frame-access` |
| [0190](0190-constant-count-copy-and-fill-loops.md) | A constant-count copy or fill loop becomes a block operation |
| [0191](0191-end-pointer-test-is-a-pick.md) | The end-pointer loop test is a pick: lower with and without it, keep the cheaper |
| [0192](0192-i64-in-place.md) | **Parked, not merged** — long long add/sub/and/or/xor on operand addresses |
| [0193](0193-park-a-byte-on-the-stack.md) | A byte spilled and read back once rides the stack (`push af` .. `pop hl`), also across a call |

Derived from the `*_PLAN.md` working notes: 0006 ← MULTICPU_IR, 0007 ← KIND_WIDTH,
0008 ← IVSR, 0009 ← the long-long/double accumulator design. Transient
per-optimisation plans (BC_PACK, PTRBENCH_*, the residency levers, MR_SQUASH,
REORG, the `*_BUG` post-mortems) stay as plans, not ADRs.

## Conventions

- **Status** of each ADR: Accepted / Superseded / Proposed / **Rejected**.
- A **Rejected** ADR records a lever that was measured and refused: what was
  tried, why it does not work, and what would have to change to reopen it. This
  is durable knowledge — it stops the same idea being rebuilt — but it is not a
  decision about how the compiler works, so it never changes the architecture
  the other ADRs describe. Keep it short, and link the evidence rather than
  quoting it.
- Performance figures for an **Accepted** decision live in commit messages,
  `BENCH_MATRIX.txt` and plan docs, **not in the ADR or in code comments** —
  they go stale, and the mechanism is what endures. State the shape of the
  result and point at the dated log section.
- `test/suites/BENCH_MATRIX.txt` is a single latest-snapshot table, not an
  append-only journal. Keep prior run notes in the local, untracked
  `test/suites/BENCH_MATRIX.history.txt` archive; do not stage it. Git history
  retains earlier committed snapshots. A matrix refresh replaces the committed
  table with one complete current result.
- **A refusal is the exception: keep the number that refused it.** In a
  **Rejected** ADR, and in a "refused in the same family" section of an
  accepted one, the regression IS the decision — `+1789 bytes` (ADR 0020),
  `+307 bytes` with four times as many cells larger as smaller (ADR 0024) —
  and a refutation whose number has been moved elsewhere is the one that gets
  re-attempted. Write the figure inline, with its matrix and both frame modes
  named, and say what would have to change to reopen it.
- Each residency feature is gated so the compiler is **byte-identical with it
  off** — see ADR 0004. New residency work should preserve that property.
