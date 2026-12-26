/* ir_lower_analysis.inc.c — part of ir_lower.c, #included (single TU). Do not compile standalone. */

/* The single op that USES vreg v, or NULL if v has zero or multiple uses.
   Whole-function scan (uses via ir_op_uses). */
static const Op *find_unique_use(const Func *f, int v)
{
    const Op *found = NULL;
    if (v < 0 || v >= f->n_vregs) return NULL;
    for (int i = 0; i < f->n_bbs; i++) {
        const BB *bb = &f->bbs[i];
        for (int j = 0; j < bb->n_ops; j++) {
            int u[16];
            int nu = ir_op_uses(&bb->ops[j], u, (int)(sizeof u / sizeof u[0]));
            for (int k = 0; k < nu; k++)
                if (u[k] == v) {
                    if (found && found != &bb->ops[j]) return NULL;
                    found = &bb->ops[j];
                }
        }
    }
    return found;
}

/* Max BB id in the natural loop of back-edge latch->header: the header plus
   every block that can reach the latch without passing through the header
   (backward reachability over preds). Returns latch's id if any body block is
   numbered below the header (that block would sit outside a [header..hi] span
   — reject by not widening, leaving the caller's conservative latch-id hi).
   Used to widen a residency span past a diamond arm numbered above the latch. */
static int natural_loop_max_id(const Func *f, int header, int latch,
                               const int *bb_alias)
{
    int n = f->n_bbs;
    if (n <= 0 || header < 0 || latch < 0) return latch;
    char *body = calloc((size_t)n, 1);
    int *stk = malloc((size_t)n * sizeof(int));
    if (!body || !stk) { free(body); free(stk); return latch; }
    int sp = 0;
    body[header] = 1;
    if (latch != header) { body[latch] = 1; stk[sp++] = latch; }
    while (sp > 0) {
        int x = stk[--sp];
        for (int p = 0; p < n; p++) {              /* preds of x */
            if (body[p]) continue;
            const BB *pb = &f->bbs[p];
            int pns = ir_bb_n_succ(pb), is_pred = 0;
            for (int s = 0; s < pns; s++) {
                int sid = ir_bb_succ_at(pb, s);
                if (sid < 0 || sid >= n) continue;
                if (bb_alias && bb_alias[sid] >= 0) sid = bb_alias[sid];
                if (sid == x) { is_pred = 1; break; }
            }
            if (is_pred) { body[p] = 1; stk[sp++] = p; }
        }
    }
    int hi = latch, bad = 0;
    for (int b = 0; b < n; b++) {
        if (!body[b]) continue;
        if (b < header) { bad = 1; break; }        /* body below header — bail */
        if (b > hi) hi = b;
    }
    free(body); free(stk);
    return bad ? latch : hi;
}

static void compute_home_region(const Func *f, int home,
                                const int *bb_alias, int *out_lo, int *out_hi)
{
    *out_lo = -1; *out_hi = -1;
    if (home < 0 || home >= f->n_vregs || f->n_bbs <= 0) return;

    /* Examine each back-edge's loop span [header..latch] INDEPENDENTLY (a
       union would merge disjoint loops and pull in unrelated dirty blocks).
       The latch's target is alias-resolved so a trampoline header maps to the
       real header. Pick the WIDEST all-DE-clean span with the home live-in at
       its header; spans over-reaching into a dirty block fail validation. */
    int best_lo = -1, best_hi = -1, best_w = -1;
    for (int i = 0; i < f->n_bbs; i++) {
        const BB *bb = &f->bbs[i];
        int ns = ir_bb_n_succ(bb);
        for (int s = 0; s < ns; s++) {
            int sid = ir_bb_succ_at(bb, s);
            if (sid < 0 || sid >= f->n_bbs) continue;
            if (bb_alias && bb_alias[sid] >= 0) sid = bb_alias[sid];
            if (sid > i) continue;                 /* forward edge */
            int lo = sid, hi = i;
            if (lo < 0 || hi >= f->n_bbs || lo > hi) continue;
            /* Extend hi to cover the whole natural-loop body: a diamond's
               else-arm (or any body block) can be numbered ABOVE the latch
               (merge/latch id < arm id), so the contiguous [sid..latch] span
               would exclude it and residency would break at the merge. Widen
               to the max id of blocks that reach the latch without passing the
               header; home_span_valid then vets every block in [lo,hi] (incl.
               any non-loop interloper, which must be DE-clean too). */
            int nat_hi = natural_loop_max_id(f, lo, i, bb_alias);
            if (nat_hi > hi) hi = nat_hi;
            if (hi - lo <= best_w) continue;       /* not wider than best */
            if (!home_span_valid(f, home, lo, hi))
                continue;
            /* The leaving-edge entry-flush captures the exit value only if the
               source BB doesn't redefine the home before the exit branch.
               Reject the span if any region-leaving-edge source writes it AND
               the home is still LIVE at the leaving target — if it's dead
               there (e.g. strcpy's `*d++`/`*s++` pointers, dead after the
               loop), the flushed value is never read, so a mid-block redef is
               harmless and the region is admissible. */
            int exit_bad = 0;
            for (int b = lo; b <= hi && !exit_bad; b++) {
                const BB *eb = &f->bbs[b];
                int redefs_home = 0;
                for (int j = 0; j < eb->n_ops && !redefs_home; j++) {
                    int defs[8];
                    int nd = ir_op_defs(&eb->ops[j], defs, 8);
                    for (int k = 0; k < nd; k++)
                        if (defs[k] == home) { redefs_home = 1; break; }
                }
                if (!redefs_home) continue;
                int ns2 = ir_bb_n_succ(eb);
                for (int s2 = 0; s2 < ns2 && !exit_bad; s2++) {
                    int t = ir_bb_succ_at(eb, s2);
                    if (t < 0 || t >= f->n_bbs) continue;
                    if (bb_alias && bb_alias[t] >= 0) t = bb_alias[t];
                    if (t >= lo && t <= hi) continue;        /* stays in region */
                    /* Leaving edge whose source redefined the home. The
                       dead-at-target relaxation is scoped to the loop-regalloc
                       pointer home (de_home_is_ptr) so the default-on general
                       DE-home keeps its exact prior (strict) admission — a
                       redef on a leaving edge always rejects there, preserving
                       gate-off byte-identity. */
                    const BB *tb = &f->bbs[t];
                    int dead_exit_ok = (f->de_home_is_ptr
                                        || !opt_disabled("dehome-dead-exit")) ? 1 : 0;
                    if (!dead_exit_ok
                        || (tb->live_in
                            && ir_bitset_get((const BitSet *)tb->live_in, home)))
                        exit_bad = 1;
                }
            }
            if (exit_bad)
                continue;
            best_lo = lo; best_hi = hi; best_w = hi - lo;
        }
    }
    *out_lo = best_lo; *out_hi = best_hi;
}

