/*
 * ir_opt.h — IR-level optimisation passes.
 *
 * Run between ir_build and the analysis/allocator pipeline. Each pass
 * mutates a `Func *` in place.
 *
 * Decoupled from compiler internals — links against ir.c + ir.h only.
 */
#ifndef IR_OPT_H
#define IR_OPT_H

#include "ir.h"

/* Replace fixed-offset scalar fields of a non-escaping automatic struct with
 * mutable vregs. An escape, volatile access, unsupported width, or overlapping
 * view keeps that object in memory. --opt-disable=aggregate-promote opts out.
 * Returns the number of promoted fields. */
int ir_opt_promote_aggregate_fields(Func *f);

/* Store-to-load forwarding + redundant-load elimination + dead-store
 * elimination — the three sub-passes share one shadow table.
 *
 *   3a — IR_ST_MEM addr, %v; ... IR_LD_MEM addr → %t  becomes
 *        IR_MOV %t <- %v (LD_MEM dropped to a register move).
 *
 *   3b — IR_LD_MEM addr → %t1; ... IR_LD_MEM addr → %t2  becomes
 *        IR_MOV %t2 <- %t1 (second load dropped to a register move).
 *
 *   3c — IR_ST_MEM addr, %v1; ... IR_ST_MEM addr, %v2  with no
 *        memory-touching read of `addr` in between drops the first
 *        store outright. (Forwarded reads don't keep the first store
 *        alive — they read the vreg directly, not memory.)
 *
 * Invalidation: IR_CALL / IR_HCALL / IR_ASM wipe the shadow; a
 * non-matching IR_ST_MEM drops alias-risk entries; writes to a tracked
 * base or stored vreg drop the matching entry. Volatile ops are never
 * tracked.
 *
 * Tracks IR_MEM_SYM (sym+offset) and IR_MEM_VREG (base+offset). Per-BB
 * only — the table resets at each BB boundary.
 *
 * Returns the number of LD_MEM ops rewritten plus the number of
 * ST_MEM ops eliminated.
 */
int ir_opt_st2ld(Func *f);

/* Arithmetic CSE (roadmap #3d).
 *
 * Per-BB common-subexpression elimination over the deterministic
 * arithmetic / comparison op set. Tracks (kind, src0, src1, imm,
 * width) → dst-vreg per BB. When a later op matches an existing entry,
 * the op is rewritten to IR_MOV from the prior dst.
 *
 * Eligible ops:
 *   IR_ADD, IR_SUB, IR_AND, IR_OR, IR_XOR, IR_SHL, IR_SHR
 *   IR_NEG, IR_NOT
 *   IR_CONV_ZX, IR_CONV_SX, IR_CONV_TRUNC, IR_CONV_BYTE_TO_HIGH
 *   IR_ROTL, IR_ROTR
 *   IR_CMP_*  (EQ/NE/LT/LE/GT/GE plus unsigned variants)
 *
 * Not eligible:
 *   IR_INC, IR_DEC — aliased mutation, not pure-functional.
 *   IR_MOV, IR_LD_IMM, IR_LD_*, IR_ST_*, IR_LEA — no value-recomputation gain.
 *   IR_CALL, IR_HCALL, IR_ASM, IR_BR_*, IR_RET, IR_CRITICAL_* — control flow / side effects.
 *
 * Invalidation: any write to a vreg (op->dst, or IR_CALL/IR_HCALL's
 * ret_vreg) invalidates entries whose src0/src1/dst equal that vreg.
 * IR_ASM wipes the table (unknown clobbers). No cross-BB tracking.
 *
 * Returns the number of ops rewritten to IR_MOV.
 */
int ir_opt_cse(Func *f);
int ir_opt_known_branch(Func *f);
int ir_opt_enter_loop(Func *f);
extern int ir_cse_alias_fired, ir_cse_alias_veto;

/* Spatial address CSE (clustered array access, e.g. a stencil's a[k], a[k-1],
 * a[k+1]). Within a BB, memory accesses whose byte address is the same
 * base+index expression differing only by a compile-time constant are made to
 * share ONE computed anchor address, with the constant byte delta folded into
 * each access's mem.offset. The redundant address chains die in DCE.
 * Returns the number of accesses repointed. */
int ir_opt_lea_offset(Func *f);
int ir_opt_addr_cse(Func *f);

