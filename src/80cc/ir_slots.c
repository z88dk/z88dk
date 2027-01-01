/*
 * ir_slots.c — frame-slot assignment for the IR lowerer.
 *
 * Split out of ir_lower.c (it touches only Func / VReg pools and the
 * ir_analysis use/def helpers — none of the lowerer's register-cache
 * state). ir_alloc decides which vregs need a slot (phys == IR_PR_SPILL);
 * this greedily coalesces non-interfering same-width spill vregs into
 * shared frame slots and sets f->vreg_spill_slot[] + f->frame_size.
 */

#include "ccdefs.h"
#include "ir_lower.h"
#include "ir_alloc.h"
#include "ir_analysis.h"

int opt_disabled(const char *name);
extern int  c_debug_adb_defc;   /* -debug: pin named-local slots (dedicated) */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

extern int c_framepointer_is_ix;   /* -1 = no frame pointer (sp mode) */

/* An IX-frame function put its hottest word at offset 0 (ir_slot0_fired); the
   lowerer then renders it again with ir_slot0_veto and keeps the smaller. */
int ir_slot0_fired;
int ir_slot0_veto;

/* Offset 0 goes to the word with the best  loop-weighted + K * static  access
   score. The loop weight alone hands the slot to a hot inner-loop variable
   even when a pointer used far more often sits just outside the loop; the
   static term lets that pointer win. K = 0 is the pure loop-weighted pick.
   `--opt-disable=slot0-weight` already drops the weight and leaves the count. */
static long slot0_static_k(void)
{
    /* Largest K that cost no ticks on the bench corpus in each mode. A larger K
       moves offset 0 to a pointer used many times outside the hot loop, which
       shrinks library code but slows loop-heavy kernels (lexbench, sieve). */
    if (c_framepointer_is_ix != -1) return 8;
    return (IS_808x() || IS_GBZ80()) ? 1 : 3;
}

/* True iff the sp+0 pop/push fastpath could ever fire in this function:
   sp-mode (no IX frame pointer, or one not actually used) AND a CPU
   without cheap sp-relative addressing (tos_pushpop_ok, defined in
   ir_lower.c). When false, seeding the hottest vreg at offset 0 buys
   nothing, so we leave the slot layout untouched. */
static int sp0_fastpath_possible(const Func *f)
{
    int fp_active = (c_framepointer_is_ix != -1) && !f->is_naked
                  && !f->uses_acc;
    /* In an IX frame the offset-0 slot pays only where `ld hl,(ix+d)` is the
       two-instruction synthetic: not on ez80, which has it natively. */
    if (ir_slot0_veto) return 0;
    if (fp_active && (opt_disabled("slot0-fp") || IS_EZ80())) return 0;
    return tos_pushpop_ok(f);
}

/* Natural-loop nesting depth per BB: for each back edge p->h (h <= p) the body
   is h plus every BB that reaches p without passing through h. */
static int *slot_loop_depths(const Func *f)
{
    int n = f->n_bbs;
    int *depth = calloc((size_t)(n > 0 ? n : 1), sizeof(int));
    char *in = calloc((size_t)(n > 0 ? n : 1), 1);
    int *stack = calloc((size_t)(n > 0 ? n : 1), sizeof(int));
    if (!depth || !in || !stack) { free(depth); free(in); free(stack); return NULL; }
    for (int p = 0; p < n; p++) {
        int ns = ir_bb_n_succ(&f->bbs[p]);
        for (int k = 0; k < ns; k++) {
            int h = ir_bb_succ_at(&f->bbs[p], k);
            if (h < 0 || h > p) continue;
            memset(in, 0, (size_t)n);
            in[h] = 1;
            int sp = 0;
            if (!in[p]) { in[p] = 1; stack[sp++] = p; }
            while (sp > 0) {
                int x = stack[--sp];
                for (int b = 0; b < n; b++) {
                    if (in[b]) continue;
                    int nb = ir_bb_n_succ(&f->bbs[b]);
                    for (int q = 0; q < nb; q++)
                        if (ir_bb_succ_at(&f->bbs[b], q) == x) {
                            in[b] = 1; stack[sp++] = b; break;
                        }
                }
            }
            for (int b = 0; b < n; b++) if (in[b]) depth[b]++;
        }
    }
    free(in); free(stack);
    return depth;
}