/* Load src[0]→HL and src[1]→DE in the order that doesn't clobber HL.
   Caller can then emit a binary op on HL,DE.

   Four cases:
   1. src[1] == -1: literal-fold — RHS is op->imm, emit `ld de,K`.
   2. cache hit on src[0]: preserve-HL load for src[1]'s slot.
   3. cache hit on src[1] (and not src[0]): swap into DE via `ex de,hl`
      (1 instr) then frame-load src[0], saving load_to_de's 6-instr frame
      load. Common case: a prior binop's result (HL-cached) is the next
      binop's RHS (e.g. `crc ^= shifted`).
   4. default: load_to_de(src[1]) (clobbers HL), then load_to_hl(src[0]).
*/
static void load_binop_operands(FILE *out, const Func *f, const Op *op)
{
    if (op->src[1] < 0) {
        /* Literal RHS — doesn't touch HL. */
        load_to_hl(out, f, op->src[0]);  /* no-op on HL hit; records cacheread */
        if (op->imm_sym) {
            /* Folded &symbol immediate (ir_opt_sym_cmp_fold): a link-time
               constant address, DE := imm_sym + imm(offset). */
            const char *pfx = ir_sym_prefix(op->imm_sym);
            if (op->imm)
                emit(out, "ld\tde,%s%s+%lld", pfx, ir_sym_name(op->imm_sym),
                     (long long)op->imm);
            else
                emit(out, "ld\tde,%s%s", pfx, ir_sym_name(op->imm_sym));
        } else {
            emit(out, "ld\tde,%lld", (long long)op->imm);
        }
        invalidate_de_cache();
        return;
    }
    /* Both operands are rematerialisable constants (LD_IMM/LD_SYM): recompute
       each straight from its own remat def — HL=src0, DE=src1 — bypassing the
       hl_has/de_has cache logic below. Two distinct remat vregs can share a
       (colliding/unwritten) slot or a collapsed cache belief; a slot/cache read
       then returns the WRONG operand (`&a - &b` lowering to `a - a`).
       Rematerialising is the same cost as a slot/cache read
       for a constant, so no loss, and it is unconditionally correct. */
    if (g_hc.remat_def && op->src[0] >= 0 && op->src[1] >= 0
        && op->src[0] < f->n_vregs && op->src[1] < f->n_vregs
        && g_hc.remat_def[op->src[0]] && g_hc.remat_def[op->src[1]]) {
        emit_remat_word(out, f, op->src[1], "de");
        cache_de(op->src[1]);
        hl_about_to_change(op->src[0]);   /* HL about to be overwritten */
        emit_remat_word(out, f, op->src[0], "hl");
        return;
    }
    /* Commutative op whose NON-constant operand is already in HL and whose OTHER
       operand is a rematerialisable constant (immediate / symbol address): put the
       constant straight in DE (`ld de,K` / `ld de,&sym`). add/and/or/xor is
       symmetric (src1+src0 == src0+src1), so this replaces `ex de,hl; ld hl,&arr;
       add hl,de` with `ld de,&arr; add hl,de` — the base+index address math. Gated
       on hl_has(other): only fires when the constant is NOT the HL operand (else
       the existing paths, which keep HL and load the other into DE, are already
       optimal — firing here would needlessly reload). */
    if (op_is_commutative(op->kind) && g_hc.remat_def) {
        int cst = -1;
        if (hl_has(op->src[1]) && op->src[0] >= 0 && op->src[0] < f->n_vregs
            && g_hc.remat_def[op->src[0]])
            cst = op->src[0];
        else if (hl_has(op->src[0]) && op->src[1] < f->n_vregs
                 && g_hc.remat_def[op->src[1]])
            cst = op->src[1];
        if (cst >= 0) {
            /* The other operand is being served straight out of HL with no
               slot read — same as any other cache hit, this must be recorded
               or the dead-store pass conservatively assumes a reload and
               keeps an unneeded spill/park alive for it (missed in both
               branches below: neither used to call this). */
            int other = (cst == op->src[0]) ? op->src[1] : op->src[0];
            ss_note_cache_read(f, other);
            /* A frame-address remat recomputes through HL, so it cannot be sent
               to DE while HL still holds the other operand — doing so left both
               registers holding the address (`&loc[i]` became `&loc + &loc`).
               The op is commutative, so swap the roles instead: park the HL
               operand in DE and rematerialise into HL. */
            if (remat_word_clobbers_hl(f, cst)) {
                emit_ex_de_hl(out);
                swap_hl_de_caches();
                hl_about_to_change(cst);
                emit_remat_word(out, f, cst, "hl");
                cache_hl(cst);
                cache_de(other);
                return;
            }
            emit_remat_word(out, f, cst, "de");     /* constant straight into DE */
            cache_de(cst);
            return;
        }
    }
    if (hl_has(op->src[0])) {
        /* HL still holds src[0] from the previous op. Preserve it. */
        ss_note_cache_read(f, op->src[0]);
        load_to_de_preserve_hl(out, f, op->src[1]);
        cache_de(op->src[1]);
        return;
    }
    if (hl_has(op->src[1])) {
        /* HL holds src[1] (the would-be DE-operand). If it is the
           pending spill, flush it — store_hl writes the slot AND leaves
           it in DE, the swap's intent. */
        ss_note_cache_read(f, op->src[1]);
        if (L.lazy_spill_on && L.pending_spill_v == op->src[1]) {
            pending_spill_flush();   /* DE := src1, slot written, HL junk */
            cache_de(op->src[1]);
            load_to_hl(out, f, op->src[0]);
            return;
        }
        /* Swap into DE (HL↔DE). After: DE has src[1], HL has whatever DE
           held — caller wants src[0] in HL, so reload it. */
        emit_ex_de_hl(out);
        swap_hl_de_caches();
        load_to_hl(out, f, op->src[0]);
        return;
    }
    if (de_has(op->src[1])) {
        /* DE-cache hit: just load src[0] into HL. */
        ss_note_cache_read(f, op->src[1]);
        load_to_hl(out, f, op->src[0]);
        return;
    }
    if (de_has(op->src[0])) {
        /* HL here holds neither src — if a spill is pending it is an
           UNRELATED vreg, and store_hl's `ex de,hl` would clobber DE
           (=src0). Resolve it (flush/discard), then rebuild both
           operands from scratch since the src0 DE-cache may be gone. */
        if (L.lazy_spill_on && L.pending_spill_v >= 0) {
            pending_spill_resolve();
            invalidate_de_cache();
            load_to_de(out, f, op->src[1]);
            cache_de(op->src[1]);
            load_to_hl(out, f, op->src[0]);
            return;
        }
        /* DE has src[0], want it in HL: ex de,hl moves it, then load src[1]
           into DE. load_to_de uses HL as scratch, so use the HL-preserving
           push/pop variant. */
        ss_note_cache_read(f, op->src[0]);
        emit_ex_de_hl(out);
        swap_hl_de_caches();
        load_to_de_preserve_hl(out, f, op->src[1]);
        cache_de(op->src[1]);
        return;
    }
    load_to_de(out, f, op->src[1]);  /* DE = src[1]; trashes HL */
    cache_de(op->src[1]);
    load_to_hl(out, f, op->src[0]);  /* HL = src[0]; preserves DE */
}

/* Call after an op that defines a vreg and leaves the value in HL.
   The next op can use the cache if its src[0] matches. */
static void cache_hl(int vreg)
{
    hl_about_to_change(vreg);
}

static int  bc_has(int v);
static void cache_bc(int v);
static void invalidate_bc_cache(void);

/* Sole choke point for an HL clobber/load. When a width-2 spill is pending
   in HL and HL is about to take a different tenant, resolve it (flush if
   live, discard if dead) BEFORE the physical clobber. The `!= v_new` guard
   lets a def re-advertise its own dst, or a carry re-assert the same vreg,
   without spuriously flushing. */
static void hl_about_to_change(int v_new)
{
    if (L.lazy_spill_on && L.pending_spill_v >= 0 && L.pending_spill_v != v_new)
        pending_spill_resolve();
    L.rs.hl = v_new;
    belief_line[0] = verify_nlines;
    L.cur_hl_addr_off = -1;    /* HL no longer holds a cached slot address */
}

/* HL now holds v's slot address (after `ld hl,off;add hl,sp`): set the
   address belief, clear the value one. Not via hl_about_to_change (that
   clears the address belief). Pending spill already resolved (addr ⇒ none). */
static void cache_hl_slot_addr(const Func *f, int v)
{
    L.rs.hl = -1;
    L.cur_hl_addr_off = slot_off(f, v);
}

/* A bare `pop hl` restores an HL some emitter pushed to PRESERVE it across a
   region. Whatever address belief the region established inside itself is
   discarded by the pop — HL now holds the pushed value again — and nothing
   restores the belief that was live before the push. Clearing is the safe
   approximation: it can only cost a recompute, never read a bogus pointer.
   This was the vm1 maskbench/queenbench/searchbench WRONG-ANSWER class; the
   story is in adr/0069. Callers that genuinely keep an address in HL
   re-establish it right after. */
static void emit_pop_hl(FILE *out)
{
    emit(out, "pop\thl");
    L.cur_hl_addr_off = -1;
}

/* Every `ex de,hl` moves whatever HL held into DE. There is no DE-address
   belief, so an HL slot-address belief cannot survive the swap — and unlike a
   VALUE belief (rs.hl, which hl_about_to_change handles) nothing else clears
   it. Route the swap through here so the belief dies with it.

   This was latent: before the word paths published addresses, no `ex de,hl`
   happened to follow a live one. It surfaced as a vm1 WRONG on maskbench —
   `store_hl` published "HL = &slot+1", the caller swapped the value back into
   HL, and the stale belief rode a push/pop and then the cross-BB carry into a
   branch target, where it became `dec hl` from a bogus base. */
static void emit_ex_de_hl(FILE *out)
{
    emit(out, "ex\tde,hl");
    L.cur_hl_addr_off = -1;
    L.rs.dehl = -1;          /* DE no longer holds the long's high half */
}

/* As cache_hl_slot_addr, but for an address that is not a slot base: the
   word store leaves HL on the slot's HIGH byte, which is a perfectly good
   reuse source for the next access. Offsets are canonical (no cur_sp_adjust)
   — a slot's absolute address is fixed for the function's lifetime. */
static void cache_hl_addr_off(int canon_off)
{
    L.rs.hl = -1;
    L.cur_hl_addr_off = canon_off;
}

/* Materialize a canonical frame address into HL for an sp-rel access of ANY
   width, reusing a cached slot address: exact → nothing; near → inc/dec hl
   (preserves A); else ld hl,off;add hl,sp. Cold path clobbers HL → caller
   resolves any pending spill first. Updates the cache.

   The reuse survives sp moves: a frame slot's ABSOLUTE address is fixed for
   the function's lifetime (mid-function pushes allocate temporaries BELOW the
   frame, they don't move the slots), so HL keeps pointing at the same slot
   across a push/pop and the canonical-offset delta below is sp-independent.
   Only a CLOB_HL (invalidate_hl_cache / a call / a BB boundary) kills it. */