/* Loop-invariant code motion (roadmap #3e).
 *
 * Detects loops via back-edge scan (a successor with id ≤ current BB
 * id is a back-edge into a loop header). For each loop with a unique
 * natural pre-header (the header's only outside predecessor), hoists
 * invariant ops from the body to just before the pre-header's
 * terminator.
 *
 * Current scope: constant/address-load ops that are always invariant
 * regardless of source vregs:
 *   IR_LD_IMM, IR_LD_SYM, IR_LD_STR, IR_LEA
 * (LEA's source is a local whose address is computed as sp+slot — the
 *  computation is invariant across the function lifetime.)
 *
 * Skips: arithmetic ops (extension), loops with multiple outside
 * predecessors (would need a synthesised pre-header), volatile ops.
 *
 * No cross-loop hoisting: a vreg hoisted out of one loop isn't
 * re-hoisted to an outer loop's pre-header. Future work.
 *
 * Returns the number of ops hoisted.
 */
int ir_opt_licm(Func *f);
/* Hoist loop-invariant calls to pure functions out of loops (ir_opt.c). */
int ir_opt_licm_calls(Func *f);
/* ir_build.c: no effect on memory or the outside world (not even a frame store). */
int ir_op_effect_free(const Func *f, const Op *o);

/* Induction-variable strength reduction (roadmap #3f).
 *
 * For a natural loop with a unique pre-header and single latch, replaces
 * a recomputed indexed address `base + iv*scale` (the `SHL iv,s; ADD
 * base,t` an `a[i]`/`s[i].f` walk emits each iteration) with a stepped
 * pointer `p`: `p = base + K*scale` in the pre-header, `p += step*scale`
 * in the latch, every address use rewritten to `p`, the SHL/ADD NOPed.
 * The basic IV is left driving the exit test (no LFTR yet).
 *
 * Conservative — bails unless: the basic IV has one self-step in-loop
 * def + one LD_IMM pre-header init; the scale is 1 or a power of two; the
 * base is loop-invariant; the derived address is single-def, not
 * live-out, and every use is redirectable. `--opt-disable=ivsr` opts out.
 *
 * Runs after LICM (loops found, invariants hoisted so `base` is clearly
 * invariant) and before CSE/DCE (CSE dedups duplicate inits, DCE clears
 * the NOPed SHL/ADD). Returns the number of derived IVs reduced.
 */
int ir_opt_ivsr(Func *f);
int ir_opt_dead_loops(Func *f);  /* a loop that computes nothing is removed */
int ir_opt_ivsr_mul(Func *f);    /* counter * loop-invariant becomes a running sum */
int ir_opt_loop_blockop(Func *f); /* constant-count byte copy/fill loops become memcpy/memset */
int ir_opt_countdown(Func *f);   /* a loop index read only by its test counts down to zero */

/* sym_offset_fold and vreg_offset_fold live in the ir_match table as
   symoff / vregoff_sym / vregoff_imm / vregoff_idx;
   --opt-disable=pattern:symoff etc. */

/* pack_bytes (little-endian 4-lane byte-pack → width-4 LD_MEM) lives
   in the ir_match packbytes phase as `packbytes`;
   --opt-disable=pattern:packbytes. */

/* extract_byte (SHR/AND/TRUNC chains → IR_EXTRACT_BYTE) lives in the
   ir_match late phase as xbyte / xbyte_b0 / xbyte_shr;
   --opt-disable=pattern:xbyte etc. */

/* fuse_poststep (MOV+INC/DEC → IR_POSTSTEP) lives in the ir_match
   early phase as the `poststep` pattern;
   --opt-disable=pattern:poststep. */

/* Dead pure-op elimination: side-effect-free ops whose dst has zero
 * function-wide uses, iterated to a fixed point. Returns removals. */
int ir_opt_dce(Func *f);

/* Fold a &symbol RHS of an EQ/NE compare into a symbol-immediate operand
 * (Op.imm_sym), removing the LD_SYM materialisation. Run before DCE (which
 * reclaims the now-dead LD_SYM). Returns folds made. */
int ir_opt_sym_cmp_fold(Func *f);
int ir_opt_sym_addr_fold(Func *f);
int ir_opt_symidx_mem_late(Func *f);
int ir_opt_sym_deref_fold(Func *f);
int ir_opt_deref_offset(Func *f);
int ir_opt_store_chain(Func *f);
/* Rewrite AND(CONV_SX(x), full-source-mask) → CONV_ZX(x): the mask clears the
 * sign-extended bits, so the sign-extend is dead. Run before DCE. */
int ir_opt_conv_mask_fold(Func *f);
int ir_opt_narrow_load(Func *f);
int ir_opt_long_mask_byte(Func *f);