void ir_assign_slots(Func *f)
{
    free(f->vreg_spill_slot);
    f->vreg_spill_slot = calloc(f->n_vregs, sizeof(int));
    if (!f->vreg_spill_slot && f->n_vregs > 0) {
        fputs("ir_lower: out of memory in ir_assign_slots\n", stderr);
        abort();
    }

    /* Per-vreg "needs slot" decision is owned by ir_alloc.c: vregs with
       phys == IR_PR_SPILL go into the interference / coloring loop below;
       vregs with any register-pool assignment (IR_PR_HL / DE / BC /
       DEHL) get slot = -1 — the lowerer never reads them from memory. */
    int *needs_slot = calloc((size_t)f->n_vregs, sizeof(int));
    if (!needs_slot && f->n_vregs > 0) {
        fputs("ir_lower: out of memory in ir_assign_slots\n", stderr);
        abort();
    }
    for (int v = 0; v < f->n_vregs; v++)
        needs_slot[v] = ir_home_requires_slot(f, v);
    if (getenv("IR_SLOTWHY"))
        for (int v = 0; v < f->n_vregs; v++)
            if (needs_slot[v])
                fprintf(stderr, "SLOTWHY %s v%d width=%d phys=%d flags=%#x\n",
                        f->fn ? ir_sym_name(f->fn) : "?", v,
                        f->vregs[v].width,
                        f->vreg_to_phys ? ir_home_assigned(f, v) : -1,
                        f->vregs[v].flags);

    /* Spill-slot coalescing: per-op interference. Walk each BB
       backward from live_out, tracking live just AFTER each op; each
       def interferes with the after-op live set. Same-width only.
       Params and addr-taken vregs keep their own slots — the prologue
       depends on a fixed param location, escaped addresses can outlive
       the IR-visible lifetime. */
    const int n_vregs = f->n_vregs;
    const int row_words = (n_vregs + 31) / 32;
    uint32_t *interf = NULL;
    if (n_vregs > 0 && row_words > 0) {
        interf = calloc((size_t)n_vregs * row_words, sizeof(uint32_t));
        if (!interf) {
            fputs("ir_lower: out of memory (interf)\n", stderr);
            abort();
        }
    }
    #define INTERF_ROW(v)         (&interf[(v) * row_words])
    #define INTERF_SET(v1, v2)    do {                                       \
        if ((v1) != (v2)) {                                                  \
            INTERF_ROW(v1)[(v2) >> 5] |= (uint32_t)1 << ((v2) & 31);         \
            INTERF_ROW(v2)[(v1) >> 5] |= (uint32_t)1 << ((v1) & 31);         \
        }                                                                    \
    } while (0)

    /* Scratch live-set bitmap, one row of size n_vregs bits. */
    uint32_t *live = NULL;
    if (n_vregs > 0) {
        live = calloc((size_t)row_words, sizeof(uint32_t));
        if (!live) {
            fputs("ir_lower: out of memory (live)\n", stderr);
            abort();
        }
    }
    #define LIVE_GET(v)   ((live[(v) >> 5] >> ((v) & 31)) & 1)
    #define LIVE_SET(v)   (live[(v) >> 5] |=  (uint32_t)1 << ((v) & 31))
    #define LIVE_CLEAR(v) (live[(v) >> 5] &= ~((uint32_t)1 << ((v) & 31)))

    for (int b = 0; b < f->n_bbs; b++) {
        BB *bb = &f->bbs[b];
        /* An empty function has no vregs, so the live row was not allocated.
           memset(NULL, 0, 0) is undefined. */
        if (live && row_words)
            memset(live, 0, (size_t)row_words * sizeof(uint32_t));   /* live = live_out */
        if (bb->live_out) {
            for (int v = 0; v < n_vregs; v++) {
                if (ir_bitset_get((const BitSet *)bb->live_out, v))
                    LIVE_SET(v);
            }
        }
        /* Walk ops in reverse. At each op, `live` is the set of vregs
           live just AFTER the op. Each def conflicts with every vreg in
           the live set. Then update: live = (live - {defs}) ∪ {uses}. */
        for (int j = bb->n_ops - 1; j >= 0; j--) {
            Op *op = &bb->ops[j];
            int defs[2]; int nd = ir_op_defs(op, defs, 2);
            for (int k = 0; k < nd; k++) {
                int d = defs[k];
                if (d < 0 || d >= n_vregs) continue;
                uint32_t *drow = INTERF_ROW(d);
                for (int w = 0; w < row_words; w++) {
                    uint32_t live_w = live[w];
                    if (!live_w) continue;
                    drow[w] |= live_w;
                    /* Reflect: each set bit in live_w points to a vreg
                       v2; mark v2 → d. Walk bits in live_w. */
                    while (live_w) {
                        int bit = ir_ctz32(live_w);
                        int v2 = w * 32 + bit;
                        if (v2 != d)
                            INTERF_ROW(v2)[d >> 5] |=
                                (uint32_t)1 << (d & 31);
                        live_w &= live_w - 1;
                    }
                }
                LIVE_CLEAR(d);
            }
            int uses[16]; int nu = ir_op_uses(op, uses, 16);
            for (int k = 0; k < nu; k++) {
                int u = uses[k];
                if (u >= 0 && u < n_vregs) LIVE_SET(u);
            }
        }
    }
    /* A slot-backed byte home (PR_E/PR_D) lives in its register across the
       loop; the lowerer reloads it from this backing slot after any clobber.
       But the IR sees the home as DEAD between its SSA-temp redefinitions, so
       the packer would coalesce an unrelated temp into the home's slot —
       then a post-clobber reload reads that temp. Force the home to interfere
       with EVERY other slotted vreg so its backing slot is exclusive. */
    for (int v = 0; v < n_vregs; v++) {
        if (!f->vreg_to_phys) break;
        if (ir_home_assigned(f, v) != IR_PR_E && ir_home_assigned(f, v) != IR_PR_D)
            continue;
        for (int w = 0; w < n_vregs; w++)
            if (w != v) INTERF_SET(v, w);
    }
    /* Same exclusivity for the word DE-home's backing slot. */
    if (f->word_home_vreg >= 0 && f->word_home_vreg < n_vregs && f->vreg_to_phys
        && ir_home_assigned(f, f->word_home_vreg) == IR_PR_DE) {
        int v = f->word_home_vreg;
        for (int w = 0; w < n_vregs; w++)
            if (w != v) INTERF_SET(v, w);
    }
    free(live);
    #undef LIVE_GET
    #undef LIVE_SET
    #undef LIVE_CLEAR

    /* Hotness seed: the sp+0 pop/push fastpath (z80/z180/ez80/808x,
       sp-mode) only fires on the slot at frame offset 0, and ONLY when
       no pushes are outstanding (cur_sp_adjust==0 — otherwise the access
       falls back to the generic ld hl,N;add hl,sp path regardless of
       offset). So we score each spillable width-2 vreg by its count of
       *fastpath-eligible* accesses and seed the winner at offset 0.

       cur_sp_adjust is reloaded from the block's statement-critical
       entry depth (a saved interrupt word stays on the stack for the
       whole statement) and goes further nonzero between an arg push and
       its call, and between a long-stack push and its pop. We mirror
       that with a per-BB push-depth counter; accesses while depth>0 are
       not eligible and don't count. Non-interfering width-2 vregs still
       first-fit into offset 0 below — they get the fastpath too. */
    int hot = -1;
    if (n_vregs > 0 && sp0_fastpath_possible(f)) {
        long *use_cnt = calloc((size_t)n_vregs, sizeof(long));
        long *st_cnt  = calloc((size_t)n_vregs, sizeof(long));   /* unweighted */
        if (!use_cnt || !st_cnt) {
            fputs("ir_lower: out of memory (use_cnt)\n", stderr);
            abort();
        }
        int weighted = !opt_disabled("slot0-weight");
        int *ldepth = weighted ? slot_loop_depths(f) : NULL;
        /* Not on ez80: any slot is a cheap `ld hl,(hl)` there, so the call result
           moved off offset 0 costs more than the pointer gains (lexbench +2%). */
        int adj_ok = weighted && !IS_EZ80() && !opt_disabled("slot0-adjacent");
        int di_save = CPU_HAS_DI_SAVE();
        for (int b = 0; b < f->n_bbs; b++) {
            BB *bb = &f->bbs[b];
            /* Statement-critical words stay pushed for the whole block.
               `extra` is the transient pushes on top of them. A call pops
               only the transient arguments. */
            int base = (di_save && bb->crit_in > 0) ? bb->crit_in : 0;
            int extra = 0;
            long wt = 1;
            for (int d = 0; ldepth && d < ldepth[b] && d < 3; d++) wt *= 4;
            for (int j = 0; j < bb->n_ops; j++) {
                Op *op = &bb->ops[j];
                /* Accesses see the depth at op entry (any value loaded is
                   read before this op's own push, and a call reads its
                   slot args while the prior pushes are still live). */
                if (base == 0 && extra == 0) {
                    int tmp[16];
                    int nu = ir_op_uses(op, tmp, 16);
                    for (int k = 0; k < nu; k++)
                        if (tmp[k] >= 0 && tmp[k] < n_vregs) {
                            /* [slot0-adjacent] A call's result arrives in HL, and
                               the op right after the call reads its first operand
                               from there, not from the slot. Calls only: after
                               any other def the scorer's view of the stack (no
                               BC saves around calls) let a value read behind a
                               `push bc` take offset 0 from a loop counter
                               (divbench, predbench). */
                            if (adj_ok && j > 0 && bb->ops[j - 1].dst == tmp[k]
                                && (bb->ops[j - 1].kind == IR_CALL
                                    || bb->ops[j - 1].kind == IR_HCALL)
                                && op->src[0] == tmp[k])
                                continue;
                            use_cnt[tmp[k]] += wt; st_cnt[tmp[k]]++;
                        }
                    int nd = ir_op_defs(op, tmp, 16);
                    for (int k = 0; k < nd; k++)
                        if (tmp[k] >= 0 && tmp[k] < n_vregs) {
                            use_cnt[tmp[k]] += wt; st_cnt[tmp[k]]++;
                        }
                }
                switch (op->kind) {
                case IR_PUSH_ARG:       extra++; break;
                case IR_PUSH_DEHL_LONG: extra++; break;
                case IR_POP_DEHL_LONG:  if (extra > 0) extra--; break;
                case IR_CALL:           extra = 0; break;  /* pops pre-pushed args */
                case IR_CRITICAL_ENTER:
                    if (di_save) base++;
                    break;
                case IR_CRITICAL_LEAVE:
                    if (di_save && base > 0) base--;
                    break;
                default: break;
                }
            }
        }
        free(ldepth);
        /* Both width-2 (pop hl;push hl) and width-4 (pop hl;pop de;...)
           have a sp+0 fastpath; only one vreg can own offset 0. Score by
           raw clean-access count, width-2 and width-4 competing equally:
           a width-4 hit saves a bit more per access, but a width-2 slot
           at offset 0 is SHARED among all non-interfering width-2 vregs
           (so its value is really the sum of theirs) while width-4 there
           serves only width-4 vregs. Those roughly cancel, and raw count
           lets a dominant inner-loop accumulator (often the wide one) win
           offset 0 without displacing a hotter narrow var elsewhere. */
        long best = 0;
        for (int v = 0; v < n_vregs; v++) {
            if (!needs_slot[v]) continue;
            /* A register-resident value with a backing slot reads its register, not
               the stack: sp+0 buys it nothing. */
            if (weighted && f->vreg_to_phys && ir_home_assigned(f, v) != IR_PR_SPILL) continue;
            VReg *vr = &f->vregs[v];
            int width = (vr->width > 0) ? vr->width : 2;
            if (width != 2 && width != 4) continue;
            /* Skip pinned vregs: addr-taken liveness is under-approximated
               (escaped addresses outlive IR lifetime) so slot 0 must stay
               a normal shareable local slot. Params keep their own slots
               in pass 0 as before. */
            if (vr->flags & (IR_VREG_PARAM | IR_VREG_ADDR_TAKEN)) continue;
            long score = use_cnt[v] + slot0_static_k() * st_cnt[v];
            if (score > best) { best = score; hot = v; }
        }
        free(st_cnt);
        free(use_cnt);
    }

    if (hot >= 0 && (c_framepointer_is_ix != -1 || (IS_808x() && !opt_disabled("slot0-808x")))
        && !f->is_naked && !f->uses_acc)
        ir_slot0_fired = 1;

    /* Greedy slot allocator. slot_members[s] = bitmap of vregs in slot s.
       slot_width[s] = byte width. A new vreg can join slot s iff it
       doesn't interfere with any current member of s. */
    uint32_t *slot_members = NULL;
    int      *slot_width   = NULL;
    char     *slot_excl    = NULL;   /* slot holds a pinned (param/addr-taken)
                                        vreg → never share it: its live range
                                        is under-approximated (an escaped &v
                                        outlives the IR-visible lifetime; a
                                        param slot is fixed by the prologue) */
    int       slot_cap     = 0;
    int       slot_n       = 0;
    int       offset       = 0;
    #define SLOT_ROW(s) (&slot_members[(s) * row_words])

    /* Place the hot vreg first so it lands at offset 0. */
    if (hot >= 0 && row_words > 0) {
        int hot_w = (f->vregs[hot].width > 0) ? f->vregs[hot].width : 2;
        slot_cap = 16;
        slot_members = calloc((size_t)slot_cap * row_words, sizeof(uint32_t));
        slot_width   = malloc((size_t)slot_cap * sizeof(int));
        slot_excl    = calloc((size_t)slot_cap, sizeof(char));
        if (!slot_members || !slot_width || !slot_excl) {
            fputs("ir_lower: out of memory (slot tables)\n", stderr);
            abort();
        }
        slot_width[0] = hot_w;   /* hot is never pinned (see best-loop skip) */
        slot_n = 1;
        f->vreg_spill_slot[hot] = 0;
        offset = hot_w;
        SLOT_ROW(0)[hot >> 5] |= (uint32_t)1 << (hot & 31);
    }

    /* Pass 0: params and addr-taken — own slot each, vreg-id order.
       Pass 1: others — first-fit across existing same-width slots. */
    for (int pass = 0; pass < 2; pass++) {
        for (int v = 0; v < n_vregs; v++) {
            if (v == hot) continue;   /* already seeded at offset 0 */
            if (f->vregs[v].flags & IR_VREG_AUTOPUSH) continue;  /* placed at top below */
            if (!needs_slot[v]) {
                if (pass == 0) f->vreg_spill_slot[v] = -1;
                continue;
            }
            VReg *vr = &f->vregs[v];
            int is_pinned = (vr->flags & IR_VREG_PARAM)
                         || (vr->flags & IR_VREG_ADDR_TAKEN)
                         /* -debug: give every named local its own dedicated
                            slot (no first-fit sharing) so its ,B,1,d cdb
                            record is a stable, unambiguous frame offset across
                            its whole scope. */
                         || (c_debug_adb_defc && vr->sym != NULL);
            if ((pass == 0) != is_pinned) continue;

            int width = (vr->width > 0) ? vr->width : 2;
            int chosen = -1;

            if (pass == 1 && row_words > 0) {
                /* First-fit across same-width slots. A slot is compatible
                   if no member of the slot interferes with v. */
                uint32_t *vrow = INTERF_ROW(v);
                for (int s = 0; s < slot_n; s++) {
                    if (slot_width[s] != width) continue;
                    if (slot_excl[s]) continue;   /* pinned-vreg slot, never share */
                    uint32_t *srow = SLOT_ROW(s);
                    int conflict = 0;
                    for (int w = 0; w < row_words; w++) {
                        if (srow[w] & vrow[w]) { conflict = 1; break; }
                    }
                    if (!conflict) { chosen = s; break; }
                }
            }

            if (chosen < 0) {
                if (slot_n == slot_cap) {
                    slot_cap = slot_cap ? slot_cap * 2 : 16;
                    slot_members = realloc(slot_members,
                        (size_t)slot_cap * row_words * sizeof(uint32_t));
                    slot_width   = realloc(slot_width,
                        (size_t)slot_cap * sizeof(int));
                    slot_excl    = realloc(slot_excl,
                        (size_t)slot_cap * sizeof(char));
                    if ((!slot_members && row_words > 0) || !slot_width
                        || !slot_excl) {
                        fputs("ir_lower: out of memory (slot tables)\n",
                              stderr);
                        abort();
                    }
                    memset(slot_excl + slot_n, 0,
                           (size_t)(slot_cap - slot_n) * sizeof(char));
                    if (row_words > 0)
                        memset(SLOT_ROW(slot_n), 0,
                               (size_t)(slot_cap - slot_n) * row_words
                               * sizeof(uint32_t));
                }
                chosen = slot_n++;
                slot_width[chosen] = width;
                slot_excl[chosen]  = (pass == 0);   /* pinned vregs run in pass 0 */
                if (row_words > 0)
                    memset(SLOT_ROW(chosen), 0,
                           (size_t)row_words * sizeof(uint32_t));
                f->vreg_spill_slot[v] = offset;
                offset += width;
            } else {
                int off_acc = 0;
                for (int s = 0; s < chosen; s++) off_acc += slot_width[s];
                f->vreg_spill_slot[v] = off_acc;
            }
            /* Add v itself to slot membership (so future candidates check
               v's interference row). */
            SLOT_ROW(chosen)[v >> 5] |= (uint32_t)1 << (v & 31);
        }
    }

    /* sp-relative reach is short on gbz80 (`ld hl,sp+d`, d <= 127) and on the
       Rabbits and kc160 (`ld hl,(sp+n)`, n <= 255) and 8085 (`ldsi n`, n <= 255). A large frame object —
       a local buffer — placed first pushes every scalar slot out of reach, and
       each scalar access then costs `ld hl,N; add hl,sp`. In sp mode put the
       big slots last, so the scalars stay near sp. An IX frame is the other
       way round and already is: scalars sit nearest IX, the buffer far below.
       `--opt-disable=big-slots-last` keeps the first-fit order. */
    if (slot_n > 1 && row_words > 0 && c_framepointer_is_ix == -1
        && (IS_GBZ80() || IS_RABBIT() || IS_KC160() || IS_8085())
        && !opt_disabled("big-slots-last")) {
        int nbig = 0;
        for (int sl = 0; sl < slot_n; sl++)
            if (slot_width[sl] > 16) nbig++;
        if (nbig > 0 && nbig < slot_n) {
            int *noff = malloc((size_t)slot_n * sizeof(int));
            if (noff) {
                int cur = 0;
                for (int sl = 0; sl < slot_n; sl++)
                    if (slot_width[sl] <= 16) { noff[sl] = cur; cur += slot_width[sl]; }
                for (int sl = 0; sl < slot_n; sl++)
                    if (slot_width[sl] > 16) { noff[sl] = cur; cur += slot_width[sl]; }
                for (int sl = 0; sl < slot_n; sl++)
                    for (int v = 0; v < n_vregs; v++)
                        if ((SLOT_ROW(sl)[v >> 5] & ((uint32_t)1 << (v & 31)))
                            && f->vreg_spill_slot[v] >= 0)
                            f->vreg_spill_slot[v] = noff[sl];
                free(noff);
            }
        }
    }

    /* --opt-code-size: the first slots of the frame read cheaply. Offset 0 is
       `pop hl; push hl` (2 bytes) and offsets 2..8 are one `call l_gint<N>sp`
       (3 bytes) against 8 for the general walk. Put the word slots with the
       most accesses first, the hottest at offset 0, and keep everything else
       in its existing order behind them. Offsets are all the lowerer reads, so
       only the numbering changes. Pinned slots (params, address-taken) keep
       their order after the sorted words: their position is not mine to move.
       `--opt-disable=size-slot-order` keeps the first-fit order. */
    if (slot_n > 1 && row_words > 0 && c_framepointer_is_ix == -1
        && slot_size_helpers_ok(f) && !opt_disabled("size-slot-order")) {
        long *acc  = calloc((size_t)n_vregs, sizeof(long));
        long *sc   = calloc((size_t)slot_n, sizeof(long));
        int  *ord  = malloc((size_t)slot_n * sizeof(int));
        int  *noff = malloc((size_t)slot_n * sizeof(int));
        if (acc && sc && ord && noff) {
            for (int b = 0; b < f->n_bbs; b++)
                for (int j = 0; j < f->bbs[b].n_ops; j++) {
                    int tmp[16];
                    int nu = ir_op_uses(&f->bbs[b].ops[j], tmp, 16);
                    for (int k = 0; k < nu; k++)
                        if (tmp[k] >= 0 && tmp[k] < n_vregs) acc[tmp[k]]++;
                    int nd = ir_op_defs(&f->bbs[b].ops[j], tmp, 16);
                    for (int k = 0; k < nd; k++)
                        if (tmp[k] >= 0 && tmp[k] < n_vregs) acc[tmp[k]]++;
                }
            for (int sl = 0; sl < slot_n; sl++)
                for (int v = 0; v < n_vregs; v++)
                    if (SLOT_ROW(sl)[v >> 5] & ((uint32_t)1 << (v & 31)))
                        sc[sl] += acc[v];
            int no = 0;
            /* A 32-bit word at offset 0 has the 4-byte pop/pop form for both
               reads and writes, which saves more per access than a word does:
               when the hot pick above chose one, it keeps the slot. */
            int keep0 = (hot >= 0 && slot_width[0] == 4);
            if (keep0) ord[no++] = 0;
            int lo = no;
            /* word slots by score, stable (insertion sort: slot_n is small) */
            for (int sl = 0; sl < slot_n; sl++) {
                if (slot_width[sl] != 2 || slot_excl[sl]) continue;
                int at = no++;
                while (at > lo && sc[ord[at - 1]] < sc[sl]) { ord[at] = ord[at - 1]; at--; }
                ord[at] = sl;
            }
            for (int sl = 0; sl < slot_n; sl++)
                if (!(slot_width[sl] == 2 && !slot_excl[sl]) && !(keep0 && sl == 0))
                    ord[no++] = sl;
            int cur = 0;
            for (int i = 0; i < slot_n; i++) { noff[ord[i]] = cur; cur += slot_width[ord[i]]; }
            for (int sl = 0; sl < slot_n; sl++)
                for (int v = 0; v < n_vregs; v++)
                    if ((SLOT_ROW(sl)[v >> 5] & ((uint32_t)1 << (v & 31)))
                        && f->vreg_spill_slot[v] >= 0)
                        f->vreg_spill_slot[v] = noff[sl];
        }
        free(acc); free(sc); free(ord); free(noff);
    }

    /* Auto-push params (IR_AUTOPUSH_PARAM) sit at the TOP of the frame: the
       prologue materialises them with a `push` before the frame alloc, so they
       land just below the return address / saved IX. Assign them the highest
       offsets, after every other slot, each its own exclusive slot — offset
       `frame_size - width` maps to ix-2/ix-4 (fp) or SP+(frame_size-width) (sp),
       exactly where the push puts them. */
    for (int v = 0; v < n_vregs; v++) {
        if (!(f->vregs[v].flags & IR_VREG_AUTOPUSH)) continue;
        /* A width-1 autopush param is materialised by `push hl` (byte in L), so
           it occupies 2 stack bytes; its value sits at the slot base (low byte). */
        int w = f->vregs[v].width;
        int width = (w == 1) ? 2 : (w > 0 ? w : 2);
        f->vreg_spill_slot[v] = offset;
        offset += width;
    }
    f->frame_size = offset;

    #undef SLOT_ROW
    #undef INTERF_ROW
    #undef INTERF_SET
    free(slot_members);
    free(slot_width);
    free(slot_excl);
    free(interf);
    free(needs_slot);
}