static void emit_slot_addr_off(FILE *out, const Func *f, int canon_off)
{
    if (L.cur_hl_addr_off >= 0) {
        int d = canon_off - L.cur_hl_addr_off;
        /* inc/dec hl (6T z80 / 5-6T 808x) beats the 21T/4B `ld hl,nn;add
           hl,sp` for deltas ≤3. gbz80's recompute is the 12T/2B `ld hl,sp+d`
           and its inc hl is 8T, so only delta 1 wins there. gbz80 is the
           only target lacking ex de,hl → use that as the discriminator. */
        int cap = (!IS_GBZ80()) ? 3 : 1;
        if (d == 0) return;                       /* exact hit */
        if (d >= 1 && d <= cap) {
            while (d-- > 0) emit(out, "inc\thl");
            cache_hl_addr_off(canon_off);
            return;
        }
        if (d <= -1 && d >= -cap) {
            while (d++ < 0) emit(out, "dec\thl");
            cache_hl_addr_off(canon_off);
            return;
        }
    }
    emit(out, "ld\thl,%d", canon_off + L.cur_sp_adjust);
    emit(out, "add\thl,sp");
    cache_hl_addr_off(canon_off);
}

/* Slot-base form — the original byte-access entry point. */
static void emit_byte_slot_addr(FILE *out, const Func *f, int v)
{
    emit_slot_addr_off(out, f, slot_off(f, v));
}

/* Spill a dirty slot-backed byte home (E/D) to its slot, leaving the register
   unchanged (value now in both → clean). No-op for a clean/slotless/absent
   home. Clobbers HL in sp-mode. Called before any DE-clobbering op and at
   every BB end so the slot is coherent. */
static void byte_home_flush(FILE *out, const Func *f)
{
    int v = L.cur_de_byte_home_vreg;
    if (v < 0 || !L.cur_de_byte_home_dirty) return;
    PhysReg pr = byte_home_phys(f, v);
    if (!byte_home_slotbacked(pr)) return;
    const char *r = byte_home_reg(pr);
    if (fp_active(f)) {
        int ix_off = slot_ix_off(f, v);
        if (fp_offset_fits(ix_off)) {
            emit(out, "ld\t(%s%+d),%s", frame_reg(), ix_off, r);
            L.cur_de_byte_home_dirty = 0;
            return;
        }
    }
    /* sp-mode: slot-address math clobbers HL (not E/D, so `r` survives).
       Resolve pending HL spill + drop HL value cache. PRESERVE the A-cache:
       the flush never touches A, but the triggering dirty op may still read a
       cache_a'd temp; invalidate_hl_cache clears A, so save/restore it. */
    pending_spill_resolve();
    invalidate_hl_keep_a();
    emit_byte_slot_addr(out, f, v);
    emit(out, "ld\t(hl),%s", r);
    L.cur_de_byte_home_dirty = 0;
}


/* Load the slot-backed home into its register (E/D) at a resident-loop
   preheader exit so the header can assert residency: the preheader's home def
   may have been clobbered (e.g. an `end = base+len` add hl,de after init),
   leaving the home only in its coherent slot. Returns 1 on success, 0 if it
   couldn't be done without clobbering a live carry (caller then leaves
   residency unasserted → per-iteration reload, still correct). */
static int rehome_byte_home(FILE *out, const Func *f)
{
    int v = L.cur_func_ehome;
    if (v < 0 || v >= f->n_vregs) return 0;
    PhysReg bh = byte_home_phys(f, v);
    if (!byte_home_slotbacked(bh)) return 0;
    if (L.cur_de_byte_home_vreg == v) return 1;          /* already resident */
    const char *r = byte_home_reg(bh);
    if (fp_active(f)) {
        int off = slot_ix_off(f, v);
        if (!fp_offset_fits(off)) return 0;
        emit(out, "ld\t%s,(%s%+d)", r, frame_reg(), off);  /* ld e,(ix+d) */
    } else {
        /* sp-mode needs HL for the slot address. Preserve HL with push/pop —
           it may carry a value into the loop. Offset adds 2 for the push
           lowering sp; the pop restores HL exactly, so cache beliefs hold. */
        emit(out, "push\thl");
        emit(out, "ld\thl,%d", slot_off(f, v) + L.cur_sp_adjust + 2);
        emit(out, "add\thl,sp");
        emit(out, "ld\t%s,(hl)", r);                /* ld e,(hl) */
        emit_pop_hl(out);
    }
    byte_home_note(v);
    L.cur_de_byte_home_dirty = 0;                         /* loaded from coherent slot */
    return 1;
}

/* Flush the word DE-home (the running sum, in DE) to its 2-byte backing slot
   so the slot is coherent for a read / return / cross-BB reload. Mirror of
   byte_home_flush, but writes both bytes (E=low, D=high). DE is preserved. */
static void word_home_flush(FILE *out, const Func *f)
{
    int v = L.cur_de_byte_home_vreg;
    if (v < 0 || v != g_hc.func_whome || !L.cur_de_byte_home_dirty) return;
    if (fp_active(f)) {
        int ix_off = slot_ix_off(f, v);
        if (fp_offset_fits(ix_off) && fp_offset_fits(ix_off + 1)) {
            emit(out, "ld\t(%s%+d),e", frame_reg(), ix_off);
            emit(out, "ld\t(%s%+d),d", frame_reg(), ix_off + 1);
            L.cur_de_byte_home_dirty = 0;
            return;
        }
    }
    /* sp-mode: slot-address math clobbers HL (DE, the value, is untouched).
       Preserve the A-cache — the triggering op may still read a cache_a'd
       temp; invalidate_hl_cache clears A. */
    /* A slotless value riding HL (a POSTSTEP result about to be tested) must
       survive the flush: save HL around the address math. */
    if (L.rs.hl >= 0 && L.rs.hl < f->n_vregs && f->vreg_to_phys
        && ir_home_assigned(f, L.rs.hl) == IR_PR_HL && !opt_disabled("flush-keep-hl")) {
        emit(out, "push\thl");
        emit(out, "ld\thl,%d", slot_off(f, v) + L.cur_sp_adjust + 2);
        emit(out, "add\thl,sp");
        emit(out, "ld\t(hl),e");
        emit(out, "inc\thl");
        emit(out, "ld\t(hl),d");
        emit_pop_hl(out);
        L.cur_de_byte_home_dirty = 0;
        return;
    }
    pending_spill_resolve();
    invalidate_hl_keep_a();
    emit(out, "ld\thl,%d", slot_off(f, v) + L.cur_sp_adjust);
    emit(out, "add\thl,sp");
    emit(out, "ld\t(hl),e");
    emit(out, "inc\thl");
    emit(out, "ld\t(hl),d");
    L.cur_de_byte_home_dirty = 0;
}

/* Word DE-home region-exit flush — emitted ONCE at a dedicated loop-exit
   block (reached ONLY from the resident region), replacing the header's
   per-iteration entry flush. Correct without a reload: compute_home_region
   proves the home rides physical DE across the region and no leaving-edge
   source redefines it before the branch, so DE = the final accumulator on
   every region-leaving edge. */
static void word_home_exit_flush(FILE *out, const Func *f)
{
    int v = g_hc.func_whome;
    if (v < 0) return;
    if (fp_active(f) && !L.cur_frameless) {
        int off = slot_ix_off(f, v);
        if (!fp_offset_fits(off) || !fp_offset_fits(off + 1)) return;
        emit(out, "ld\t(%s%+d),e", frame_reg(), off);
        emit(out, "ld\t(%s%+d),d", frame_reg(), off + 1);
        return;
    }
    /* Frameless or sp mode: flush the DE home to its slot via HL. */
    if (L.cur_frameless || !fp_active(f)) {
        emit(out, "ld\thl,%d", slot_off(f, v) + L.cur_sp_adjust);
        emit(out, "add\thl,sp");
        emit(out, "ld\t(hl),e");
        emit(out, "inc\thl");
        emit(out, "ld\t(hl),d");
        invalidate_hl_cache();
    }
}

/* Byte E/D-home region-exit flush — emitted ONCE at a dedicated loop-exit
   block (reached ONLY from the resident region), replacing the header's
   per-iteration entry flush. The region proof keeps the home in its register
   across every leaving edge (no leaving-edge redef before the branch), so the
   register = the final value here. Runs at the exit block's entry, where the
   pending spill is already cleared and the cache-carry has not yet applied. */
static void byte_home_exit_flush(FILE *out, const Func *f)
{
    int v = L.cur_func_ehome;
    if (v < 0) return;
    PhysReg pr = byte_home_phys(f, v);
    if (!byte_home_slotbacked(pr)) return;
    const char *r = byte_home_reg(pr);
    if (fp_active(f)) {
        int off = slot_ix_off(f, v);
        if (!fp_offset_fits(off)) return;
        emit(out, "ld\t(%s%+d),%s", frame_reg(), off, r);
        return;
    }
    /* sp-mode: address the slot via HL (the byte reg E/D is untouched by the
       HL math). Free to clobber HL here — the cache-carry below re-establishes
       it. */
    emit(out, "ld\thl,%d", slot_off(f, v) + L.cur_sp_adjust);
    emit(out, "add\thl,sp");
    emit(out, "ld\t(hl),%s", r);
    invalidate_hl_cache();
}

/* Reload the word DE-home into DE from its (coherent) slot, preserving HL —
   so an addend already loaded in HL by the accumulate survives. Mirror of
   rehome_byte_home for the full pair. Returns 1 once DE holds the home. */