/* Remove basic blocks unreachable from the entry (bb 0). ir_build leaves
 * dead split/forwarding BBs behind; a dead BB whose id sits below its
 * successor forges a spurious back-edge, inflating the loop-depth /
 * back-edge scans that LICM and ir_alloc's residency picks depend on.
 * BFS from bb 0 over CFG successors (covers IR_SWITCH), free the dead BBs,
 * compact the array, and remap every stored BB id (succ[], branch
 * op->label, switch targets) + renumber bb->id to the new array index
 * (an invariant every id-indexed lowerer array relies on). Runs first so
 * every later pass sees a clean CFG. `--opt-disable=prune` opts out. Returns the
 * number of blocks removed. */
int ir_opt_prune_unreachable(Func *f);
/* Renumber the blocks into reverse postorder (predecessors before successors) when the
 * current order is not; see ir_opt.c. `--opt-disable=bb-order` opts out. */
int ir_opt_bb_order(Func *f);
extern int ir_bb_order_fired, ir_bb_order_veto;
extern int ir_lftr_fired, ir_lftr_veto;
/* Record in BB.trips the body count of each loop whose bound is a compile-time
 * constant (a counter set from a constant, stepped by a constant, tested against
 * a constant), before the strength reducers rewrite the test. Analysis only. */
int ir_opt_loop_trips(Func *f);
/* v = c ? K1 : K2 as a default load plus a conditional overwrite: the branched-to
 * arm's constant moves ahead of the test and the branch skips to the join.
 * `--opt-disable=const-diamond` opts out. Returns diamonds rewritten. */
int ir_opt_const_diamond(Func *f);
int ir_opt_shl_cxor(Func *f);
int ir_opt_shl_cxor_expr(Func *f);
/* 1 when src0 - src1 of this signed 16-bit compare provably cannot overflow, so the
 * sign of the difference is the answer. `--opt-disable=cmp-noovf` opts out. */
int ir_cmp_diff_fits(const Func *f, const Op *op);
int ir_opt_switch_unreachable(Func *f);

/* Byte-width narrowing: a promoted int binop (add/sub/and/or/xor/shl)
 * whose result is only truncated back to a byte is re-typed width-1 so
 * ir_lower emits the 8-bit-in-A form. `--opt-disable=narrow-byte` opts out.
 * Returns the number of ops narrowed. */
int ir_opt_narrow_byte(Func *f);
int ir_opt_byte_cleanup(Func *f);

/* [IR_CMPSIGN_PROBE] Inert: classify each signed compare by which
   non-negativity proof would let its 7-byte sign correction be dropped. */
void ir_opt_cmpsign_probe(Func *f);

/* Rewrite a signed compare to its unsigned counterpart where both operands are
   provably non-negative, dropping the 7-byte sign correction. Returns the
   number rewritten. */
int ir_opt_cmp_unsign(Func *f);

/* Compare two byte-valued operands as bytes: a zero-extended byte and a word
   temp defined only by byte constants. IR_OFF=cmp-byte-narrow opts out. */
int ir_opt_cmp_byte(Func *f);

/* Range-narrow a loop counter proven to fit [0,256) to a byte (width-1):
 * byte inc/dec step, 1-byte slot, int uses auto-widen. `--opt-disable=iv-narrow`
 * opts out. Returns the number of counters narrowed. */
int ir_opt_narrow_iv(Func *f);
int ir_opt_step_cmp(Func *f);
int ir_opt_const_local(Func *f);

/* Local (per-BB) copy propagation: rewrites src operands reading an
 * identity copy (MOV / same-width CONV_SX|ZX) to read the copy's source,
 * so the copy becomes dead (removed by a following DCE). Pairs with
 * narrow_byte, whose narrowed CONV operands are byte-identity copies that
 * would otherwise spill to a slot. Returns operands rewritten. */
int ir_opt_copy_prop(Func *f);
int ir_opt_copy_prop_global(Func *f);
int ir_opt_sink_trunc(Func *f);
int ir_opt_rotl_bitop(Func *f);
int ir_opt_fuse_bswap_store(Func *f);
int ir_opt_fuse_bswap_load(Func *f);
int ir_opt_rmw_narrow(Func *f);
int ir_opt_self_ops(Func *f);

/* Coalesce a single-use width-1 copy `d <- t` by folding t into d (renaming
 * every def of t to d, dropping the now-identity copy), so a char-ternary
 * update chain writes the byte-home accumulator directly instead of a temp
 * that the merge copies in. Guarded by a Chaitin interference check (single-
 * use alone is not sufficient). `--opt-disable=coalesce-copies` opts out. Run after
 * narrow_byte + copy_prop, before ir_alloc. Returns copies coalesced. */