static int rehome_word_home(FILE *out, const Func *f)
{
    int v = g_hc.func_whome;
    if (v < 0 || v >= f->n_vregs) return 0;
    if (L.cur_de_byte_home_vreg == v) return 1;          /* already resident */
    if (fp_active(f) && !L.cur_frameless) {
        int off = slot_ix_off(f, v);
        if (!fp_offset_fits(off) || !fp_offset_fits(off + 1)) return 0;
        emit(out, "ld\te,(%s%+d)", frame_reg(), off);
        emit(out, "ld\td,(%s%+d)", frame_reg(), off + 1);
    } else {
        emit(out, "push\thl");
        emit(out, "ld\thl,%d", slot_off(f, v) + L.cur_sp_adjust + 2);
        emit(out, "add\thl,sp");
        emit(out, "ld\te,(hl)");
        emit(out, "inc\thl");
        emit(out, "ld\td,(hl)");
        emit_pop_hl(out);
    }
    byte_home_note(v);
    cache_de(v);                                    /* DE physically = home */
    L.cur_de_byte_home_dirty = 0;                        /* loaded from coherent slot */
    return 1;
}

/* Width-aware home dispatchers — pick the byte (E/D) or word (DE) variant per
   cur_home_is_word, so the shared BB-loop residency logic serves both. */
static int home_is_slotbacked(const Func *f, int v)
{
    if (g_hc.home_is_word) return v >= 0 && v == g_hc.func_whome;
    return byte_home_is_slotbacked(f, v);
}
static void home_flush(FILE *out, const Func *f)
{
    if (g_hc.home_is_word) word_home_flush(out, f);
    else                  byte_home_flush(out, f);
}
/* A DE-clobbering op is about to run: flush the dirty home (slot now
   coherent) then drop the belief — the register no longer reliably holds the
   value after the op. A later read reloads from the (now coherent) slot. */
static void home_clobber(FILE *out, const Func *f)
{
    if (L.cur_de_byte_home_vreg < 0) return;
    if (!home_is_slotbacked(f, L.cur_de_byte_home_vreg)) return;
    home_flush(out, f);
    L.cur_de_byte_home_vreg = -1;
}
static int home_rehome(FILE *out, const Func *f)
{
    if (g_hc.home_is_word) return rehome_word_home(out, f);
    return rehome_byte_home(out, f);
}

/* Sole choke point for the `ex de,hl` cache swap: HL and DE trade tenants.
   The value leaving HL survives in DE, so this is distinct from
   hl_about_to_change (a clobber). Callers emit the `ex de,hl` themselves. */
static void swap_hl_de_caches(void)
{
    int tmp = L.rs.hl;
    L.rs.hl = L.rs.de;
    L.rs.de = tmp;
}

/* Invalidate the HL cache. Use around any op that clobbers HL opaquely:
   calls, ret, branches, the variable shift loop, indirect mem loads, etc.
   Also invalidates DE by default — almost every HL-invalidating emit also
   writes DE (long arith stages through DE, literal-fold's `ld de,K`, calls).
   Sites that DO preserve DE save+restore rs.de around this call. */
/* [keep-a] A change of HL leaves A alone, and vemit drops the A belief on any
   line that writes A. The belief still goes when A holds a value that this op
   steps or that it or one of the next few ops (lowering may fuse them) defines:
   the new value can be made in HL, with A left holding the old one. */
static int a_survives_hl_change(void)
{
    const Op *o = op_in_flight;
    if (L.rs.a < 0 || !o || !cur_bb || opt_disabled("keep-a")) return 0;
    if (o->kind == IR_POSTSTEP && o->src[0] == L.rs.a) return 0;
    for (int j = cur_op_idx; j < cur_bb->n_ops && j <= cur_op_idx + 3; j++)
        if (cur_bb->ops[j].dst == L.rs.a) return 0;
    return 1;
}

static void invalidate_hl_cache(void)
{
    hl_about_to_change(-1);
    invalidate_de_cache();   /* clears rs.de + rs.dehl */
    if (!a_survives_hl_change()) L.rs.a = -1;
    L.rs.fa = -1;
    L.rs.i64_acc = -1;
}

/* Both HL and BC clobbered (16-bit ops through HL that also stash via BC,
   calls, etc.). */
static void invalidate_hl_bc(void) { invalidate_hl_cache(); invalidate_bc_cache(); }

/* HL clobbered but DE provably preserved (DSUB / `sbc hl,de` leave DE intact):
   drop the full HL-cache set, then re-assert the surviving DE tenant. */
static void invalidate_hl_keep_de(void) {
    int saved_de = L.rs.de;
    invalidate_hl_cache();
    L.rs.de = saved_de;
}

/* HL clobbered but A provably preserved (sp-mode slot-address math touches
   only HL; the triggering op may still consume a cache_a'd byte operand):
   drop the full HL-cache set, then re-assert the surviving A tenant. */
static void invalidate_hl_keep_a(void) {
    int saved_a = L.rs.a;
    invalidate_hl_cache();
    L.rs.a = saved_a;
}

/* Apply an emit_c clobber mask via the invalidate_* routines. Non-HL bits
   are pure field clears (order-independent); only CLOB_HL can emit (its
   pending-spill flush), and it runs first. */
static void apply_clobbers(Clobber c)
{
    /* The one order-dependent side effect in the register model: a value riding
       HL under lazy-spill must be flushed to its slot BEFORE HL is overwritten,
       else it's lost. Fold it into the clobber, EXPLICITLY and first, so it is
       centralised here and un-forgettable by any HL-writing emit_c (which runs
       apply_clobbers pre-emit — exactly when the flush must happen). Idempotent:
       pending_spill_resolve() clears pending_spill_v, so the (transitive) resolve
       inside invalidate_hl_cache below is then a no-op — no double flush. */
    if ((c & CLOB_HL) && L.lazy_spill_on && L.pending_spill_v >= 0)
        pending_spill_resolve();
    if (c & CLOB_HL) invalidate_hl_cache();
    if (c & CLOB_DE) invalidate_de_cache();
    if (c & CLOB_A)  invalidate_a_cache();
    if (c & CLOB_BC) invalidate_bc_cache();
}

/* cur_bb is declared up in ir_lower.c (beside cur_op_idx) so the register-cache
   helpers included before this file can read it (windowed A-carry safety scan). */

/* ---- Lazy spill (store-on-clobber) helpers -------------------------
   Defined here (not at the cache helpers) because the flush needs store_hl,
   the de-cache invalidator, cur_bb and the per-op liveness. */

/* Is the pending vreg still live entering the op being lowered? Conservative
   default (assume live → flush) when liveness context is unavailable, so an
   unknown state never drops a live store. */
static int pending_spill_live(void)
{
    if (L.pending_spill_v < 0) return 0;
    if (!cur_bb) return 1;
    const BitSet *li = ir_op_live_in(cur_bb, cur_op_idx);
    if (!li) return 1;
    return ir_bitset_get(li, L.pending_spill_v);
}

/* Emit the deferred slot store. Precondition: HL holds pending_spill_v.
   After: slot written, HL junk, DE cache dropped, nothing pending. Clears
   pending_spill_v before emitting so a re-entrant choke-point call can't
   double-flush. */
static void pending_spill_flush(void)
{
    if (L.pending_spill_v < 0) return;
    int v = L.pending_spill_v;
    L.pending_spill_v = -1;
    store_hl(cur_lazy_out, cur_lazy_func, v);
    L.rs.hl = -1;
    invalidate_de_cache();
}

/* Resolve a pending spill at a point where HL is about to be clobbered:
   flush it if the value is still live (needed from a later slot read),
   else discard it (dead or about to be redefined → the store was dead). */
static void pending_spill_resolve(void)
{
    if (L.pending_spill_v < 0) return;
    if (pending_spill_live())
        pending_spill_flush();
    else
        L.pending_spill_v = -1;
}

/* Skip-and-cache list for the AND 0x8000 + BR + SHL-in-both-succs fastpath.
   Both succs' leading IR_SHL ops would re-shift a value the fused `add hl,hl`
   already produced. Record their (bb_id, op_idx); the per-op loop elides the
   SHL and advertises rs.hl to its dst. Small cap (unrolled CRC loop: 2/iter ×
   8 = 16 max). */
#define SHL_SKIP_CAP 32
static struct { int bb_id, op_idx, cache_vreg, is_byte, is_bc; } shl_skip[SHL_SKIP_CAP];

/* A word homed in BC for the whole function (a plain pool home, not a
   call-split one whose slot stays canonical): BC always holds it, so a shift
   or a constant bit-op on it can work on C/B in place. CB shifts are needed
   for `sla c; rl b`; the bit-ops go through A and suit every CPU. */
static int vreg_in_register_pool(const Func *f, int v);
static int bc_word_home_ok(const Func *f, int v)
{
    if (opt_disabled("bc-inplace")) return 0;
    if (!f || v < 0 || v >= f->n_vregs || f->vregs[v].width != 2) return 0;
    if (f->vregs[v].flags & (IR_VREG_CALL_SPLIT | IR_VREG_VOLATILE | IR_VREG_ADDR_TAKEN))
        return 0;
    return vreg_in_pr_bc(f, v) && ir_home_assigned(f, v) == IR_PR_BC
        && vreg_in_register_pool(f, v);
}

/* True if `bb` will lower to ZERO emitted bytes and hand control to `tgt` —
   the empty "skip" arm of a byte shift+test fuse (the else of
   `crc = (crc&0x80) ? (crc<<1)^P : crc<<1`). After try_byte_shift_test_fuse
   hoists the common `sla <home>` before the branch, this arm's only real op is
   its in-place SHL (recorded in shl_skip, emits nothing) and it ends in an
   unconditional BR to the join. Such a BB sits in the layout but produces no
   code, so a preceding arm's `jp <join>` is really a jump to the next
   instruction — the fall-through elision skips over it. Requires the fuse to
   have already fired (shl_skip populated, which happens at the test BB, emitted
   before both arms). */
static int bb_is_empty_shl_arm_to(const Func *f, const BB *bb, int tgt)
{
    if (!bb || bb->n_ops == 0) return 0;
    for (int j = 0; j < bb->n_ops; j++) {
        const Op *o = &bb->ops[j];
        if (o->kind == IR_NOP || o->kind == IR_PHI) continue;
        if (j == bb->n_ops - 1 && o->kind == IR_BR) {
            if (o->label != tgt) return 0;   /* diverts, not a pass-through */
            continue;
        }
        if (o->kind == IR_SHL) {
            int fused = 0;
            for (int s = 0; s < L.la.shl_skip_n; s++)
                if (shl_skip[s].bb_id == bb->id && shl_skip[s].op_idx == j) {
                    fused = 1; break;
                }
            if (fused) continue;
        }
        return 0;   /* this op emits code */
    }
    return 1;
}

/* The index register (IR_PR_IX/IR_PR_IY) a vreg is homed in, or IR_PR_NONE.
   Covers BOTH the idx2 spare and the optional second index home (idx3_reg, IY
   in sp-mode). The two are symmetric full-pair index homes — the lowerer uses
   the register the vreg actually lives in, not a fixed one. */
static int vreg_idx_home(const Func *f, int v)
{
    if (v < 0 || !f || !f->vreg_to_phys) return IR_PR_NONE;
    int pr = ir_home_at(f, v);
    if (f->idx2_reg != IR_PR_NONE && pr == f->idx2_reg) return pr;
    if (f->idx3_reg != IR_PR_NONE && pr == f->idx3_reg) return pr;
    return IR_PR_NONE;
}

/* True iff v lives in one of the spare index registers (idx2 or idx3). */
static int vreg_in_idx2(const Func *f, int v)
{
    return vreg_idx_home(f, v) != IR_PR_NONE;
}

/* True iff v is homed in the exx/alt bank (f->exx_reg). Read-only loop-invariant;
   read via the A-bridge (exx; op alt-half; exx). */
static int vreg_in_exx(const Func *f, int v)
{
    if (v < 0 || !f || !f->vreg_to_phys || f->exx_reg == IR_PR_NONE) return 0;
    return ir_home_at(f, v) == f->exx_reg;
}

/* Low/high assembler half-names of the alt-bank pair (after `exx` it is named
   normally): BC' → c/b, DE' → e/d, HL' → l/h. */
static const char *exx_half_lo(const Func *f)
{
    switch (f ? f->exx_reg : IR_PR_NONE) {
    case IR_PR_BC_ALT: return "c";
    case IR_PR_DE_ALT: return "e";
    case IR_PR_HL_ALT: return "l";
    default: return NULL;
    }
}
static const char *exx_half_hi(const Func *f)
{
    switch (f ? f->exx_reg : IR_PR_NONE) {
    case IR_PR_BC_ALT: return "b";
    case IR_PR_DE_ALT: return "d";
    case IR_PR_HL_ALT: return "h";
    default: return NULL;
    }
}
static const char *exx_pair(const Func *f)
{
    switch (f ? f->exx_reg : IR_PR_NONE) {
    case IR_PR_BC_ALT: return "bc";
    case IR_PR_DE_ALT: return "de";
    case IR_PR_HL_ALT: return "hl";
    default: return NULL;
    }
}

/* Assembler name ("ix"/"iy") of an index PhysReg, or NULL. */
static const char *idx_pr_name(int pr)
{
    if (pr == IR_PR_IX) return "ix";
    if (pr == IR_PR_IY) return "iy";
    if (pr == IR_PR_HL_ALT) return "hl'";   /* VM1 idx2: the RS-prefixed pair */
    return NULL;
}

/* Assembler name of the index register a specific vreg is homed in — the
   generalized replacement for the former idx2-only idx2_reg_name. */
static const char *vreg_idx_name(const Func *f, int v)
{
    return idx_pr_name(vreg_idx_home(f, v));
}

/* True iff v is allocator-pinned to a register pool (PR_HL/DE/BC/DEHL or
   the spare index register) — no frame slot is ever touched. */
static int vreg_in_register_pool(const Func *f, int v)
{
    if (v < 0 || !f || !f->vreg_to_phys) return 0;
    PhysReg pr = ir_home_at(f, v);
    return pr == IR_PR_HL || pr == IR_PR_DE
        || pr == IR_PR_BC || pr == IR_PR_DEHL
        || vreg_in_idx2(f, v)
        || vreg_in_exx(f, v);
}

/* Can a byte result for vreg `v` stay only in A (cache_a) instead of being
   stored? Yes when it's dead-after-next-use or lives in a word pool — EXCEPT
   a slot-backed byte home (PR_E/PR_D), which must be written to its register
   (store_a_byte → `ld e,a`) so the home belief stays consistent: leaving a
   loop-carried accumulator only in A would lose it at the next clobber. */
static int byte_dst_cache_ok(const Func *f, int v)
{
    if (byte_home_is_slotbacked(f, v)) return 0;
    /* Index-half home (IXL/IXH/IYL/IYH): reads go through the half register
       (`ld a,iyl`), NOT the A-cache — so the value MUST be written to the half
       at every def. Leaving it only in A (cur_dst_dead byte immediately
       consumed by a WIDENING read, which reloads the half) reads a never-written
       home. Force the store, same as a slot-backed home. */
    if (idxhalf_phys(f, v) != IR_PR_NONE) return 0;
    return L.la.cur_dst_dead || vreg_in_register_pool(f, v);
}

/* Byte result is in A: keep it live in the A-cache (claim dst) when dst's next
   read is A-serviceable, else spill to dst's home/slot. */
static void commit_a_byte(FILE *out, const Func *f, int v)
{
    if (byte_dst_cache_ok(f, v))
        cache_a(v);
    else
        store_a_byte(out, f, v);
}

/* ---- Static lazy spill — reaching-reloads dead-store elimination -------
   Behind IR_LAZY_SPILL. Pass 1 lowers eagerly and records, per op, the
   deferrable-vreg slot accesses the lowerer makes — ground truth, since
   deferral changes only stores, never which loads cache-hit. A backward
   slot-liveness dataflow marks a spill store DEAD iff no reload of its slot
   is reachable before the next store. Pass 2 elides dead stores; the value
   rides to its readers in HL via bb_hl_out. Keys on the lowerer's OWN
   behaviour, not an IR-level deadness guess, so it survives the fused-add-
   hl-hl artifact.

   SOUND-BY-CONSTRUCTION reload (GEN) set, computed in ss_compute_dead:

       { deferrable v in uses(op) : v NOT proven cache-served } ∪ explicit

   EVERY deferrable source is assumed reloaded UNLESS pass 1 recorded a
   genuine cache hit (ss_op_cacheread). So a missed hook only leaves a store
   un-elided (lost opt) — never elides a live store. Discipline is INVERTED:
     - cacheread MUST be precise (over-recording would hide a real reload);
     - reload/store hooks may be incomplete — a belt-and-suspenders backstop,
       not the safety mechanism.
   uses(op) comes from the reliable ir_op_uses. */

/* A width-2 OR width-4 local with a real slot whose spill store may be elided
   (I4 exclusions: never ADDR_TAKEN / VOLATILE / PARAM / register-pool).
   Width-4 (long/DEHL): only the DEAD-store case is exploited — a width-4 value
   has NO cross-BB register carry (the DEHL cache is invalidated at every BB
   boundary, unlike bb_hl_out for width-2), so a cross-BB reader always reloads
   from the slot; that reload is recorded (load_to_dehl → ss_note_reload) and
   keeps the store live. Only a store whose slot is overwritten / unread within
   its own BB (readers served from the DEHL cache) is marked dead — no carry
   needed, so it is safe without a bb_dehl_out. */
static int vreg_slot_deferrable(const Func *f, int v)
{
    if (v < 0) return 0;
    /* [ss-byte] A byte: its stores all leave the value cached in A. */
    if (f->vregs[v].width != 2 && f->vregs[v].width != 4
        && !(f->vregs[v].width == 1 && !opt_disabled("ss-byte")))
        return 0;
    if (f->vregs[v].flags
        & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE | IR_VREG_PARAM))
        return 0;
    /* [call-split] A call-split value is PR_BC only inside its span, SPILL
       (slot-homed) at its def. Its slot store feeds the in-span reload, so it
       must NEVER be deferred/elided — the point-aware register-pool check below
       would wrongly suppress the in-span reload record (BC there) while the
       out-of-span store IS recorded, making the store look dead. */
    if (f->vregs[v].flags & IR_VREG_CALL_SPLIT) return 0;
    if (vreg_in_register_pool(f, v)) return 0;
    return 1;
}