int ir_opt_coalesce_copies(Func *f);
int ir_opt_shl_inplace(Func *f);   /* t = s << k; s = t OP imm  ->  s <<= k; s OP= imm */
int ir_opt_param_copy(Func *f);

/* Local (per-BB) constant folding + algebraic identity: track each vreg's
 * known constant and simplify `x op identity` (x+0, x-0, x|0, x^0, x&0,
 * x&all-ones, x<<0, x>>0, …) to a MOV or LD_IMM. Folds the `acc = 0;
 * acc op= …` idiom (e.g. `main`'s `res += f()`). Returns ops simplified. */
int ir_opt_const_fold(Func *f);
int ir_opt_bswap_fold(Func *f);
int ir_opt_shift_product_fold(Func *f);
int ir_opt_mulu32_const(Func *f);
int ir_opt_cond_inc(Func *f);

/* Reassociate a reduction's left-leaning add-tree (`acc += x0+x1+…+xk`)
   into k+1 direct accumulates `acc += xi`, in place (no op insertion). Frees
   the accumulator to stay in the word DE-home — the tree form computes the
   sub-sums through DE/HL, blocking residency. Gated on c_word_resident
   (inert when off ⇒ byte-identical). Returns chains reassociated. */
int ir_opt_reassoc_reduction(Func *f);

/* Coalesce a left-leaning reduction chain `s=((s+a)+b)+c` (through single-use
   spine temps) back into in-place `s=s+a; s=s+b; s=s+c`, so word_acc can DE-home
   the accumulator. Gated on c_word_resident. */
int ir_opt_reduce_coalesce(Func *f);

/* long_inc_mhl (the long (*p)++ triple → HCALL l_long_inc_mhl) lives
   in the ir_match table as `incmhl`; --opt-disable=pattern:incmhl. */

/* fuse_mov (producer + single-use MOV → producer writes the MOV's
   dst) lives in the ir_match early phase as the `movfuse` pattern;
   --opt-disable=pattern:movfuse. */

/* Clear IR_CALL / IR_HCALL ret_vregs that have zero function-wide
   uses (discarded results, e.g. bare `printf(...)`). Kills the
   post-call store and the result's frame slot. Returns the number
   of calls cleaned. */
int ir_opt_drop_dead_ret(Func *f);

/* [tail-forward] A call in tail position whose arguments are the function's own
   trailing parameters, in order and unmodified, becomes a jump: the incoming
   argument words are already the callee's, and the caller pops them once. See
   ir_opt.c. Returns the number of calls turned into jumps. */
int ir_opt_tail_forward(Func *f);

/* RPN-style stack preservation for long DEHL.
 *
 * For each BB, find a width-4 vreg whose def is followed by
 * DEHL-clobbering ops before its consumer. Insert IR_PUSH_DEHL_LONG
 * after the def and IR_POP_DEHL_LONG before the use; the lowerer
 * swaps the implicit slot-spill for `push de; push hl` (~80T saved
 * per intermediate long) and tracks cur_sp_adjust through intervening
 * sp-relative slot reads.
 *
 * MVP — non-overlapping single-level pushes only:
 *   - dst width 4
 *   - function-wide use_count == 1
 *   - use in same BB, ≥ 2 ops after def
 *   - no branches/calls between def and use
 *   - producer kind in {LD_MEM, ADD/SUB/AND/OR/XOR, SHL/SHR,
 *     NEG/NOT, MOV, CONV_ZX/SX} (all call store_dehl_finalize)
 *   - consumer consumes via DEHL (ADD/SUB/AND/OR/XOR/SHL/SHR/
 *     NEG/NOT/ST_MEM/PUSH_DEHL_LONG)
 *   - non-overlapping with any previously-kept candidate
 *
 * Returns the number of (def, use) pairs annotated.
 */
/* allow_regular is false in SP mode: retain only the call-crossing fusion,
   whose stack save is profitable even where the broader long-push pass is
   not. */
int ir_opt_commute_widen(Func *f);
int ir_opt_insert_long_pushes(Func *f, int allow_regular);

/* fold_imm_conv lived here until it became the ir_match table's
   `immconv` pattern (LD_IMM + CONV_* → re-width'd LD_IMM); disable
   with --opt-disable=pattern:immconv. */

/* fuse_rotl (the ROTATE_LEFT triple → IR_ROTL) lives in the ir_match
   table as the `rotl` pattern; disable with --opt-disable=pattern:rotl. */

#endif /* IR_OPT_H */