/* Pass-1 hooks: note a slot reload / store of a deferrable vreg at the
   op currently being lowered. Pass 2 notes its reads again, so that the check
   after it judges what pass 2 did and not what pass 1 did. */
static void ss_note_reload(const Func *f, int v)
{
    rec_note(REC_SLOT, v);   /* B4: this value was recovered from a slot */
    if (L.ss_phase == 0 || L.ss_cur_g < 0 || !vreg_slot_deferrable(f, v)) return;
    int *slot = &L.ss_op_reload[L.ss_cur_g * 2];
    if (slot[0] == v || slot[1] == v) return;       /* dedup */
    if (slot[0] < 0) { slot[0] = v; return; }
    if (slot[1] < 0) { slot[1] = v; return; }
    L.ss_pinned = 1;          /* >2 distinct reloads in one op — bail safely */
}
static void ss_note_store(const Func *f, int v)
{
    if (L.ss_phase != 1 || L.ss_cur_g < 0 || !vreg_slot_deferrable(f, v)) return;
    L.ss_op_store[L.ss_cur_g] = v;
}
/* Pass-1 hook at a GENUINE cache hit (loader early returns serving v from
   HL/DE/BC/A with no slot read). MUST be precise — this proves a use is NOT a
   reload, so a false positive would hide a real reload. Under-recording only
   forgoes optimisation. */
static void ss_note_cache_read(const Func *f, int v)
{
    rec_note(REC_REG, v);   /* B4: this value was recovered from a register */
    if (L.ss_phase == 0 || L.ss_cur_g < 0 || !vreg_slot_deferrable(f, v)) return;
    int *slot = &L.ss_op_cacheread[L.ss_cur_g * 2];
    if (slot[0] == v || slot[1] == v) return;       /* dedup */
    if (slot[0] < 0) { slot[0] = v; return; }
    if (slot[1] < 0) { slot[1] = v; return; }
    L.ss_pinned = 1;          /* >2 cache-served vregs in one op — bail safely */
}
/* Pass-2: is the store at the current op dead (slot never reloaded before
   the next store)? */
static int ss_store_dead_here(void)
{
    return L.ss_phase == 2 && L.ss_cur_g >= 0 && L.ss_store_dead
        && L.ss_store_dead[L.ss_cur_g];
}

/* Set the GEN (reload) bits for op (b,j) into `work`: every deferrable source
   is a reload UNLESS pass 1 proved it cache-served (op_cacheread), plus the
   explicit slot reloads. An unrecorded cache-hit just leaves the vreg in GEN
   (store kept). */
static void ss_gen_op(Func *f, int b, int j, int g, int nv,
                      const int *op_reload, const int *op_cacheread,
                      char *work)
{
    int r0 = op_reload[g * 2], r1 = op_reload[g * 2 + 1];
    if (r0 >= 0 && r0 < nv) work[r0] = 1;
    if (r1 >= 0 && r1 < nv) work[r1] = 1;
    /* [ss-evidence] A use is also not a reload when nothing in this op
       touched its slot's bytes; either proof is enough. */
    const int *rd = ssr_mode ? &ssr_read[g * SSR_K * 2] : NULL;
    int uses[16];
    int nu = ir_op_uses(&f->bbs[b].ops[j], uses,
                        (int)(sizeof uses / sizeof uses[0]));
    int c0 = op_cacheread[g * 2], c1 = op_cacheread[g * 2 + 1];
    for (int u = 0; u < nu; u++) {
        int uv = uses[u];
        if (uv < 0 || uv >= nv || !vreg_slot_deferrable(f, uv)) continue;
        if (uv == c0 || uv == c1) continue;   /* proven cache-served */
        if (rd) {
            /* No slot (dead-slot-drop): nothing to reload from; a touch of
               it fails that drop's own check. */
            if (f->vreg_spill_slot[uv] < 0) continue;
            int lo = f->vreg_spill_slot[uv];
            int hi = lo + (f->vregs[uv].width > 0 ? f->vregs[uv].width : 2);
            int k = 0;
            while (k < SSR_K && !(rd[2 * k + 1] && rd[2 * k] < hi
                                  && rd[2 * k] + rd[2 * k + 1] > lo)) k++;
            if (k == SSR_K) continue;         /* slot untouched in this op */
        }
        work[uv] = 1;                         /* assume slot reload */
    }

}

/* One edge into the backward slot-live set. */
static void ss_union_target(const Func *f, int sb, char **lin, char *work, int nv)
{
    if (sb < 0 || sb >= f->n_bbs || !lin[sb]) return;
    for (int v = 0; v < nv; v++)
        if (lin[sb][v]) work[v] = 1;
}

/* A store later in this block kills the slot only on the fall-through.
   The block-end union of succ[2] is already undone by that store by the
   time the walk reaches an earlier exit, and succ[2] drops a third
   target. Re-seed each branch's own target so the store that feeds the
   taken edge stays live. Same edges as dd_live_on_any_succ. */
static void ss_union_op_edges(const Func *f, const Op *op, char **lin,
                              char *work, int nv)
{
    switch (op->kind) {
    case IR_BR: case IR_BR_COND: case IR_BR_ZERO:
    case IR_DEREF_CMP_BR: case IR_COPY_STEP_BRZ:
        ss_union_target(f, op->label, lin, work, nv);
        break;
    case IR_SWITCH:
        if (!op->sw) break;
        for (int c = 0; c < op->sw->n_cases; c++)
            ss_union_target(f, op->sw->target_bb[c], lin, work, nv);
        ss_union_target(f, op->sw->default_bb, lin, work, nv);
        break;
    default:
        break;
    }
}

/* Backward slot-liveness over the CFG. Returns a [total_ops] array:
   dead[g]==1 iff the spill store at op g writes a slot no reload reads before
   the next store on every path — so the store is dead and the value reaches
   readers in HL. Per op the store KILLs its vreg and the GEN set
   (ss_gen_op) re-adds reloaded vregs; a branch first re-seeds its target.
   Dead iff not slot-live immediately after. Caller frees. */
static signed char *ss_compute_dead(Func *f, const int *op_base,
                                    int total_ops, const int *op_store,
                                    const int *op_reload,
                                    const int *op_cacheread)
{
    int sz = total_ops > 0 ? total_ops : 1;
    signed char *dead = calloc((size_t)sz, 1);
    int nv = f->n_vregs > 0 ? f->n_vregs : 1;
    char **lin = calloc((size_t)f->n_bbs, sizeof(char *));
    char *work = malloc((size_t)nv);
    if (!dead || !lin || !work) { free(dead); free(lin); free(work); return NULL; }
    for (int b = 0; b < f->n_bbs; b++) {
        lin[b] = calloc((size_t)nv, 1);
        if (!lin[b]) {
            for (int k = 0; k < b; k++) free(lin[k]);
            free(lin); free(work); free(dead); return NULL;
        }
    }
    /* Fixpoint: slot-live-in grows monotonically, so this converges. */
    int changed = 1;
    while (changed) {
        changed = 0;
        for (int b = f->n_bbs - 1; b >= 0; b--) {
            BB *bb = &f->bbs[b];
            memset(work, 0, (size_t)nv);
            /* All successors incl. IR_SWITCH targets + default — NOT the raw
               succ[0..1] pair (omitting them would make a default-arm-only
               read look slot-dead and elide its store). */
            int ns = ir_bb_n_succ(bb);
            for (int s = 0; s < ns; s++) {
                int sb = ir_bb_succ_at(bb, s);
                if (sb >= 0 && sb < f->n_bbs)
                    for (int v = 0; v < nv; v++) if (lin[sb][v]) work[v] = 1;
            }
            for (int j = bb->n_ops - 1; j >= 0; j--) {
                int g = op_base[b] + j;
                ss_union_op_edges(f, &bb->ops[j], lin, work, nv);
                int sv = op_store[g];
                if (sv >= 0 && sv < nv) work[sv] = 0;        /* store kills */
                ss_gen_op(f, b, j, g, nv, op_reload, op_cacheread, work);
            }
            if (memcmp(work, lin[b], (size_t)nv) != 0) {
                memcpy(lin[b], work, (size_t)nv);
                changed = 1;
            }
        }
    }
    /* Final backward sweep: a store is dead iff its slot is not live
       immediately after it (processed before the kill, in op order). */
    for (int b = 0; b < f->n_bbs; b++) {
        BB *bb = &f->bbs[b];
        memset(work, 0, (size_t)nv);
        int ns = ir_bb_n_succ(bb);
        for (int s = 0; s < ns; s++) {
            int sb = ir_bb_succ_at(bb, s);
            if (sb >= 0 && sb < f->n_bbs)
                for (int v = 0; v < nv; v++) if (lin[sb][v]) work[v] = 1;
        }
        for (int j = bb->n_ops - 1; j >= 0; j--) {
            int g = op_base[b] + j;
            ss_union_op_edges(f, &bb->ops[j], lin, work, nv);
            int sv = op_store[g];
            if (sv >= 0 && sv < nv) { dead[g] = work[sv] ? 0 : 1; work[sv] = 0; }
            ss_gen_op(f, b, j, g, nv, op_reload, op_cacheread, work);
        }
    }
    for (int b = 0; b < f->n_bbs; b++) free(lin[b]);
    free(lin); free(work);
    return dead;
}

/* True if v is allocator-pinned to DE. Producer sites use this to
   redirect the final write into D/E instead of H/L then cache_de(v). */
static int vreg_is_pr_de(const Func *f, int v)
{
    return v >= 0 && f && f->vreg_to_phys
        && ir_home_at(f, v) == IR_PR_DE;
}

/* True if v is PR_DEHL — no slot allocated, value lives in the
   DEHL cache between producer and its single immediate consumer. */
static int vreg_is_pr_dehl(const Func *f, int v)
{
    return v >= 0 && f && f->vreg_to_phys
        && ir_home_at(f, v) == IR_PR_DEHL;
}


/* A rematerialisable constant (LD_IMM / LD_SYM, marked NO_SLOT): re-emitted at
   every read via emit_remat_word, so it is NEVER stored — it has no slot, and a
   spill would hit a bogus (ix - frame_size) offset and clobber other NO_SLOT
   temps. Its def leaves the value in HL/DE
   and the caller's cache_hl/cache_de advertises it for an immediate in-BB use. */
static int vreg_is_remat(const Func *f, int vreg)
{
    return vreg >= 0 && vreg < f->n_vregs
        && g_hc.remat_def && g_hc.remat_def[vreg]
        && (f->vregs[vreg].flags & IR_VREG_NO_SLOT);  /* skip-store only for NO_SLOT (LD_SYM) */
}

/* Skip store_hl + trailing swap-back `ex de,hl` when dst is dead. Used by the
   binop/LD_IMM pattern `<value in HL>; store_hl; ex de,hl; cache_hl` — on
   dead-dst emit nothing (HL already holds the value). Also fires for
   register-pool vregs: nothing to spill. */
/* A store: its slot queries count as writes for [dead-store], as store_hl's
   do (the fp `ld (ix+d),hl` path and its fp_tos_slot check were reads, so no
   word stored this way was ever dropped). `--opt-disable=ds-fp-store`. */
static void spill_and_swap_unless_dead_impl(FILE *out, const Func *f, int vreg);
static void spill_and_swap_unless_dead(FILE *out, const Func *f, int vreg)
{
    int save = slot_write_ctx;
    if (!opt_disabled("ds-fp-store")) slot_write_ctx = 1;
    spill_and_swap_unless_dead_impl(out, f, vreg);
    slot_write_ctx = save;
}

static void spill_and_swap_unless_dead_impl(FILE *out, const Func *f, int vreg)
{
    /* Rematerialisable constant: no slot, no store (value stays in HL). */
    if (vreg_is_remat(f, vreg)) return;
    /* Stack-transient spill (IR_PR_STACK): park the value at TOS with `push hl`
       instead of a frame slot store. HL keeps the value (no swap-back); the
       single use pops it (load_to_*). Held +2 in cur_sp_adjust until then so
       intervening sp-relative slot reads stay correct. Handled before the
       cur_dst_dead early-out so the push/pop always balances. */
    if (vreg >= 0 && vreg_is_pr_stack(f, vreg)) {
        L.pv_expect_push = 1; L.pv_next_vreg = vreg;   /* [IR_PARK_VERIFY] this push IS the park */
        emit_sp(out, 2, "push\thl");
        park_note_push(vreg);
        /* The value now lives at TOS, not in HL. Forget any HL belief: it must
           NOT be re-advertised (commit_hl_word skips cache_hl for us) — a reader
           that trusted HL would use the wrong value AND skip the balancing pop.
           The producer's own def (e.g. `ld hl,bc; add hl,de`) left HL's cache
           claiming a STALE source, so clear it. */
        hl_about_to_change(-1);
        return;
    }
    if (L.la.cur_dst_dead) return;
    /* Pooled vreg: no slot. PR_HL is the caller's job (cache_hl tops it up).
       PR_BC needs an HL→BC copy so later loads hit the BC short-circuit;
       nothing in the no-call envelope clobbers BC. */
    if (vreg_in_register_pool(f, vreg)) {
        if (ir_home_assigned(f, vreg) == IR_PR_BC) {
            emit(out, "ld\tbc,hl");
            cache_bc(vreg);
            /* [call-split] A call-split value is BC-resident only inside its
               span; its frame slot is the canonical home. An in-span DEF must
               keep the slot COHERENT (out-of-span reads read it, and a mid-span
               BC clobber falls back to it — the read-only safety net) so we write
               BOTH: the BC copy above for cheap in-span reads, and the slot store
               below. HL still holds the value here (ld bc,hl doesn't touch it), so
               fall through to the ordinary slot store instead of returning. */
            if (!(f->vregs[vreg].flags & IR_VREG_CALL_SPLIT))
                return;
        } else if (vreg_idx_home(f, vreg) != IR_PR_NONE) {
            /* Word result → an index home (idx2/idx3): move HL into IX/IY.
               `push hl; pop <idx>` (or rabbit `ld <idx>,hl`) preserves HL so the
               caller's cache_hl still advertises it, and needs no scratch. Used
               by the idx3 loop-carried word update (e.g. `lo = mid + 1`). */
            emit_hl_to_idx_word(out, f, vreg);
            return;
        } else if (ir_home_assigned(f, vreg) == IR_PR_DE) {
            /* Word result → a PR_DE home (e.g. a word DE-home vreg whose
               resident region wasn't yet confirmed when this producer's
               generic caller — commit_hl_word rather than commit_hl_result —
               was chosen): copy HL into DE non-destructively, mirroring the
               PR_BC branch above, so HL still holds v for the caller's
               trailing cache_hl. This case fell into the bare `else return`
               below and silently dropped the write — a PR_DE dst has no
               slot, so nothing else here would have stored it either. */
            emit(out, "ld\td,h");
            emit(out, "ld\te,l");
            cache_de(vreg);
            return;
        } else {
            return;
        }
    }
    ss_note_store(f, vreg);
    if (ss_store_dead_here()) {
        /* Dead spill: skip store AND swap-back — HL holds the value, caller's
           cache_hl(dst) advertises it, reaches readers via the HL carry. */
        return;
    }
    /* A dead spill has no slot: the direct fp stores below would address
       below the frame. The value is in HL and they leave no copy in DE, so
       skipping the store keeps their contract. */
    if (fp_active(f) && (f->vregs[vreg].flags & IR_VREG_DEAD_SPILL))
        return;
    /* Word DE-home resident (fp): store HL straight to slot with NO `ex de,hl`
       staging — preserves DE (the running sum) so the spill is DE-clean and
       the home stays resident across the body. sp-mode needs HL for the slot
       address, so it falls through to store_hl. */
    if (g_hc.home_is_word && byte_home_holds(g_hc.func_whome) && fp_active(f)) {
        int ix_off = slot_ix_off(f, vreg);
        if (fp_offset_fits(ix_off) && fp_offset_fits(ix_off + 1)) {
            emit(out, "ld\t(%s%+d),hl", frame_reg(), ix_off);
            return;
        }
    }
    /* GENERAL fp in-place store: `ld (ix+d),hl` preserves HL (the value), so no
       DE round-trip is needed. The store_hl path below emits its contract swap
       (`ex de,hl`, DE=value/HL=junk) and this function's tail emits the recover
       swap — the two cancel (copt #284) to exactly this instruction, but the
       peephole misses them when a label/C_LINE intervenes. Emitting it direct
       needs no copt AND leaves the DE cache intact. TOS slots keep store_hl's
       inc-sp/push micro-opt. */
    if (fp_active(f) && !fp_tos_slot(f, vreg)) {
        int ix_off = slot_ix_off(f, vreg);
        if (fp_offset_fits(ix_off) && fp_offset_fits(ix_off + 1)) {
            emit(out, "ld\t(%s%+d),hl%s", frame_reg(), ix_off,
                 vol_stamp(f, vreg));
            return;
        }
    }
    /* fp_tos / sp: store HL-native. store_hl_keep_hl leaves the value in HL
       (returns 1) for every path except the z80 sp-mode byte walk, which needs
       HL for the slot address and leaves the value in DE (returns 0) — only that
       case needs the recover swap to HL. Eliminates the store_hl `ex de,hl`
       contract-swap + the recover swap here (the copt-#284 pair) at the source. */
    if (store_hl_keep_hl(out, f, vreg))
        return;                                    /* value already in HL */
    if (!IS_GBZ80()) {
        emit_ex_de_hl(out);                    /* byte-walk: DE -> HL */
    } else {
        emit_de_to_hl(out);
    }
    invalidate_de_cache();
}

/* Word result is in HL: spill-and-swap to v's slot unless dead, then advertise
   HL = v. */
static void commit_hl_word(FILE *out, const Func *f, int v)
{
    spill_and_swap_unless_dead(out, f, v);
    /* A stack-transient's value now lives at TOS, NOT in HL — advertising HL
       would let a reader skip the pop and leak the pushed word. Its use always
       pops. BUT the caller just physically clobbered HL with `ld hl,<value>`
       (e.g. gen_ld_sym's `ld hl,_sym`), so the PRIOR HL tenant is now stale —
       invalidate it. Leaving it stale miscompiled memcpy(sym,ptr,n) when the
       destination symbol-address was pr_stack-homed: the dst's `ld hl,_sym`
       clobbered HL holding the source, but the stale cache let the source load
       cache-hit and skip its reload → a self-copy. */
    if (v >= 0 && vreg_is_pr_stack(f, v)) {
        invalidate_hl_cache();
        /* A word with later readers is still in HL after its push; they may use
           it, and the last reader pops regardless of any belief. */
        if (park_more_reads(v)) cache_hl(v);
        return;
    }
    cache_hl(v);
    g_def_vreg = v; g_def_epoch = g_de_epoch;
}

/* Word result is in HL, dst v is a PR_DE-pool vreg: swap into DE and advertise
   DE = v. Raw ex de,hl — only reached on EX_DE_HL paths. */
static void commit_hl_to_de(FILE *out, int v)
{
    emit_ex_de_hl(out);
    invalidate_hl_cache();
    cache_de(v);
}

/* Commit a word result in HL to dst v: into the DE home if v is a PR_DE-pool
   vreg, else spill-and-swap + cache HL. */
static void commit_hl_result(FILE *out, const Func *f, int v)
{
    if (vreg_is_pr_de(f, v)) commit_hl_to_de(out, v);
    else                     commit_hl_word(out, f, v);
}

/* DE-staged spill: value is already in DE — write it to vreg's slot and leave
   HL holding it (via ex de,hl). Used by the IR_LD_IMM `ld de,K` fastpath:
   staging in DE up front skips store_hl's initial `ex de,hl`, saving 1B/4T vs
   `ld hl,K + store_hl + ex de,hl`. */
static void spill_de_unless_dead(FILE *out, const Func *f, int vreg)
{
    /* Stack-transient (IR_PR_STACK): value is in DE — park it (`push de`) instead
       of storing to the (nonexistent, -1) slot. Else the slot path below emits
       `ld hl,-1; add hl,sp; ld (hl),e…` = a write at sp-1 (the 8085 crash: the
       `ld de,K` LD_IMM fastpath reaches here, and PR_STACK is neither dst-dead
       nor register-pool). Its single use pops it; the caller must NOT cache_hl. */
    if (vreg >= 0 && vreg_is_pr_stack(f, vreg)) {
        L.pv_expect_push = 1; L.pv_next_vreg = vreg;   /* [IR_PARK_VERIFY] this push IS the park */
        emit_sp(out, 2, "push\tde");
        park_note_push(vreg);
        invalidate_de_cache();
        return;
    }
    /* Rematerialisable constant (NO_SLOT): no store — bring the value into HL
       (it is in DE here) and let the caller's cache_hl advertise it. */
    if (L.la.cur_dst_dead || vreg_in_register_pool(f, vreg)
        || vreg_is_remat(f, vreg)) {
        emit_ex_de_hl(out);
        invalidate_de_cache();
        return;
    }
    ss_note_store(f, vreg);
    if (ss_store_dead_here()) {
        /* Dead spill: skip the slot write, just bring the value into HL
           (the value is in DE on entry here). */
        emit_ex_de_hl(out);
        invalidate_de_cache();
        return;
    }
    int canon = slot_off(f, vreg);           /* slot_off has side effects: once */
    int off = canon + L.cur_sp_adjust;
    /* Deepest slot at TOS: discard the old word, push the value from DE, then
       ex de,hl for the HL=value contract. Discard via `pop hl` (1B/10T) not
       `inc sp; inc sp` (2B/12T): the trailing ex de,hl overwrites HL, so the
       word popped into HL is dead. (Mirror of store_hl_keep_hl's pop-discard;
       these sites have no leading ex, so copt #DE8 never matched them.) */
    if (fp_tos_slot(f, vreg)
        || (off == 0 && !fp_active(f) && tos_pushpop_ok(f))) {
        emit_pop_hl(out);          /* discard old TOS word (HL dead: ex sets it) */
        emit(out, "push\tde");
        emit_ex_de_hl(out);
        invalidate_de_cache();
        return;
    }
    if (fp_active(f) && !L.cur_frameless && !opt_disabled("fp-de-store")) {
        int ix_off = canon - f->frame_size;
        if (fp_offset_fits(ix_off) && fp_offset_fits(ix_off + 1)) {
            if (rec_counting) ds_ixaccess++;
            if (IS_EZ80()) {
                emit(out, "ld\t(%s%+d),de%s", frame_reg(), ix_off,
                     vol_stamp(f, vreg));
            } else {
                emit(out, "ld\t(%s%+d),e%s", frame_reg(), ix_off,
                     vol_stamp(f, vreg));
                emit(out, "ld\t(%s%+d),d", frame_reg(), ix_off + 1);
            }
            emit_ex_de_hl(out);
            invalidate_de_cache();
            return;
        }
    }
    emit_frame_addr_hl(out, f, canon);       /* [lea-frame-addr] on ez80 fp */
    emit(out, "ld\t(hl),e");
    emit(out, "inc\thl");
    emit(out, "ld\t(hl),d");
    emit_ex_de_hl(out);
    invalidate_de_cache();
}

/* Emit a forward conditional skip over the next `skip_bytes` of code via
   an ASMPC-relative jump. `jr` is 2 bytes; on 8080/8085 (no relative jump)
   z80asm rewrites `jr` to a 3-byte `jp`, so the relative target needs one
   extra byte. We emit `jp` explicitly there with the adjusted offset.
   (A label would be cleaner but disturbs the copt peephole patterns that
   match these ASMPC skips.) */
static void emit_skip(FILE *out, const Func *f, const char *cc, int skip_bytes)
{
    (void)f;
    if (!IS_808x())
        emit(out, "jr\t%s,ASMPC+%d", cc, 2 + skip_bytes);
    else
        emit(out, "jp\t%s,ASMPC+%d", cc, 3 + skip_bytes);
}

/* Materialise a flag condition as the 0/1 value of vreg `v` and commit it.
   `cc_skip` is the condition under which the result is 0 — the one that skips
   the increment.

   A BYTE-wide dst builds the boolean in A (`ld a,0 / skip / inc a`, 3 bytes)
   instead of HL (`ld hl,0 / skip / inc l`, 4 bytes), and commits one byte
   rather than a pair — committing a word into a one-byte slot would overrun
   its neighbour. `ld a,0`, never `xor a`: the skip tests the compare's flags
   and `xor a` destroys them, while `ld` leaves them alone. Both increments are
   one byte, so the skip distance is the same either way.

   The byte form leaves HL unchanged. The callers reach here
   after arithmetic that destroyed HL (`sbc hl,de`, the sign-flip's `ld h,a`),
   and every one of them relied on the `ld hl,0` above to make the belief
   with HL already destroyed. Drop the HL belief here — the word path destroys HL anyway, so
   this is never weaker than what it replaces. Without it a compare of the same
   operand pair straight after another one reads HL as if it still held the
   left operand, and silently compares the previous result instead. */
static void commit_flag_bool(FILE *out, const Func *f, int v, const char *cc_skip)
{
    if (v >= 0 && v < f->n_vregs && f->vregs[v].width == 1) {
        invalidate_hl_keep_de();
        emit(out, "ld\ta,0");
        emit_skip(out, f, cc_skip, 1);
        emit(out, "inc\ta");
        commit_a_byte(out, f, v);
        return;
    }
    emit(out, "ld\thl,0");
    emit_skip(out, f, cc_skip, 1);
    emit(out, "inc\tl");
    commit_hl_word(out, f, v);
}

/* commit_flag_bool for a carry-flag condition. carry_true_means_one chooses
   whether the result is 1 on carry-set or on carry-clear. */
static void commit_carry_bool(FILE *out, const Func *f, int v, int carry_true_means_one)
{
    commit_flag_bool(out, f, v, carry_true_means_one ? "nc" : "c");
}

/* After `sbc hl,de` for a signed compare: bit 7 of H plus the V flag encode
   the signed-ordered result. Rotate the correct sign bit into CF for
   commit_carry_bool. PO (no overflow) → sign of H is correct; PE (overflow) →
   inverted, so XOR 0x80. Then RLA moves bit 7 into CF. */
static void signed_result_to_carry(FILE *out)
{
    int n = L.cmp_label_counter++;
    emit(out, "ld\ta,h");
    emit(out, "jp\tpo,L_f%d_cmp_ok_%d", L.func_emit_idx, n);
    emit(out, "xor\t0x80");
    fprintf(out, "L_f%d_cmp_ok_%d:\n", L.func_emit_idx, n);
    emit(out, "rla");           /* CF = bit 7 of A (correct sign bit) */
    /* CF=1 means src0-src1 < 0 (signed) → src0 < src1. */
}

/* gbz80/808x lack a usable overflow flag, so the S^V correction can't run.
   Flip both operands' sign bits first: the unsigned borrow of (a^0x8000) vs
   (b^0x8000) equals signed a<b. Emits before `sbc hl,de`; returns 1 when it
   flipped (caller skips signed_result_to_carry). Clobbers A and D. */
static int signed_cmp_signflip(FILE *out, const Func *f, int is_signed)
{
    if (!is_signed || (!(IS_808x() || IS_GBZ80()))) return 0;
    emit(out, "ld\ta,h"); emit(out, "xor\t0x80"); emit(out, "ld\th,a");
    emit(out, "ld\ta,d"); emit(out, "xor\t0x80"); emit(out, "ld\td,a");
    invalidate_de_cache();
    return 1;
}
