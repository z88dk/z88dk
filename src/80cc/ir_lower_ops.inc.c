/* ir_lower_ops.inc.c — part of ir_lower.c, #included (single TU). Do not compile standalone. */

/* Auto-push param: a spilled fastcall register param is materialised by a
   `push` at function entry (sccz80-style) instead of the stash-across-frame-alloc
   + store dance. The param becomes an ordinary top-of-frame slot.

   Dead-frame elision: a function whose ENTIRE frame is dead (every spill slot
   goes unaccessed — values served from registers/remat/push-pop) is re-lowered
   with frame_size=0, dropping the frame alloc + IX. Measured, not predicted:
   the first render's slot-use counts (rec_slotuse) prove the frame dead
   (trusted only for width<=2 non-addr-taken spills — see rec_end), then the
   pass driver re-lowers frameless. */

static int gen_nop(FILE *out, Func *f, const Op *op)
{
    (void)out; (void)f; (void)op;
    return 0;
}

/* A reversed-loop counter homed in BC that only ever sees `ld K`, its own
   `dec` and the latch test: its value lives in B alone (1..255), so the loop
   is `ld b,K` .. `djnz`. Any other def or use (a pair copy would put the high
   byte, 0, in B) leaves it a plain BC word. */
static int cd_b_counter(const Func *f, int v)
{
    if (!vreg_in_pr_bc(f, v)) return 0;
    return ir_cd_b_shape(f, v);
}

/* The `dec b` of a counter loop, marked where relax can fuse it with the
   latch into `djnz` once the target is known to be in range. */
static const char *cd_dec_b_text(void)
{
    return (IS_808x() || IS_GBZ80()) ? "dec\tb" : "dec\tb\t;cdcnt";
}

static int gen_ld_imm(FILE *out, Func *f, const Op *op)
{
    if ((hw.cnt >= 0 && op->dst == hw.cnt) || (dh.cnt >= 0 && op->dst == dh.cnt))
        return 0;                                     /* loaded into B on entry to the region */
    int dst_w = (op->dst >= 0) ? f->vregs[op->dst].width : 2;
    /* [hcall-const-hl] A constant moved up for a helper call: its readers
       rematerialise it, so the def emits nothing. */
    if (op->remat_hoisted && L.la.cur_remat_def_dead && vreg_is_remat(f, op->dst))
        return 0;
    if (dst_w == 4) {
        /* [remat-imm32] every read rebuilds it (load_to_dehl) */
        if (vreg_is_remat(f, op->dst)) return 0;
        /* Long literal: load DEHL = K, then spill 4 bytes. */
        uint32_t k = (uint32_t)op->imm;
        emit(out, "ld\thl,%u", (unsigned)(k & 0xffff));
        emit(out, "ld\tde,%u", (unsigned)((k >> 16) & 0xffff));
        store_dehl_finalize(out, f, op->dst);
        return 0;
    }
    if (dst_w == 1) {
        const Op *br = byte_remat_of(f, op->dst);
        if (br && br->kind == IR_LD_IMM) return 0;
        /* Byte literal: load A and spill byte-sized. The generic path
           below writes TWO bytes into a 1-byte slot (overrun). Consumers
           hit the A-cache via load_byte_to_a / load_to_hl's width-1 path. */
        emit(out, "ld\ta,%d", (int)(op->imm & 0xff));
        commit_a_byte(out, f, op->dst);
        return 0;
    }
    /* idx2 counter init: `ld <idx>,K` (the loop counter's pre-header init). */
    if (op->dst >= 0 && vreg_in_idx2(f, op->dst)) {
        emit(out, "ld\t%s,%lld", vreg_idx_name(f, op->dst), (long long)op->imm);
        return 0;
    }
    /* PR_DE dst: emit `ld de,K` directly — no HL detour, spill, or
       swap. The consumer hits load_binop_operands's de_has src[1]. */
    if (vreg_in_pr_de(f, op->dst)) {
        emit(out, "ld\tde,%lld", (long long)op->imm);
        cache_de(op->dst);
        /* Word DE-home init (sum = K): value in DE only, slot stale —
           mark resident + dirty so the first DE-clobber / BB exit flushes
           it (else a later reload reads garbage). */
        if (g_hc.home_is_word && op->dst == g_hc.func_whome) {
            byte_home_note(op->dst);
            L.cur_de_byte_home_dirty = 1;
        }
        return 0;
    }
    /* PR_BC dst: `ld bc,K` and stamp the cache. Downstream readers
       hit the `ld l,c; ld h,b` short-circuit in load_to_hl/de. */
    if (vreg_in_pr_bc(f, op->dst)) {
        if (f->vregs[op->dst].flags & IR_VREG_CALL_SPLIT) {
            /* [call-split] A call-split value is BC-resident only inside its
               span; its frame slot is the canonical home. A fresh in-span
               redefinition (e.g. a loop counter reset) must keep the slot
               coherent too, or an out-of-span/cold-belief read after this
               point serves the stale pre-reset value. Route through HL and
               commit_hl_word so this reuses the SAME write-both machinery
               spill_and_swap_unless_dead already gives every other PR_BC
               producer (its call-split fall-through writes both the `ld
               bc,hl` copy and the slot), instead of a second hand-written
               copy of that contract here. */
            emit(out, "ld\thl,%lld", (long long)op->imm);
            commit_hl_word(out, f, op->dst);
            return 0;
        }
        if (cd_b_counter(f, op->dst)) {
            emit(out, "ld\tb,%lld", (long long)op->imm);
            invalidate_bc_cache();
            return 0;
        }
        emit(out, "ld\tbc,%lld", (long long)op->imm);
        cache_bc(op->dst);
        return 0;
    }
    /* Stage in DE when we're going to spill: skips the initial
       `ex de,hl` of store_hl. On dead-dst, falls back to the plain
       HL load (we need HL=K for any cache-served consumer).
       NB: do NOT extend this to remat consts — spill_de's `ld de,K; ex de,hl`
       leaves the OLD HL in DE, which a consumer may use. Flattening to
       `ld hl,K` at the source drops that
       DE value; copt #DE9 does the flatten safely, only when `pop de` follows
       (proving DE dead). */
    /* DE-direct copt-miss fix (#DE6/#DE-glob, real-file): when the dst takes NO
       store — a remat const or a PR_HL home — the DE path degenerates to
       `ld de,K; ex de,hl` (spill_de_unless_dead's bare-ex branch), where `ld hl,K`
       is 1B shorter. The only value the `ex de,hl` preserves is the OLD HL (into
       DE); flatten iff that tenant is DROPPABLE (dead / slot-backed / remat — a
       reader recovers it without the DE copy), so a consumer never strands. copt
       can't do this: it needs the HL-dead liveness and the pair often straddles a
       label/BB edge (branch-const / return-const). */
    int hl_free = (L.rs.hl < 0) || (L.rs.hl == op->dst)
                  || hlde_belief_droppable(L.rs.hl);
    int hl_dst  = vreg_is_remat(f, op->dst)
                  || ir_home_at(f, op->dst) == IR_PR_HL;
    /* A PR_STACK dst MUST be parked: its single use pops. Neither shortcut
       below stores anything, so taking one leaves nothing on the stack and the
       reader falls through to the slot path — and a PR_STACK vreg has no slot,
       so it addressed sp-1 and read below the stack (`ld hl,-1; add hl,sp`).
       Only visible where no index register was free to take the value instead,
       i.e. the non-z80 targets. */
    /* A slot store that pass 2 proved dead leaves the DE route as the same bare
       `ex de,hl`, so the HL load serves (spill_de_unless_dead asks the same). */
    int dead_store = 0;
    if (hl_free && !hl_dst && !vreg_is_pr_stack(f, op->dst)
        && !L.la.cur_dst_dead && !vreg_in_register_pool(f, op->dst)
        && !opt_disabled("ldimm-dead-store")) {
        ss_note_store(f, op->dst);
        dead_store = ss_store_dead_here();
    }
    if (!vreg_is_pr_stack(f, op->dst)
        && (L.la.cur_dst_dead || (hl_free && hl_dst) || dead_store)) {
        emit(out, "ld\thl,%lld", (long long)op->imm);
    } else {
        emit(out, "ld\tde,%lld", (long long)op->imm);
        spill_de_unless_dead(out, f, op->dst);
        /* PR_STACK parked the value on the stack (not HL) — advertising HL would
           let a reader skip the balancing pop. Its use pops. */
        if (vreg_is_pr_stack(f, op->dst))
            return 0;
    }
    cache_hl(op->dst);
    return 0;
}

static int gen_ld_sym(FILE *out, Func *f, const Op *op)
{
    /* dst ← &sym + offset. Address-of: just an immediate-load. */
    if (op->mem.sym == NULL) {
        fputs("ir_lower: IR_LD_SYM with NULL sym\n", stderr);
        return -1;
    }
    if (ns_sym_bails(op->mem.sym))
        return -1;   /* __addressmod address-of: not yet supported */
    /* Dead rematerialisable def: this NO_SLOT symbol address is reconstructed at
       each reader (vreg_is_remat), and it has no same-BB register reader — so
       `ld hl,_sym` + caching HL here is pure waste (a preheader load the loop
       body clobbers before use). Skip it; readers rematerialise. */
    if (L.la.cur_remat_def_dead && vreg_is_remat(f, op->dst))
        return 0;
    /* A __LIB__ function decays to its address with NO leading underscore
       (classic lib symbols are unprefixed); ordinary globals (incl. arrays/
       structs) keep the `_`. ir_sym_prefix encodes that rule. */
    const char *pfx = ir_sym_prefix(op->mem.sym);
    /* DE-resident pointer home: load the address straight into DE and mark the
       home resident, its slot stale. */
    if (vreg_in_pr_de(f, op->dst) && g_hc.home_is_word && op->dst == g_hc.func_whome
        && !opt_disabled("de-ptr-init")) {
        if (op->mem.offset)
            emit(out, "ld\tde,%s%s+%d", pfx, ir_sym_name(op->mem.sym), op->mem.offset);
        else
            emit(out, "ld\tde,%s%s", pfx, ir_sym_name(op->mem.sym));
        cache_de(op->dst);
        byte_home_note(op->dst);
        L.cur_de_byte_home_dirty = 1;
        return 0;
    }
    /* BC home: the address goes straight into BC, HL untouched. A call-split
       value keeps its slot coherent, so it takes the HL route below. */
    if (vreg_in_pr_bc(f, op->dst) && !(f->vregs[op->dst].flags & IR_VREG_CALL_SPLIT)
        && !cd_b_counter(f, op->dst) && !opt_disabled("ld-sym-bc")) {
        if (op->mem.offset)
            emit(out, "ld\tbc,%s%s+%d", pfx, ir_sym_name(op->mem.sym), op->mem.offset);
        else
            emit(out, "ld\tbc,%s%s", pfx, ir_sym_name(op->mem.sym));
        if (L.rs.hl == op->dst) invalidate_hl_cache();     /* the old value */
        if (L.rs.de == op->dst) invalidate_de_cache();
        cache_bc(op->dst);
        return 0;
    }
    /* Only when the very next op is a constant store through this address:
       an address nothing reads is deleted by a later peephole, which an
       inc/dec would defeat. */
    int feeds_store = 0;
    if (cur_bb && cur_op_idx >= 0 && cur_op_idx + 1 < cur_bb->n_ops
        && &cur_bb->ops[cur_op_idx] == op) {
        const Op *nx = &cur_bb->ops[cur_op_idx + 1];
        feeds_store = nx->kind == IR_ST_MEM && nx->mem.kind == IR_MEM_VREG
                   && nx->mem.base == op->dst && nx->src[0] < 0
                   && !nx->mem.volatile_ && !nx->mem.post_step && !nx->mem.bank_fn;
    }
    int walk = feeds_store && L.hla_on && L.hla_sym == op->mem.sym && !IS_GBZ80()
            && !opt_disabled("sym-addr-walk")
            && op->mem.offset - L.hla_off >= -2 && op->mem.offset - L.hla_off <= 2;
    if (walk) {
        int d = op->mem.offset - L.hla_off;
        for (int i = 0; i < d; i++) emit(out, "inc\thl");
        for (int i = 0; i > d; i--) emit(out, "dec\thl");
    } else if (op->mem.offset)
        emit(out, "ld\thl,%s%s+%d",
             pfx, ir_sym_name(op->mem.sym), op->mem.offset);
    else
        emit(out, "ld\thl,%s%s", pfx, ir_sym_name(op->mem.sym));
    commit_hl_word(out, f, op->dst);
    if (!IS_GBZ80() && feeds_store) {
        L.hla_on = 1; L.hla_sym = op->mem.sym; L.hla_off = op->mem.offset;
    }
    return 0;
}

static int gen_ld_str(FILE *out, Func *f, const Op *op)
{
    /* dst ← &literal_queue + imm. `mem.offset` is the label of a part of
       the queue; `op->imm` is the byte offset of the string within it. */
    if (L.la.cur_remat_def_dead && vreg_is_remat(f, op->dst))
        return 0;
    emit(out, "ld\thl,i_%d+%lld", op->mem.offset, (long long)op->imm);
    commit_hl_word(out, f, op->dst);
    return 0;
}

static int lea_all_uses_indexed(const Func *f, const Op *lea);

static int gen_lea(FILE *out, Func *f, const Op *op)
{
    /* Every use of this address became a frame-indexed access, so the address
       itself is never read — emitting it would be four dead instructions. IR
       DCE cannot see this: the uses still name the vreg as their mem.base. */
    if (lea_all_uses_indexed(f, op)) return 0;
    if (op->src[0] < 0) {
        fputs("ir_lower: IR_LEA with no src\n", stderr);
        return -1;
    }
    emit_slot_addr_ofs(out, f, op->src[0], 0, (int)op->imm);
    /* DE-resident pointer home: the frame address goes into DE, its slot stale. */
    if (vreg_in_pr_de(f, op->dst) && g_hc.home_is_word && op->dst == g_hc.func_whome
        && f->de_home_is_ptr && !opt_disabled("de-ptr-lea")) {
        emit(out, "ex\tde,hl");
        invalidate_hl_cache();
        cache_de(op->dst);
        byte_home_note(op->dst);
        L.cur_de_byte_home_dirty = 1;
        return 0;
    }
    commit_hl_word(out, f, op->dst);
    return 0;
}

/* The index register ("ix"/"iy") a word vreg is homed in, or NULL. An index
   home has one tenant at a time and no belief to consult. */
static const char *word_idx_home(const Func *f, int v)
{
    const char *ix;

    if (v < 0 || !f || !f->vreg_to_phys || f->vregs[v].width != 2) return NULL;
    ix = vreg_idx_name(f, v);
    return (ix && !strchr(ix, '\'')) ? ix : NULL;
}

/* The pair that holds word vreg v right now, for a read: an index home, or BC,
   DE or HL when the lowerer's belief says the value is there. A BC or DE home
   is shared by several vregs in turn, so the home alone proves nothing. */
static const char *word_read_pair(const Func *f, int v)
{
    const char *ix = word_idx_home(f, v);

    if (ix) return ix;
    if (v < 0 || f->vregs[v].width != 2) return NULL;
    /* the word DE home rides DE across the region, with no belief to consult */
    if (g_hc.home_is_word && v == g_hc.func_whome && byte_home_holds(v)) return "de";
    if (hl_has(v)) return "hl";
    if (bc_has(v)) return "bc";
    if (de_has(v)) return "de";
    return NULL;
}

/* [tos-pair] A rotating pair held in the two words at the top of the stack:
       t = b;  b = a;  a = a + t      (a at sp+0, b at sp+2: a Fibonacci step)
   is `pop hl; pop de; push hl; add hl,de; push hl`, five instructions with no
   address arithmetic, where each op alone reads and writes the slots through
   `ld hl,N; add hl,sp` and a byte walk. HL = a, DE = b; b's new value is the old
   a, pushed back below the sum. Both words come off and go back, so sp is the
   same after. The temporary is read only by the add, so it never exists.
   --opt-disable=tos-pair turns it off. */
static int try_tos_pair(FILE *out, Func *f, const Op *op)
{
    int x = op->dst, s = op->src[0], y;
    const Op *o1, *o2;

    if (opt_disabled("tos-pair") || opt_disabled("tos-swap")) return 0;
    if (x < 0 || s < 0 || x == s) return 0;
    if (!cur_bb || cur_op_idx < 0 || cur_op_idx + 2 >= cur_bb->n_ops) return 0;
    if (&cur_bb->ops[cur_op_idx] != op) return 0;
    o1 = &cur_bb->ops[cur_op_idx + 1];
    o2 = &cur_bb->ops[cur_op_idx + 2];
    if (o1->kind != IR_MOV || o1->dst != s) return 0;
    y = o1->src[0];
    if (y < 0 || y == s || y == x) return 0;
    if (o2->kind != IR_ADD || o2->dst != y || o2->src[0] < 0 || o2->src[1] < 0)
        return 0;
    if (!((o2->src[0] == y && o2->src[1] == x) || (o2->src[0] == x && o2->src[1] == y)))
        return 0;
    if (f->vregs[x].width != 2 || f->vregs[s].width != 2 || f->vregs[y].width != 2)
        return 0;
    if ((f->vregs[s].flags | f->vregs[y].flags | f->vregs[x].flags)
        & (IR_VREG_VOLATILE | IR_VREG_ADDR_TAKEN)) return 0;
    if (find_unique_use(f, x) != o2) return 0;           /* t is read by the add only */
    if (vreg_in_register_pool(f, s) || vreg_in_register_pool(f, y)) return 0;
    if (func_has_de_home(f) || g_hc.func_whome >= 0 || g_hc.home_is_word) return 0;
    if (fp_active(f) || !tos_pushpop_ok(f) || L.cur_sp_adjust != 0) return 0;
    if (slot_off(f, y) != 0 || slot_off(f, s) != 2) return 0;
    if (L.lazy_spill_on && L.pending_spill_v >= 0) pending_spill_resolve();
    ss_note_reload(f, s); ss_note_reload(f, y);
    ss_note_store(f, s);  ss_note_store(f, y);
    emit_pop_hl(out);                    /* HL = a */
    emit(out, "pop\tde");                /* DE = b */
    emit(out, "push\thl");               /* b = a */
    emit(out, "add\thl,de");             /* HL = a + b */
    emit(out, "push\thl");               /* a = a + b */
    invalidate_hl_cache();
    invalidate_de_cache();
    L.rs.dehl = -1;
    L.la.cur_skip_next_op = 2;           /* the store and the add are done */
    return 1;
}

/* [tos-swap] `x = s; s = y` with s the word at the top of the stack, x and y
   both in registers: the old value comes off with a `pop` and the new one goes
   on with a `push`, 25 T for a register pair, where a read that leaves the word
   (`pop hl; push hl`) and a write back to its slot cost 70 T or more. The shape
   is a rotating pair (`t = b; b = a; a += t`, a Fibonacci or Euclid step).
   sp is the same after the pair as before, so no stack offset moves. The value
   in s is dead after the first op: the second one overwrites it. */
static int try_tos_swap(FILE *out, Func *f, const Op *op)
{
    int x = op->dst, s = op->src[0];
    const Op *nx;
    const char *px, *py;
    int y;

    if (opt_disabled("tos-swap")) return 0;
    if (x < 0 || s < 0 || x == s) return 0;
    if (!cur_bb || cur_op_idx < 0 || cur_op_idx + 1 >= cur_bb->n_ops) return 0;
    if (&cur_bb->ops[cur_op_idx] != op) return 0;
    nx = &cur_bb->ops[cur_op_idx + 1];
    if (nx->kind != IR_MOV || nx->dst != s) return 0;
    y = nx->src[0];
    if (y < 0 || y == s || y == x) return 0;
    if (f->vregs[x].width != 2 || f->vregs[s].width != 2 || f->vregs[y].width != 2)
        return 0;
    if (f->vregs[s].flags & (IR_VREG_VOLATILE | IR_VREG_ADDR_TAKEN)) return 0;
    if (L.la.cur_dst_dead) return 0;
    if (vreg_in_register_pool(f, s)) return 0;           /* s must be a real slot */
    if (hl_has(s)) return 0;
    if (!(fp_active(f) ? fp_tos_slot(f, s)
          : (tos_pushpop_ok(f) && L.cur_sp_adjust == 0 && slot_off(f, s) == 0)))
        return 0;
    /* x may also be a stack transient (pushed at its def, popped at its one
       use): then it comes off through HL and goes straight back as the park. */
    int xs = vreg_is_pr_stack(f, x);
    px = xs ? "hl" : word_idx_home(f, x);
    py = word_read_pair(f, y);
    if (!px || !py || !strcmp(px, py)) return 0;
    if (L.lazy_spill_on && L.pending_spill_v >= 0) pending_spill_resolve();
    ss_note_reload(f, s);
    ss_note_store(f, s);
    emit(out, "pop\t%s", px);
    if (!strcmp(px, "hl")) L.cur_hl_addr_off = -1;
    emit(out, "push\t%s", py);
    if (xs) {
        L.pv_expect_push = 1; L.pv_next_vreg = x;        /* [IR_PARK_VERIFY] this push IS the park */
        emit_sp(out, 2, "push\thl");
        park_note_push(x);
    }
    /* x's register now holds a value no belief names; s changed under any copy */
    if (!strcmp(px, "hl")) invalidate_hl_cache();
    if (de_has(s)) invalidate_de_cache();
    if (L.rs.bc == s) invalidate_bc_cache();
    L.la.cur_skip_next_op = 1;                           /* the store is done */
    return 1;
}

static int try_pair_mov(FILE *out, Func *f, const Op *op);
static int gen_mov(FILE *out, Func *f, const Op *op)
{
    int dst_w = (op->dst >= 0) ? f->vregs[op->dst].width : 2;
    if (dst_w > 4) {
        /* Wide (5/6/8-byte) slot-to-slot copy via the accumulator:
           dload(src); dstore(dst). Reuses the FA-residency cache. */
        if (*wide_acc_cell(f, op->src[0]) != op->src[0]) {
            emit_acc_slot_addr(out, f, op->src[0], 0);
            emit(out, "call\t%s", acc_prim(f, op->src[0], "load"));
        }
        if (!wide_acc_result_dead_in_acc(f, op->dst) && !wide_prepush(out, f, op->dst)) {
            emit_acc_slot_addr(out, f, op->dst, 0);
            emit_acc_store_hl(out, f, op->dst);
        }
        invalidate_hl_bc();
        *wide_acc_cell(f, op->dst) = op->dst;
        return 0;
    }
    if (dst_w == 4) {
        /* Long slot-to-slot copy. Slot sharing makes it a no-op when the
           source's slot is coherent. A DEHL-cached source may leave its slot
           stale (dead-store skip); then materialise the shared slot from the
           register copy without touching HL — the lazy-spill passes must keep
           the same HL cache belief across this op. */
        if (fp_active(f) && op->src[0] != op->dst
            && !vreg_is_remat(f, op->src[0])
            && ir_home_assigned(f, op->src[0]) == IR_PR_SPILL
            && ir_home_assigned(f, op->dst) == IR_PR_SPILL
            && f->vregs[op->src[0]].width == 4
            && slot_off(f, op->src[0]) >= 0
            && slot_off(f, op->src[0]) == slot_off(f, op->dst)) {
            if (!hl_has(op->src[0])
                && (!dehl_has(op->src[0]) || !L.rs.dehl_stale))
                return 0;
            int ix_off = slot_ix_off(f, op->dst);
            if (!hl_has(op->src[0]) && dehl_has(op->src[0])
                && !L.cur_frameless
                && fp_offset_fits(ix_off) && fp_offset_fits(ix_off + 3)) {
                ss_note_cache_read(f, op->src[0]);
                ss_note_store(f, op->dst);
                /* DEHL invariant: C/B = low half, E/D = high half. */
                emit(out, "ld\t(%s%+d),c", frame_reg(), ix_off);
                emit(out, "ld\t(%s%+d),b", frame_reg(), ix_off + 1);
                emit(out, "ld\t(%s%+d),e", frame_reg(), ix_off + 2);
                emit(out, "ld\t(%s%+d),d", frame_reg(), ix_off + 3);
                L.rs.dehl_stale = 0;   /* shared slot is coherent again */
                return 0;
            }
        }
        load_to_dehl(out, f, op->src[0]);
        store_dehl_finalize(out, f, op->dst);
        return 0;
    }
    if (dst_w == 1) {
        /* Byte dst: store ONE byte via A. store_hl always writes TWO bytes
           and overruns a 1-byte slot. A MOV with a wider source (e.g.
           `c = c ^ x`, c char: the int-promoted XOR is width 2) takes the
           source's low byte. */
        int src_w = f->vregs[op->src[0]].width;
        if (src_w == 1) {
            load_byte_to_a(out, f, op->src[0]);
        } else if (src_w == 4) {
            load_to_dehl(out, f, op->src[0]);
            emit(out, "ld\ta,l");
            invalidate_hl_cache();
        } else {
            load_byte_half_to_a(out, f, op->src[0], 0);
        }
        commit_a_byte(out, f, op->dst);
        return 0;
    }
    /* the DE word home stored straight to a frame word (see mov_home_to_slot_ok) */
    if (dst_w == 2 && mov_home_to_slot_ok(f, op) && byte_home_holds(op->src[0])) {
        pending_spill_resolve();
        ss_note_store(f, op->dst);
        invalidate_hl_keep_a();
        emit(out, "ld\thl,%d", slot_off(f, op->dst) + L.cur_sp_adjust);
        emit(out, "add\thl,sp");
        emit(out, "ld\t(hl),e");
        emit(out, "inc\thl");
        emit(out, "ld\t(hl),d");
        return 0;
    }
    if (dst_w == 2 && try_pair_mov(out, f, op)) return 0;
    if (dst_w == 2 && try_tos_pair(out, f, op)) return 0;
    if (dst_w == 2 && try_tos_swap(out, f, op)) return 0;
    if (vreg_is_pr_de(f, op->dst)) {
        load_to_de(out, f, op->src[0]);
        cache_de(op->dst);
        /* Word DE-home init (`i = start`): value in DE only, slot stale —
           mark resident + dirty so the first DE clobber / BB exit flushes it. */
        if (g_hc.home_is_word && op->dst == g_hc.func_whome) {
            byte_home_note(op->dst);
            L.cur_de_byte_home_dirty = 1;
        }
        return 0;
    }
    /* Source and destination share one index register: the value is already
       where it must be. Only beliefs naming dst (its old value) go stale. */
    if (dst_w == 2 && op->dst >= 0 && op->src[0] >= 0 && !opt_disabled("mov-same-idx")
        && vreg_idx_home(f, op->dst) != IR_PR_NONE
        && ir_home_at(f, op->src[0]) == ir_home_at(f, op->dst)) {
        if (op->src[0] != op->dst) {
            if (L.rs.hl == op->dst) invalidate_hl_cache();
            if (L.rs.de == op->dst) invalidate_de_cache();
            if (L.rs.bc == op->dst) invalidate_bc_cache();
            if (L.rs.a  == op->dst) invalidate_a_cache();
        }
        return 0;
    }
    if (L.rs.hl != op->src[0] || L.rs.hl < 0)
        load_to_hl(out, f, op->src[0]);
    commit_hl_word(out, f, op->dst);
    return 0;
}

/* In-place step (i++/i--) of a width-2 local homed at the TOS word, via
   `ex (sp),hl` (absent on gbz80): swap the counter into HL, step, swap back.
   HL round-trips through TOS (prior content restored), DE untouched — vs the
   generic pop/push + `inc sp;inc sp;push de` dance. Returns 1 if handled.
   Gated: real TOS slot, value not already in HL, no pending HL-carry spill. */
/* In-place `dst = dst +/- imm` on a TOS-parked word: pop it into HL, step, push
   it back — `pop hl; {inc|dec hl} x|delta|; push hl`. `delta` is the signed step
   count (>0 add, <0 subtract). The value rides HL across the step, so the brief
   window where it is off the stack (below sp) is safe: an interrupt scribbling
   there cannot corrupt it (we re-push from HL), and net sp change is zero. This
   supersedes the old `ex (sp),hl` (XTHL) form — XTHL's on-stack preservation is
   only needed when HL itself must survive, which it need not here; pop/push is
   cheaper (21t vs 38t) AND works on gbz80 (which lacks `ex (sp),hl`). Used for
   both ++/-- (|delta|=1) and `p += K` small-immediate (gen_add/gen_sub),
   replacing the peek(pop;push)+modify+discard(inc sp;inc sp)+push round-trip a
   deepest-fp-slot RMW otherwise emits. Small |delta| only: beyond 4 the generic
   `add hl,de` path is shorter. */
static int try_tos_step_inplace(FILE *out, Func *f, const Op *op, int delta)
{
    if (delta == 0 || delta < -4 || delta > 4) return 0;
    int v = op->dst;
    if (v < 0 || op->src[0] != v) return 0;          /* in-place self-step */
    if (f->vregs[v].width != 2) return 0;
    if (L.la.cur_dst_dead) return 0;                      /* dead → no store at all */
    if (vreg_in_register_pool(f, v)) return 0;       /* must be a real slot */
    if (hl_has(v)) return 0;                         /* value is in HL, not TOS */
    /* Home must be the topmost stack word right now. */
    int at_tos = fp_active(f) ? fp_tos_slot(f, v)
               : (tos_pushpop_ok(f) && L.cur_sp_adjust == 0 && slot_off(f, v) == 0);
    if (!at_tos) return 0;
    /* A value riding the HL carry would be swapped onto the counter's TOS
       slot — flush it to its own slot first. */
    if (L.lazy_spill_on && L.pending_spill_v >= 0)
        pending_spill_resolve();
    ss_note_reload(f, v);      /* pop reads the slot */
    ss_note_store(f, v);       /* push writes it back */
    emit_pop_hl(out);
    int n = delta < 0 ? -delta : delta;
    for (int i = 0; i < n; i++)
        emit(out, delta > 0 ? "inc\thl" : "dec\thl");
    emit(out, "push\thl");
    /* Net sp unchanged; the value now lives only at its TOS slot. Drop a stale
       DE claim on it; HL holds the new value but is left uncached (junk). */
    if (de_has(v)) invalidate_de_cache();
    invalidate_hl_cache();
    return 1;
}

/* In-place `dst = dst OP src` (register src, word) on a TOS-parked word — the
   register-operand generalisation of try_tos_step_inplace (imm). Load src into
   DE (dst stays parked on the stack), pop dst into HL, apply the HL,DE op, push
   HL back: `ld de,<src>; pop hl; {add|and a;sbc} hl,de; push hl`. This replaces
   the peek(pop;push) + op + discard(inc sp;inc sp) + push round-trip the generic
   load_binop_operands + commit_hl_result emits for a deepest-fp-slot RMW (the
   value rides HL across the pop/push window — interrupt-safe as in B.1). is_sub
   selects the subtract form. Standard `add hl,de` / `sbc hl,de` CPUs only —
   808x/gbz80 (no sbc hl,de) and rabbit (its own sub) fall to the generic path.
   Returns 1 if emitted. */
static int try_tos_rmw_reg(FILE *out, Func *f, const Op *op, int is_sub)
{
    if (IS_808x() || IS_GBZ80() || IS_RABBIT()) return 0;
    int v = op->dst;
    if (v < 0 || op->src[0] != v) return 0;          /* in-place: dst == src[0] */
    int s = op->src[1];
    if (s < 0 || s == v || s >= f->n_vregs) return 0; /* distinct register src */
    /* The word DE home rides DE with no cache belief; load_to_de would read its
       stale slot and overwrite DE. try_de_home_operand_add handles it. */
    if (g_hc.home_is_word && s == g_hc.func_whome && byte_home_holds(s)) return 0;
    if (f->vregs[v].width != 2 || f->vregs[s].width > 2) return 0;
    if (L.la.cur_dst_dead) return 0;
    if (vreg_in_register_pool(f, v)) return 0;       /* dst must be a real slot */
    if (hl_has(v)) return 0;                         /* dst in HL, not TOS */
    /* src loaded to DE below must not move sp (else dst leaves TOS): a
       stack-parked src would pop. Frame slots / registers / remat are sp-neutral. */
    if (vreg_is_pr_stack(f, s) && stack_parked(s)) return 0;
    int at_tos = fp_active(f) ? fp_tos_slot(f, v)
               : (tos_pushpop_ok(f) && L.cur_sp_adjust == 0 && slot_off(f, v) == 0);
    if (!at_tos) return 0;
    /* The operand already in BC: `{add|and a;sbc} hl,bc`, DE untouched. */
    int via_bc = bc_has(s) && CPU_HAS_SBC_HL() && !opt_disabled("tos-rmw-bc");
    /* Otherwise the operand is staged through DE, which a resident word DE home
       cannot allow: the region proof counted on the byte-wise fold or the BC
       form, so leave it to those. */
    if (!via_bc && g_hc.home_is_word && g_hc.func_whome >= 0
        && L.cur_de_byte_home_vreg == g_hc.func_whome)
        return 0;
    if (L.lazy_spill_on && L.pending_spill_v >= 0)
        pending_spill_resolve();
    if (via_bc) {
        ss_note_cache_read(f, s);
        ss_note_reload(f, v);
        ss_note_store(f, v);
        emit_pop_hl(out);
        if (is_sub) { emit(out, "and\ta"); emit(out, "sbc\thl,bc"); }
        else        emit(out, "add\thl,bc");
        emit(out, "push\thl");
        invalidate_hl_cache();
        return 1;
    }
    load_to_de(out, f, op->src[1]);   /* DE = src; dst still parked; HL scratched */
    ss_note_reload(f, v);             /* pop reads the slot */
    ss_note_store(f, v);              /* push writes it back */
    emit_pop_hl(out);             /* consume dst */
    if (is_sub && !CPU_HAS_SBC_HL()) {
        /* Byte-wise rather than the `call __z80asm__sbc_hl_de` z80asm would
           substitute (see gen_neg): 6 bytes and 28T against 4 bytes and 90T.
           No `and a` is needed - `sub e` sets the borrow itself. A is dead
           here, which is what the helper spends half its time preserving. */
        emit(out, "ld\ta,l");
        emit(out, "sub\te");
        emit(out, "ld\tl,a");
        emit(out, "ld\ta,h");
        emit(out, "sbc\ta,d");
        emit(out, "ld\th,a");
        invalidate_a_cache();
    }
    else if (is_sub) { emit(out, "and\ta"); emit(out, "sbc\thl,de"); }
    else        emit(out, "add\thl,de");
    emit(out, "push\thl");
    /* Net sp unchanged; dst lives only at its TOS slot; HL is junk. */
    invalidate_de_cache();
    invalidate_hl_cache();
    return 1;
}

/* `dst = src0 +/- imm` (small const, width-2, NOT in-place): compute in HL with
   an inc/dec chain instead of `ld de,K; [and a;] {add|sbc} hl,de`. Shorter and
   faster for small imm (`x - 1` was `ld de,1; and a; sbc hl,de` = 5B/29T vs
   `dec hl` = 1B/6T). inc/dec set NO flags, so only when the result is not
   branch-tested (g_hc.branch_test_kind). Break-even: add<=3, sub<=4 (add's DE
   path is 4B, sub's 5B). Returns 1 if emitted. The in-place / DE-home / idx
   forms are handled by earlier paths; this is the generic `commit_hl_result`
   store case. */
static int try_word_step_imm(FILE *out, Func *f, const Op *op, int is_sub)
{
    if (op->dst < 0 || f->vregs[op->dst].width != 2) return 0;
    if (op->src[0] < 0 || op->src[1] >= 0) return 0;   /* src0 vreg + const imm */
    if (op->dst == op->src[0]) return 0;               /* in-place: cheaper via
        inc/dec bc/de/<idx> (gpderef), gen_step, or B.1's TOS step — do NOT
        load-to-HL + commit-back (the `inc bc` -> ld hl,bc;inc hl;ld bc,hl
        regression). This fires for a FRESH dst (`x = y +/- K`). */
    if (g_hc.branch_test_kind != 0) return 0;          /* inc/dec set no flags */
    long k = (long)op->imm;
    if (k < 1 || k > (is_sub ? 4 : 3)) return 0;
    load_to_hl(out, f, op->src[0]);
    for (long i = 0; i < k; i++)
        emit(out, is_sub ? "dec\thl" : "inc\thl");
    commit_hl_result(out, f, op->dst);
    return 1;
}

/* Register-direct in-place unary op on the resident byte home: `sla e`,
   `inc e`, `dec e` for `home OP= 1` — one instruction vs the `ld a,e; OP a;
   ld e,a` triple. Returns 1 if emitted. Fires only when the home is live in
   its register NOW (so the op acts on the live value) and there's no fused
   branch test on the result (the through-A finalize handles that). `cb_only`
   ops (the CB shifts) need CB-prefix support (absent on 808x); inc/dec are
   all-CPU. */
static int try_inplace_home_unop(FILE *out, const Func *f, const Op *op,
                                 const char *mnem, int cb_only)
{
    if (op->dst < 0 || op->dst != op->src[0]) return 0;
    if (g_hc.branch_test_kind != 0) return 0;
    if (cb_only && IS_808x()) return 0;
    if (!byte_home_holds(op->dst)) return 0;
    PhysReg pr = byte_home_phys(f, op->dst);
    if (pr == IR_PR_NONE) return 0;
    emit(out, "%s\t%s", mnem, byte_home_reg(pr));
    /* inc/dec of a register set Z from the stepped byte: a zero test of it
       right after (a counted loop's exit) needs no `ld a,r; or a`. */
    if (!opt_disabled("home-step-z") && (!strcmp(mnem, "inc") || !strcmp(mnem, "dec")))
        L.rs.z_from_v = op->dst + 1;
    byte_home_bc_written(pr);
    if (byte_home_slotbacked(pr)) L.cur_de_byte_home_dirty = 1;
    invalidate_a_cache();   /* result is in the home reg, not A */
    return 1;
}

static int gen_step(FILE *out, Func *f, const Op *op, int step)
{
    const char *mnem = step > 0 ? "inc" : "dec";
    if (step < 0 && op->dst >= 0 && (op->dst == hw.cnt || op->dst == dh.cnt)) {
        /* the region's counter: B is free inside it, and the exit copy gives BC back */
        emit(out, "%s", cd_dec_b_text());
        return 0;
    }
    if (step < 0 && op->dst >= 0 && cd_b_counter(f, op->dst)) {
        emit(out, "%s", cd_dec_b_text());
        invalidate_bc_cache();
        return 0;
    }
    /* width-1: step in A and store ONE byte. store_hl writes TWO
       bytes — clobbering the adjacent packed char slot. */
    if (op->dst >= 0 && f->vregs[op->dst].width == 1) {
        if (try_inplace_home_unop(out, f, op, mnem, 0)) return 0;
        /* A byte in an index half steps in place: `dec iyl` is one instruction
           (two bytes, 8 T) and sets Z, where the A route is load, step, store. */
        if (op->src[0] == op->dst && idxhalf_phys(f, op->dst) != IR_PR_NONE
            && !opt_disabled("idxhalf-step") && !a_has(op->dst)) {
            emit(out, "%s\t%s", mnem, idxhalf_reg(idxhalf_phys(f, op->dst)));
            L.rs.z_from_v = op->dst + 1;
            return 0;
        }
        /* A plain frame-slot byte stepped onto itself: step the slot in place
           (`dec (ix+d)`, or `dec (hl)` with the slot address in HL) and leave
           Z for a following zero test. Only when no register holds the value
           and it has no home, so the slot is the one live copy. */
        {
            int v = op->dst;
            if (op->src[0] == v && !opt_disabled("step-mem")
                && vreg_is_spilled(f, v)
                && !(f->vregs[v].flags & (IR_VREG_VOLATILE | IR_VREG_DEAD_SPILL))
                && byte_home_phys(f, v) == IR_PR_NONE
                && idxhalf_phys(f, v) == IR_PR_NONE
                && !a_has(v) && !hl_has(v) && !de_has(v) && !bc_has(v)
                && !vreg_is_remat(f, v) && !byte_remat_of(f, v)
                && !vreg_is_pr_stack(f, v) && L.af_park_depth == 0) {
                if (fp_active(f)) {
                    int ix_off = slot_ix_off(f, v);
                    if (fp_offset_fits(ix_off)) {
                        ss_note_reload(f, v);
                        require_slot(f, v);
                        emit(out, "%s\t(%s%+d)", mnem, frame_reg(), ix_off);
                        L.rs.z_from_v = v + 1;
                        return 0;
                    }
                } else {
                    ss_note_reload(f, v);
                    require_slot(f, v);
                    pending_spill_resolve();
                    emit_byte_slot_addr(out, f, v);
                    emit(out, "%s\t(hl)", mnem);
                    L.rs.z_from_v = v + 1;
                    return 0;
                }
            }
        }
        load_byte_to_a(out, f, op->src[0]);
        emit(out, "%s\ta", mnem);
        commit_a_byte(out, f, op->dst);
        /* inc/dec a leaves Z set from the stepped byte and the store that
           follows does not touch the flags, so a zero test of the result
           (a counted loop's exit) can skip its `or a`. */
        if (a_has(op->dst) && !opt_disabled("step-z")) L.rs.z_from_a = 1;
        return 0;
    }
    /* width-4: step DEHL via the library helper (carries across all four
       bytes). Long long never reaches here: ir_build routes it through the
       __i64_acc helpers. */
    if (op->dst >= 0 && f->vregs[op->dst].width == 4) {
        /* In-place step of a slot-resident long the next op does not read:
           step the slot itself with HL = &slot (l_long_inc_mhl /
           l_long_dec_mhl) instead of load + step + store. The slot is the
           live copy exactly when DEHL does not hold the value (load_to_dehl
           would read the slot). A next-op reader keeps the DEHL path, which
           leaves the value cached for it. */
        int v = op->dst;
        const Op *nx = (cur_bb && cur_op_idx + 1 < cur_bb->n_ops)
                     ? &cur_bb->ops[cur_op_idx + 1] : NULL;
        int nx_reads = 0;
        if (nx) {
            int uses[16];
            int nu = ir_op_uses(nx, uses, (int)(sizeof uses / sizeof uses[0]));
            for (int u = 0; u < nu; u++) if (uses[u] == v) nx_reads = 1;
        }
        if (v == op->src[0] && !nx_reads && !dehl_has(v)
            && ir_home_at(f, v) == IR_PR_SPILL && !vreg_is_pr_dehl(f, v)
            && slot_off(f, v) >= 0
            && !L.la.cur_dehl_dst_dead_safe && !L.la.cur_dehl_push_to_stack) {
            pending_spill_resolve();          /* HL is about to be spent */
            ss_note_reload(f, v);             /* the helper reads the slot */
            emit_acc_slot_addr(out, f, v, 0); /* HL = &slot */
            emit(out, "call\t%s", step > 0 ? "l_long_inc_mhl" : "l_long_dec_mhl");
            invalidate_hl_cache();
            invalidate_a_cache();
            return 0;
        }
        load_to_dehl(out, f, op->src[0]);
        emit(out, "call\t%s", step > 0 ? "l_inc_dehl" : "l_dec_dehl");
        store_dehl_finalize(out, f, op->dst);
        return 0;
    }
    /* Step of the word DE home in place: DE is the home, so `inc de`/`dec de`
       keeps it resident (the slot copy goes stale, as for the accumulate). */
    if (g_hc.home_is_word && op->dst == g_hc.func_whome && op->dst >= 0
        && op->src[0] == op->dst && f->vregs[op->dst].width == 2
        && !opt_disabled("de-home-step") && byte_home_holds(op->dst)) {
        emit(out, "%s\tde", mnem);
        if (hl_has(op->dst)) invalidate_hl_cache();
        if (bc_has(op->dst)) invalidate_bc_cache();
        cache_de(op->dst);
        byte_home_note(op->dst);
        L.cur_de_byte_home_dirty = 1;
        return 0;
    }
    /* idx2 stepping counter (register residency): the counter lives in the
       spare index register — step in place with `inc`/`dec <idx>` (2 bytes,
       no memory) instead of the TOS ex(sp) dance. */
    if (op->dst == op->src[0] && vreg_in_idx2(f, op->dst)) {
        emit(out, "%s\t%s", mnem, vreg_idx_name(f, op->dst));
        if (hl_has(op->dst)) invalidate_hl_cache();
        if (de_has(op->dst)) invalidate_de_cache();
        if (bc_has(op->dst)) invalidate_bc_cache();
        return 0;
    }
    /* Step a BC/DE-homed walking pointer in place instead of copying through HL.
       Require live residency, not only the assigned home. A loop body can
       borrow BC/DE, so the home does not prove that the register still has the
       value.
       EXCLUDE a call-split value: it is BC-resident only inside its span and
       its frame slot must stay coherent (write-both) — a bare step updates
       BC but NOT the slot, so a later out-of-span read can see a stale value.
       Falling through to load_to_hl, step HL, then commit_hl_word writes both. */
    int bc_resident = vreg_in_pr_bc(f, op->dst) && bc_has(op->dst);
    int de_resident = vreg_in_pr_de(f, op->dst) && de_has(op->dst);
    if (op->dst == op->src[0]
        && !(f->vregs[op->dst].flags & IR_VREG_CALL_SPLIT)
        && (bc_resident || de_resident)) {
        emit(out, "%s\t%s", mnem, bc_resident ? "bc" : "de");
        if (hl_has(op->dst)) invalidate_hl_cache();
        /* A copy of the old value in the other pair is stale now. */
        if (bc_resident && de_has(op->dst)) invalidate_de_cache();
        if (!bc_resident && bc_has(op->dst)) invalidate_bc_cache();
        if (bc_resident) cache_bc(op->dst); else cache_de(op->dst);
        return 0;
    }
    if (try_tos_step_inplace(out, f, op, step)) return 0;
    if (!hl_has(op->src[0]))
        load_to_hl(out, f, op->src[0]);
    else
        ss_note_cache_read(f, op->src[0]);
    emit(out, "%s\thl", mnem);
    commit_hl_word(out, f, op->dst);
    return 0;
}


static int gen_br(FILE *out, Func *f, const Op *op)
{
    (void)f;
    /* HL state at the destination is captured by bb_hl_out in
       lower_func — no need to invalidate here. */
    emit(out, "jp\tL_f%d_bb_%d", L.func_emit_idx, op->label);
    return 0;
}

/* The same for a float, where zero is not only the value with no bits set: -0.0 has the sign bit, and with the
   formats that keep the exponent in the last byte (0 for a zero) a sum can leave any mantissa. */
static int emit_test_float_zero(FILE *out, Func *f, int src, int w)
{
    Kind k = (src >= 0 && src < f->n_vregs) ? (Kind)f->vregs[src].kind : KIND_NONE;
    int  last_byte = c_maths_mode == MATHS_Z80 || c_maths_mode == MATHS_MBFS
                  || c_maths_mode == MATHS_MBF40 || c_maths_mode == MATHS_MBF64;

    if (k == KIND_FLOAT16 && w == 2) {
        if (!hl_has(src)) load_to_hl(out, f, src);
        else              ss_note_cache_read(f, src);
        emit(out, "ld\ta,h");
        emit(out, "add\ta,a");
        emit(out, "or\tl");
        return 1;
    }
    if (!kind_is_floating(k) || k == KIND_FLOAT16) return 0;
    if (w == 4 && (last_byte || c_maths_mode == MATHS_IEEE)) {
        load_to_dehl(out, f, src);
        emit(out, "ld\ta,d");
        if (last_byte) {
            emit(out, "or\ta");
            return 1;
        }
        emit(out, "add\ta,a");
        emit(out, "or\te");
        emit(out, "or\th");
        emit(out, "or\tl");
        return 1;
    }
    if (w > 4 && last_byte) {
        const Op *wm = wide_mem_of(f, src);
        if (wm) {
            emit(out, "ld\ta,(_%s+%d)", ir_sym_name(wm->mem.sym), (int)wm->mem.offset + c_fp_mantissa_bytes);
        } else {
            accdrop_check_read(f, src);
            require_slot(f, src);
            if (fp_active(f) && fp_offset_fits(slot_ix_off(f, src) + c_fp_mantissa_bytes)) {
                emit(out, "ld\ta,(%s%+d)", frame_reg(), slot_ix_off(f, src) + c_fp_mantissa_bytes);
            } else {
                emit(out, "ld\thl,%d", slot_off(f, src) + L.cur_sp_adjust + c_fp_mantissa_bytes);
                emit(out, "add\thl,sp");
                emit(out, "ld\ta,(hl)");
                invalidate_hl_cache();
            }
        }
        emit(out, "or\ta");
        return 1;
    }
    return 0;
}

/* Set Z iff `src` is zero, any width. width 1/2 tests HL; width 4 ORs all
   of DEHL (a bare `ld a,h;or l` misses a value whose low 16 bits are zero,
   e.g. 3.0 = 0x40400000); width 8 ORs the 8 slot bytes. Wide forms clobber
   A (and HL for width 8). For the implicit truth test of `if(x)`/`x && y`;
   an explicit `x != 0` is fused into the preceding compare instead. */
static void emit_test_zero(FILE *out, Func *f, int src)
{
    int w = (src >= 0 && src < f->n_vregs) ? f->vregs[src].width : 2;
    if (emit_test_float_zero(out, f, src, w)) return;
    if (w == 1) {
        /* Byte truth-test: the value fits in 8 bits (the narrow pass only
           routes a byte-mask AND / byte vreg here), so `or a` on the low
           byte sets Z for the whole value — no `ld h,0` widen. */
        if (L.rs.z_from_v == src + 1) return;   /* `dec (mem)` just set Z */
        if (!a_has(src)) load_byte_to_a(out, f, src);
        /* The mask that produced this byte already set Z from it (`and K`), and
           nothing has been emitted since — so the `or a` is dead. rs.z_from_a is
           cleared by any other emitted line, so this can never act on a stale
           claim. */
        else if (L.rs.z_from_a) return;
        emit(out, "or\ta");
        return;
    }
    if (w <= 2) {
        /* r4k `test hl`/`test bc`: one-op zero test (reg OR 0 → Z), no A
           clobber. `test bc` avoids the BC→HL move for a BC-resident value;
           HL/A caches stay valid (test modifies no register). */
        if (IS_RABBIT4K()) {
            if (!hl_has(src) && L.rs.bc == src) {
                ss_note_cache_read(f, src);
                emit(out, "test\tbc");
                return;
            }
            if (!hl_has(src)) load_to_hl(out, f, src);
            else              ss_note_cache_read(f, src);
            emit(out, "test\thl");
            return;
        }
        /* BC/DE-resident word zero-test: read the two halves directly rather
           than ferrying the value through HL first — `ld hl,bc; ld a,h; or l`
           becomes `ld a,b; or c`, the same saving r4k's `test bc` above takes
           for free. Only when HL does not already hold it: if it does, the
           fallback's `load_to_hl` below is already a no-op, and this would
           just spend two different bytes on the same job. Touches only A, so
           every other cache (HL, BC, DE) stays exactly as valid as before. */
        if (!hl_has(src)) {
            if (g_hc.home_is_word && src == g_hc.func_whome && byte_home_holds(src)
                && !opt_disabled("home-test-zero")) {
                ss_note_cache_read(f, src);
                emit(out, "ld\ta,d"); emit(out, "or\te");
                return;
            }
            if (bc_has(src)) { ss_note_cache_read(f, src); emit(out, "ld\ta,b"); emit(out, "or\tc"); return; }
            if (de_has(src)) { ss_note_cache_read(f, src); emit(out, "ld\ta,d"); emit(out, "or\te"); return; }
        }
        /* In-place slot word zero-test: when the tested value is dead after the
           branch (the fall-through won't reuse it — L.la.cur_br_value_dead) and
           lives in a real frame slot (not a register / not cached), OR its two
           bytes straight from memory instead of materialising the value in HL.
           Saves the `ld h,(hl); ld l,a` build (and the `ld a,h`). Any later use
           (there is none, by the dead check) would reload from the slot. */
        if (L.la.cur_br_value_dead && !hl_has(src) && !a_has(src)
            && !bc_has(src) && !de_has(src)
            && ir_home_assigned(f, src) == IR_PR_SPILL && slot_off(f, src) >= 0) {
            if (fp_active(f)) {
                int lo = slot_ix_off(f, src);
                if (fp_offset_fits(lo) && fp_offset_fits(lo + 1)) {
                    emit(out, "ld\ta,(%s%+d)", frame_reg(), lo);
                    emit(out, "or\t(%s%+d)", frame_reg(), lo + 1);
                    return;
                }
            } else {
                pending_spill_resolve();          /* free HL before we clobber it */
                emit_byte_slot_addr(out, f, src); /* HL = &slot(src) */
                emit(out, "ld\ta,(hl)");
                emit(out, "inc\thl");
                emit(out, "or\t(hl)");
                invalidate_hl_cache();
                return;
            }
        }
        if (!hl_has(src)) load_to_hl(out, f, src);
        else              ss_note_cache_read(f, src);
        emit(out, "ld\ta,h");
        emit(out, "or\tl");
        return;
    }
    if (w == 4) {
        load_to_dehl(out, f, src);
        emit(out, "ld\ta,l");
        emit(out, "or\th");
        emit(out, "or\te");
        emit(out, "or\td");          /* Z iff all 4 bytes zero */
        return;
    }
    /* width 5/6/8 (5/6-byte acc-double, long long, 8-byte double): OR all
       `w` slot bytes — using a fixed 8 would over-read a 5/6-byte double. */
    emit_acc_slot_addr(out, f, src, 0);  /* HL = &slot */
    emit(out, "ld\ta,(hl)");
    for (int i = 1; i < w; i++) {
        emit(out, "inc\thl");
        emit(out, "or\t(hl)");
    }
    invalidate_hl_cache();
}

static int gen_br_zero(FILE *out, Func *f, const Op *op)
{
    /* Phantom zero-trip guard: kept in the IR for the allocator's CFG edge, but
       provably never taken, so emit NO code — control falls through to the loop
       header via the following IR_BR. See IR_BRZ_PHANTOM / AST_LOOP_COUNTDOWN. */
    if (op->imm == IR_BRZ_PHANTOM) return 0;
    emit_test_zero(out, f, op->src[0]);
    emit(out, "jp\tz,L_f%d_bb_%d", L.func_emit_idx, op->label);
    /* For width<=2, HL still holds the tested value (`or l` doesn't touch
       HL) so rs.hl stays valid for the next op; wider forms managed
       their own caches in emit_test_zero. */
    return 0;
}

static int gen_br_cond(FILE *out, Func *f, const Op *op)
{
    if (op->src[0] == dh.cnt || op->src[0] == hw.cnt) {     /* a region's counter, in B */
        emit(out, "jp\tnz,L_f%d_bb_%d", L.func_emit_idx, op->label);
        return 0;
    }
    /* AST_LOOP_COUNTDOWN marked this exact DEC->BR_COND pair after shifting its
       private positive literal counter from N to N-1. DEC rr's 8085 K flag is
       set only for -1, exactly after N loop bodies. The 8085 write-back paths
       here preserve flags; do not generalise this to arbitrary BR_COND ops. */
    if (op->imm == IR_BRCOND_KTRIP && CPU_HAS_JP_K()) {
        if (L.k_live || f->vregs[op->src[0]].width != 2) {
            emit(out, "jp\tnk,L_f%d_bb_%d", L.func_emit_idx, op->label);
            return 0;
        }
        /* Something between the `dec` and here changed K (a far slot is written
           back with `inc hl` and `add hl,sp`). The counter was shifted to N-1, so
           the loop ends at -1: H AND L is 0xFF only then, and `inc a` makes Z. */
        load_to_hl(out, f, op->src[0]);
        emit(out, "ld\ta,h");
        emit(out, "and\tl");
        emit(out, "inc\ta");
        invalidate_a_cache();
        emit(out, "jp\tnz,L_f%d_bb_%d", L.func_emit_idx, op->label);
        return 0;
    }
    if (cd_b_counter(f, op->src[0]) || op->src[0] == hw.cnt || op->src[0] == dh.cnt) {
        /* Z comes from the `dec b` just before; otherwise test B itself. */
        if (!(cur_bb && cur_op_idx > 0 && cur_bb->ops[cur_op_idx - 1].kind == IR_DEC
              && cur_bb->ops[cur_op_idx - 1].dst == op->src[0])) {
            emit(out, "ld\ta,b");
            emit(out, "or\ta");
            invalidate_a_cache();
        }
        emit(out, "jp\tnz,L_f%d_bb_%d", L.func_emit_idx, op->label);
        return 0;
    }
    emit_test_zero(out, f, op->src[0]);
    emit(out, "jp\tnz,L_f%d_bb_%d", L.func_emit_idx, op->label);
    return 0;
}

/* v is about to be stepped in its home register: a copy of it elsewhere keeps the
   old value. */
static void drop_copies_of(int v, PhysReg home)
{
    if (L.rs.hl == v) invalidate_hl_cache();
    if (home != IR_PR_DE && L.rs.de == v) invalidate_de_cache();
    if (home != IR_PR_BC && L.rs.bc == v) invalidate_bc_cache();
}

/* Fused byte copy-loop step (`while ((*d++ = *s++))`): load *s into A, store to
   *d, step both pointers by imm (±1), then `or a; jp z` to the exit label. The
   byte rides A across the store (which preserves it) and the test — no temp
   vreg, no slot. src[0]=source ptr, src[1]=dest ptr. A pointer homed in BC/DE
   reads/writes/steps in place (`ld a,(de); inc de` / `ld (bc),a; inc bc`); a
   slot-backed pointer goes through HL (which preserves A). */
static int gen_copy_step_brz(FILE *out, Func *f, const Op *op)
{
    int s = op->src[0], d = op->src[1];
    int step = (int)op->imm;
    const char *inc = step > 0 ? "inc" : "dec";
    /* A = *s ; s += step */
    if (vreg_in_pr_bc(f, s)) {
        drop_copies_of(s, IR_PR_BC);
        emit(out, "ld\ta,(bc)"); emit(out, "%s\tbc", inc); cache_bc(s);
    } else if (vreg_in_pr_de(f, s)) {
        drop_copies_of(s, IR_PR_DE);
        emit(out, "ld\ta,(de)"); emit(out, "%s\tde", inc); cache_de(s);
    } else {
        load_to_hl(out, f, s);
        emit(out, "ld\ta,(hl)");
        emit(out, "%s\thl", inc);
        store_hl(out, f, s);
        invalidate_hl_cache();
    }
    invalidate_a_cache();          /* A holds a transient byte, no vreg claims it */
    /* *d = A ; d += step */
    if (vreg_in_pr_bc(f, d)) {
        drop_copies_of(d, IR_PR_BC);
        emit(out, "ld\t(bc),a"); emit(out, "%s\tbc", inc); cache_bc(d);
    } else if (vreg_in_pr_de(f, d)) {
        drop_copies_of(d, IR_PR_DE);
        emit(out, "ld\t(de),a"); emit(out, "%s\tde", inc); cache_de(d);
    } else {
        load_to_hl(out, f, d);
        emit(out, "ld\t(hl),a");
        emit(out, "%s\thl", inc);
        store_hl(out, f, d);
        invalidate_hl_cache();
    }
    /* test the copied byte (still in A) and branch on zero */
    emit(out, "or\ta");
    emit(out, "jp\tz,L_f%d_bb_%d", L.func_emit_idx, op->label);
    return 0;
}

/* Fused byte-deref compare-and-branch (memcmp/strcmp `if (a[i] != b[i])`):
   A = *pa; then `cp (hl)` with HL = pb; branch to label on equal (imm bit0=1)
   or not-equal (imm bit0=0). Neither deref byte touches a slot — the whole
   compare is `ld a,(pa); ld hl,pb; cp (hl); jp cc`. Built by ir_match derefcmp. */
/* The IX/IY name of a pointer homed in an index register, or NULL. The byte is
   then reached as (ix+0) / (iy+0), with no copy of the pointer into HL. */
static const char *idx_ptr_reg(const Func *f, int p)
{
    if (opt_disabled("idx-cmp-mem")) return NULL;
    if (!f || p < 0 || p >= f->n_vregs) return NULL;
    int pr = vreg_idx_home(f, p);
    if (pr != IR_PR_IX && pr != IR_PR_IY) return NULL;
    return idx_pr_name(pr);
}

static int gen_deref_cmp_br(FILE *out, Func *f, const Op *op)
{
    int pa = op->src[0], pb = op->src[1];
    int fire_on_equal = (int)(op->imm & 1);
    /* A pointer homed in IX/IY: read its byte as (iy+0), either into A or as the
       cp operand. `ld a,(bc); cp (iy+0)` is 4 bytes and 26 T against
       `push iy; pop hl; ld a,(bc); cp (hl)`, 5 bytes and 39 T. */
    {
        const char *ia = idx_ptr_reg(f, pa), *ib = idx_ptr_reg(f, pb);
        if (ia || ib) {
            int hl_used = 0;
            if (ia && ib) {
                emit(out, "ld\ta,(%s+0)", ia);
                emit(out, "cp\t(%s+0)", ib);
            } else {
                const char *ir = ia ? ia : ib;
                int other = ia ? pb : pa;           /* the pointer not in an index reg */
                if (vreg_in_pr_bc(f, other) || vreg_in_pr_de(f, other)) {
                    emit(out, "ld\ta,(%s)", vreg_in_pr_bc(f, other) ? "bc" : "de");
                    emit(out, "cp\t(%s+0)", ir);
                } else {
                    load_to_hl(out, f, other);      /* before A is read: it may use A */
                    emit(out, "ld\ta,(%s+0)", ir);
                    emit(out, "cp\t(hl)");
                    hl_used = 1;
                }
            }
            invalidate_a_cache();
            if (hl_used) invalidate_hl_cache();
            emit(out, "jp\t%s,L_f%d_bb_%d", fire_on_equal ? "z" : "nz",
                 L.func_emit_idx, op->label);
            return 0;
        }
    }
    /* We need one pointer's byte in A and the other's addressable via (hl) for
       `cp (hl)`.  The pointer *address* loads can clobber A (in sp mode a slot
       load walks the value through A: `ld a,(hl+); ld h,(hl); ld l,a`), so *pa
       must be read into A AFTER every address load — never before.  Equality is
       symmetric, so we are free to read whichever pointer is register-resident
       via (bc)/(de) and put the other in HL — and if NEITHER is BC/DE-resident
       but one is ALREADY the live HL cache (its producer left it there),
       that must be preserved (pushed) before the other one's load_to_hl
       clobbers it, not discarded on the assumption that "neither resident"
       means HL is free to overwrite. */
    if (vreg_in_pr_bc(f, pa) || vreg_in_pr_de(f, pa)) {
        /* pa resident: HL = pb first (address load clobbers A harmlessly),
           then read *pa via its register last. */
        const char *reg = vreg_in_pr_bc(f, pa) ? "bc" : "de";
        load_to_hl(out, f, pb);
        emit(out, "ld\ta,(%s)", reg);   /* A = *pa */
        emit(out, "cp\t(hl)");          /* vs *pb */
    } else if (vreg_in_pr_bc(f, pb) || vreg_in_pr_de(f, pb)) {
        /* pb resident: symmetric — HL = pa, read *pb via its register. */
        const char *reg = vreg_in_pr_bc(f, pb) ? "bc" : "de";
        load_to_hl(out, f, pa);
        emit(out, "ld\ta,(%s)", reg);   /* A = *pb */
        emit(out, "cp\t(hl)");          /* vs *pa */
    } else if (hl_has(pa)) {
        /* pa is ALREADY the live HL cache (its producer, e.g. an address
           ADD, left it there and nothing has evicted it yet) — the first
           load_to_hl below would silently clobber it before it's ever
           read, since load_to_hl only guarantees ITS OWN target ends up
           in HL, not that anything already there survives. Mirror of the
           BC/DE-resident cases above: push the value HL already holds
           FIRST, load the other pointer, then pop it back. */
        ss_note_cache_read(f, pa);
        emit_sp(out, 2, "push\thl");
        load_to_hl(out, f, pb);
        emit(out, "ld\ta,(hl)");        /* A = *pb */
        emit_sp(out, -2, "pop\thl");           /* HL = pa */
        emit(out, "cp\t(hl)");          /* vs *pa */
    } else if (hl_has(pb)) {
        /* Symmetric: pb already lives in HL. */
        ss_note_cache_read(f, pb);
        emit_sp(out, 2, "push\thl");
        load_to_hl(out, f, pa);
        emit(out, "ld\ta,(hl)");        /* A = *pa */
        emit_sp(out, -2, "pop\thl");           /* HL = pb */
        emit(out, "cp\t(hl)");          /* vs *pb */
    } else {
        /* Neither resident: both addresses come via HL, so load pb, stack it,
           load pa, read *pa, restore pb.  Uses only HL/A/stack — BC and DE (which
           may hold other loop-resident values) are left untouched. */
        load_to_hl(out, f, pb);
        emit_sp(out, 2, "push\thl");
        load_to_hl(out, f, pa);
        emit(out, "ld\ta,(hl)");        /* A = *pa */
        emit_sp(out, -2, "pop\thl");           /* HL = pb */
        emit(out, "cp\t(hl)");          /* vs *pb */
    }
    invalidate_a_cache();
    invalidate_hl_cache();
    /* Z set iff *pa == *pb. */
    emit(out, "jp\t%s,L_f%d_bb_%d", fire_on_equal ? "z" : "nz",
         L.func_emit_idx, op->label);
    return 0;
}

static int gen_extract_byte(FILE *out, Func *f, const Op *op)
{
    /* dst = byte k of width-4 src[0] (k = imm, 0..3). DEHL cache hit:
       one register copy (L=b0 H=b1 E=b2 D=b3). Slot-resident: one
       byte load from slot+k (little-endian layout). */
    int x = op->src[0];
    int k = (int)op->imm;
    if (dehl_has(x)) {
        /* DEHL-cache invariant: BC = low half, DE = high half; HL only
           holds the low half when rs.hl advertises it. In sp mode the
           producer's spill walks HL through the slot (HL = slot+3 after),
           so bytes 0/1 MUST come from C/B — reading L/H returns slot-address
           bytes. (fp unaffected: ix-rel spills preserve HL.) */
        static const char *hl_for_byte[4] = { "l", "h", "e", "d" };
        static const char *bc_for_byte[4] = { "c", "b", "e", "d" };
        const char **rb = (L.rs.hl == x) ? hl_for_byte
                                             : bc_for_byte;
        emit(out, "ld\ta,%s", rb[k & 3]);
    } else if (vreg_in_idx2(f, x) && f->vregs[x].width == 2 && (unsigned)k <= 1) {
        /* Whole width-2 vreg lives in the spare index register (no stack slot):
           the slot read below would address slot_off == NO_SLOT (-1) below sp.
           Byte 0 = low, byte 1 = high. z80/z80n read the index half directly;
           the rest (ez80/kc160/rabbit/z180 — no usable index-half byte access)
           recover the word into HL (push/pop) and take the byte. */
        if ((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N()) {
            emit(out, "ld\ta,%s%s", vreg_idx_name(f, x), k == 0 ? "l" : "h");
        } else {
            emit_idx_word_to_reg(out, f, x, "hl");
            emit(out, k == 0 ? "ld\ta,l" : "ld\ta,h");
            invalidate_hl_cache();
        }
    } else if (fp_active(f)
               && fp_offset_fits(slot_ix_off(f, x) + k)) {
        emit(out, "ld\ta,(%s%+d)", frame_reg(), slot_ix_off(f, x) + k);
    } else {
        int off = slot_off(f, x) + L.cur_sp_adjust + k;
        emit(out, "ld\thl,%d", off);
        emit(out, "add\thl,sp");
        emit(out, "ld\ta,(hl)");
        invalidate_hl_cache();
    }
    int dw = (op->dst >= 0 && op->dst < f->n_vregs)
           ? f->vregs[op->dst].width : 1;
    if (dw == 2) {
        /* Zero-extended into HL (the table-index shape). */
        emit(out, "ld\tl,a");
        emit(out, "ld\th,0");
        commit_hl_word(out, f, op->dst);
        return 0;
    }
    commit_a_byte(out, f, op->dst);
    return 0;
}

/* DEHL rotated left by 1..5 bits on the 8080 family, which has no CB rotates.
   BC is free: a width-4 value keeps every BC home away. */
static void emit_rotl_dehl_808x(FILE *out, const Func *f, int bits)
{
    if (IS_8085() || bits == 1) {
        for (int i = 0; i < bits; i++) {
            emit(out, "add\thl,hl");
            if (IS_8085()) {
                emit(out, "rl\tde");                 /* RDEL */
            } else {
                emit(out, "ld\ta,e"); emit(out, "rla"); emit(out, "ld\te,a");
                emit(out, "ld\ta,d"); emit(out, "rla"); emit(out, "ld\td,a");
            }
            emit_skip(out, f, "nc", 1);
            emit(out, "inc\tl");
        }
        return;
    }
    /* Each half shifted on its own, its top bits collected in A; each half's
       top bits are then the other half's low bits. */
    for (int half = 0; half < 2; half++) {
        emit(out, "xor\ta");
        for (int i = 0; i < bits; i++) {
            emit(out, "add\thl,hl");
            emit(out, "rla");
        }
        if (half == 0) {
            emit(out, "ld\tc,a");
            emit_ex_de_hl(out);
        }
    }
    emit(out, "or\te");
    emit(out, "ld\te,a");
    emit(out, "ld\ta,c");
    emit(out, "or\tl");
    emit(out, "ld\tl,a");
    emit_ex_de_hl(out);
}

/* DEHL rotated right by one bit through A. */
static void emit_rotr1_dehl_808x(FILE *out)
{
    static const char r[] = "dehl";
    emit(out, "ld\ta,l");
    emit(out, "rrca");                               /* CY = the wrapped bit */
    for (int i = 0; i < 4; i++) {
        emit(out, "ld\ta,%c", r[i]);
        emit(out, "rra");
        emit(out, "ld\t%c,a", r[i]);
    }
}

static int gen_rotl(FILE *out, Func *f, const Op *op)
{
    /* Long rotate-left by a constant (ir_opt_fuse_rotl). One
       cache-served read of the source, then a byte permutation of
       D/E/H/L (rot 8 = 5-inst cycle, rot 16 = ex de,hl, rot 24 =
       reverse cycle) plus at most 4 single-bit rotates in whichever
       direction is shorter. Only the live registers move — no count
       loops, no shift-temp spills, no 4-byte OR. */
    int w = (op->dst >= 0 && op->dst < f->n_vregs)
          ? f->vregs[op->dst].width : 2;
    if (w == 2) {
        /* Width-2 rotate by 8 = a byte swap of HL, which is three register
           moves. This is what the big-endian byte-pack fold lowers to, so no
           IR_BSWAP op is needed at this width (a width-4 byte REVERSE is not
           any rotation, and does need one). Other width-2 counts have no
           caller yet — the matcher only ever emits 8. */
        if ((op->imm & 15) != 8) {
            fprintf(stderr, "ir_lower: IR_ROTL width 2 count %d unsupported\n",
                    (int)(op->imm & 15));
            return -1;
        }
        load_to_hl(out, f, op->src[0]);
        emit(out, "ld\ta,h");
        emit(out, "ld\th,l");
        emit(out, "ld\tl,a");
        invalidate_a_cache();
        hl_about_to_change(-1);
        commit_hl_word(out, f, op->dst);
        return 0;
    }
    if (w != 4) {
        fprintf(stderr, "ir_lower: IR_ROTL width %d unsupported\n", w);
        return -1;
    }
    int n = (int)(op->imm & 31);
    /* load_to_dehl recovers HL from BC (DEHL invariant is BC=low, HL not
       guaranteed — permuting junk HL would corrupt the result). */
    load_to_dehl(out, f, op->src[0]);
    int byte_rot = n >> 3;
    int bits = n & 7;
    int right = 0;
    if (bits > (IS_808x() ? 5 : 4)) {
        /* e.g. rot 7 = byte-rot 8 then bit-rot RIGHT 1. */
        byte_rot = (byte_rot + 1) & 3;
        right = 8 - bits;
        bits = 0;
    }
    switch (byte_rot) {
    case 1:                              /* (b3 b2 b1 b0) <- rotl8 */
        emit(out, "ld\ta,d");
        emit(out, "ld\td,e");
        emit(out, "ld\te,h");
        emit(out, "ld\th,l");
        emit(out, "ld\tl,a");
        break;
    case 2:                              /* rotl16: swap halves */
        emit_ex_de_hl(out);
        break;
    case 3:                              /* rotr8 */
        emit(out, "ld\ta,l");
        emit(out, "ld\tl,h");
        emit(out, "ld\th,e");
        emit(out, "ld\te,d");
        emit(out, "ld\td,a");
        break;
    }
    if (IS_808x()) {
        if (bits) emit_rotl_dehl_808x(out, f, bits);
        for (int i = 0; i < right; i++) emit_rotr1_dehl_808x(out);
        invalidate_a_cache();
        bits = right = 0;
    }
    for (int i = 0; i < bits; i++) {
        /* 32-bit left rotate by 1: shift left, wrap bit31 into bit0
           (L bit0 is 0 after the shift; inc sets it). */
        emit(out, "add\thl,hl");
        emit(out, "rl\te");
        emit(out, "rl\td");
        emit_skip(out, f, "nc", 1);
        emit(out, "inc\tl");
    }
    for (int i = 0; i < right; i++) {
        /* 32-bit right rotate by 1. The bit that has to wrap into bit31
           is bit0 of L, and it is known BEFORE the shift — so seed the
           carry with it and let `rr d` shift it in, rather than shifting
           it out of L and branching to put it back:

               ld a,l / rrca      carry <- bit0 of L   (2 bytes)
               rr d ...           wraps it into bit31

           vs. srl d / ... / jr nc,+2 / set 7,d, which is 2 bytes longer
           and branches once per rotated bit. `ld a,l` clobbers A; the
           vemit A-tracker drops the belief on any line that writes A.
           (rrca, not rlca: RRCA moves bit0 of A into carry.) */
        emit(out, "ld\ta,l");
        emit(out, "rrca");
        emit(out, "rr\td");
        emit(out, "rr\te");
        emit(out, "rr\th");
        emit(out, "rr\tl");
    }
    /* DEHL physically permuted: every prior register claim is stale
       (incl. BC's low-half mirror). */
    invalidate_hl_bc();
    store_dehl_finalize(out, f, op->dst);
    return 0;
}

static void emit_hl_add_offset(FILE *out, int off, int use_bc, int avoid_bc);

/* The four-byte store through a pointer that immediately follows this IR_BSWAP
   and is the reverse's only reader, or NULL. The store is the plain case: no
   volatile, bank switch, post-step or store chain, a full-word element, a small
   offset, and a base that does not live in BC (BC holds the value). */
static const Op *bswap_store_of(const Func *f, const Op *op)
{
    if (opt_disabled("bswap-fuse") || IS_GBZ80()) return NULL;
    if (op->dst < 0 || !cur_bb || cur_op_idx < 0 || cur_op_idx + 1 >= cur_bb->n_ops)
        return NULL;
    if (&cur_bb->ops[cur_op_idx] != op) return NULL;
    const Op *st = &cur_bb->ops[cur_op_idx + 1];
    if (st->kind != IR_ST_MEM || st->src[0] != op->dst) return NULL;
    if (st->mem.kind != IR_MEM_VREG || st->mem.base < 0 || st->mem.base == op->src[0])
        return NULL;
    if (st->mem.volatile_ || st->mem.post_step || st->mem.chain || mem_bank_fn(&st->mem))
        return NULL;
    if (kind_scalar_width(st->mem.elem) != 4) return NULL;
    if (st->mem.offset < -3 || st->mem.offset > 3) return NULL;
    if (vreg_in_pr_bc(f, st->mem.base)) return NULL;
    if (find_unique_use(f, op->dst) != st) return NULL;
    if (cur_bb->live_out && ir_bitset_get((const BitSet *)cur_bb->live_out, op->dst))
        return NULL;
    if (f->vregs[op->dst].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE)) return NULL;
    return st;
}

/* IR_BSWAP: DEHL = byte reverse of DEHL. D<->L and E<->H swap through A. */
static int gen_bswap(FILE *out, Func *f, const Op *op)
{
    if (op->dst < 0 || f->vregs[op->dst].width != 4
        || f->vregs[op->src[0]].width != 4) {
        fprintf(stderr, "ir_lower: IR_BSWAP needs a width-4 operand and result\n");
        return -1;
    }
    const Op *st = bswap_store_of(f, op);
    if (st) {
        /* The next op stores this reverse through a pointer and nothing else
           reads it: write the source's bytes in reverse order and never form
           the reversed value. Needs the value in DE:BC (B = H, C = L), so HL is
           free for the address. */
        load_to_dehl(out, f, op->src[0]);
        if (!dehl_has(op->src[0])) emit(out, "ld\tbc,hl");
        if (!hl_has(st->mem.base))
            load_to_hl(out, f, st->mem.base);
        else
            ss_note_cache_read(f, st->mem.base);
        emit_hl_add_offset(out, st->mem.offset, 0, 0);       /* inc/dec only */
        emit(out, "ld\t(hl),d");
        emit(out, "inc\thl");
        emit(out, "ld\t(hl),e");
        emit(out, "inc\thl");
        emit(out, "ld\t(hl),b");
        emit(out, "inc\thl");
        emit(out, "ld\t(hl),c");
        invalidate_hl_cache();          /* DE and BC are untouched: the DEHL cache stays */
        note_wide_def(op->dst);
        note_wide_noslot(op->dst);      /* the reversed value is never formed */
        L.la.cur_skip_next_op = 1;      /* the store is done */
        return 0;
    }
    load_to_dehl(out, f, op->src[0]);
    if (!opt_disabled("bswap-bc")) {
        /* The reverse of D,E,H,L is L,H,E,D in D,E,B,C order: the high half is
           the old L,H and the low half the old E,D. Build it as DE = high and
           BC = low, with HL left as junk, which is the form every consumer
           accepts (a reader that wants HL takes it from BC). */
        emit(out, "ld\tc,d");
        emit(out, "ld\tb,e");
        emit(out, "ld\te,h");
        emit(out, "ld\td,l");
        invalidate_hl_bc();
        L.la.cur_dehl_bc_is_low = 1;
        store_dehl_finalize(out, f, op->dst);
        return 0;
    }
    emit(out, "ld\ta,l");
    emit(out, "ld\tl,d");
    emit(out, "ld\td,a");
    emit(out, "ld\ta,h");
    emit(out, "ld\th,e");
    emit(out, "ld\te,a");
    invalidate_a_cache();
    invalidate_hl_bc();                 /* DEHL permuted: BC's low-half mirror is stale */
    store_dehl_finalize(out, f, op->dst);
    return 0;
}

/* 8080 family and gbz80 have no `ldir` (z80asm makes it a library call), so
   count the bytes inline: C alone up to 256, else C inside B. `body` is one
   byte's work. BC is clobbered; the caller saves a tenant. */
static void emit_counted_loop(FILE *out, int n, const char *const *body, int n_body)
{
    int lbl = L.cmp_label_counter++;
    if (n <= 256) emit(out, "ld\tc,%d", n & 0xff);
    else emit(out, "ld\tbc,%d", (((n + 255) >> 8) << 8) | (n & 0xff));
    fprintf(out, "L_f%d_block_loop_%d:\n", L.func_emit_idx, lbl);
    for (int i = 0; i < n_body; i++) emit(out, "%s", body[i]);
    emit(out, "dec\tc");
    emit(out, "jr\tnz,L_f%d_block_loop_%d", L.func_emit_idx, lbl);
    if (n > 256) {
        emit(out, "dec\tb");
        emit(out, "jr\tnz,L_f%d_block_loop_%d", L.func_emit_idx, lbl);
    }
}

/* Inlined const-count memset (IR_MEMSET): src[0] = dst pointer,
   src[1] = fill byte value, imm = count (>0). Loads the fill byte
   into E (load_to_de leaves the low byte there) and the dst pointer into
   HL (load_to_hl preserves DE).

   Small counts (<=8): unroll `ld (hl),e; inc hl`. Uses E (not A, not B)
   so it neither disturbs a byte-cache nor clobbers a PR_BC tenant. HL is
   left junk → invalidate.

   Mid counts (9..255): a `djnz` fill loop (`ld b,N; ld (hl),e; inc hl;
   djnz`). 6 bytes — 3 smaller than the ldir form — at the cost of 5 T/
   byte (26 vs 21), so the size win runs ~42 T at N=9 up to ~1.3k T near
   N=255. Chosen for size, since avoiding the library call is the point.

   Large counts (>=256, B can't hold the count): overlapping-`ldir` fill
   — store the byte once at dst, then `ld d,h; ld e,l; inc de; ld bc,N-1;
   ldir` copies it forward (each step reads the byte just written), a
   constant 9 bytes.

   Both clobber BC/DE/HL: DE is a reload-safe cache (cleared below); a
   live PR_BC tenant is saved/restored around the loop (djnz writes B). */
static int gen_memset(FILE *out, Func *f, const Op *op)
{
    int n = (int)op->imm;
    if (n <= 0) return 0;
    load_to_de(out, f, op->src[1]);   /* DE = fill value; E = low byte */
    load_to_hl(out, f, op->src[0]);   /* HL = dst (preserves DE) */
    if (n <= 8) {
        for (int i = 0; i < n; i++) {
            emit(out, "ld\t(hl),e");
            if (i < n - 1) emit(out, "inc\thl");
        }
        invalidate_hl_cache();
        return 0;
    }
    int bc_live = (L.rs.bc >= 0);
    int save_bc = L.rs.bc;
    if (bc_live) emit(out, "push\tbc");
    if (IS_808x() || IS_GBZ80()) {
        /* gbz80 steps HL in the store only from A; the 8080 family has no such
           store, and `ld (hl),e; inc hl` costs the same from either. */
        static const char *const body_e[] = { "ld\t(hl+),e" };
        static const char *const body_a[] = { "ld\t(hl+),a" };
        if (IS_GBZ80()) emit(out, "ld\ta,e");
        emit_counted_loop(out, n, IS_GBZ80() ? body_a : body_e, 1);
    } else if (n < 256) {
        int lbl = L.cmp_label_counter++;
        emit(out, "ld\tb,%d", n);
        fprintf(out, "L_f%d_memset_loop_%d:\n", L.func_emit_idx, lbl);
        emit(out, "ld\t(hl),e");
        emit(out, "inc\thl");
        emit(out, "djnz\tL_f%d_memset_loop_%d", L.func_emit_idx, lbl);
    } else {
        emit(out, "ld\t(hl),e");      /* dst[0] = fill */
        emit_hl_to_de(out);
        emit(out, "inc\tde");         /* DE = dst+1, HL = dst */
        emit(out, "ld\tbc,%d", n - 1);
        emit(out, "ldir");
    }
    if (bc_live) emit(out, "pop\tbc");
    invalidate_hl_cache();            /* HL/DE/DEHL/A all junk now */
    if (bc_live) L.rs.bc = save_bc; /* pop restored BC */
    return 0;
}

/* Inlined const-count memcpy (IR_MEMCPY): src[0] = dst pointer,
   src[1] = src pointer, imm = count (>0). Loads dst into DE and src into
   HL (load_to_hl preserves DE).

   Tiny counts (<=3): unroll `ldi` (16T/2B per byte) when BC is free — it
   beats the A-based `ld a,(hl); ld (de),a; inc hl; inc de` (26T/4B) on both
   time and size. `ldi` clobbers BC (dec bc), so when a PR_BC tenant is live
   fall back to the A-based copy (a tiny copy isn't worth a push/pop bc).

   Larger counts: `ld bc,N; ldir` (HL=src → DE=dst). Clobbers BC/DE/HL;
   DE is a reload-safe cache (cleared below); a live PR_BC tenant is
   saved/restored. HL/DE are left junk → invalidate. */
/* Block-copy `n` bytes from (HL) to (DE). Precondition: HL=src, DE=dst.
   Clobbers HL/DE/A (caches invalidated); a live PR_BC tenant is saved and
   restored. CPU-portable: z80 unrolls `ldi` (or `ldir` for n>3); 808x+gbz80
   have no `ldi`/`ldir`, so tiny counts use the A-based byte loop and larger
   counts emit `ldir`, which z80asm lowers to the __z80asm__ldir lib helper.
   Shared by gen_memcpy and gen_push_struct. */
static void emit_block_copy(FILE *out, Func *f, int n)
{
    (void)f;
    if (n <= 0) return;
    if (n <= 3) {
        if (L.rs.bc < 0 && (!(IS_808x() || IS_GBZ80()))) {
            for (int i = 0; i < n; i++) emit(out, "ldi");
        } else {
            for (int i = 0; i < n; i++) {
                emit(out, "ld\ta,(hl)");
                emit(out, "ld\t(de),a");
                if (i < n - 1) {
                    emit(out, "inc\thl");
                    emit(out, "inc\tde");
                }
            }
        }
        invalidate_hl_cache();        /* clears HL/DE/A caches */
        return;
    }
    int bc_live  = (L.rs.bc >= 0);
    int save_bc  = L.rs.bc;
    if (bc_live) emit(out, "push\tbc");
    if (IS_808x() || IS_GBZ80()) {
        static const char *const body[] = { "ld\ta,(hl+)", "ld\t(de+),a" };
        emit_counted_loop(out, n, body, 2);
    } else {
        emit(out, "ld\tbc,%d", n);
        emit(out, "ldir");
    }
    if (bc_live) emit(out, "pop\tbc");
    invalidate_hl_cache();
    if (bc_live) L.rs.bc = save_bc;
}

static int gen_memcpy(FILE *out, Func *f, const Op *op)
{
    int n = (int)op->imm;
    if (n <= 0) return 0;
    load_to_de(out, f, op->src[0]);   /* DE = dst */
    load_to_hl(out, f, op->src[1]);   /* HL = src (preserves DE) */
    emit_block_copy(out, f, n);
    return 0;
}

/* IR_PUSH_STRUCT: allocate imm bytes on the data stack and block-copy the
   struct (address in src[0]) into it, so byte i lands at sp+i (natural order,
   exact size) — matches sccz80's struct-arg push (codegen.c:1041-1050) and
   SDCC sdcccall(0). For n>3 the copy uses `ldir`; on 808x/gbz80 z80asm lowers
   that to a __z80asm__ldir call whose return address sits below the freshly
   allocated region, so it doesn't clobber the copied bytes. */
static int gen_push_struct(FILE *out, Func *f, const Op *op)
{
    int size = (int)op->imm;
    if (size <= 0) return 0;
    load_to_hl(out, f, op->src[0]);   /* HL = struct source address */
    emit_ex_de_hl(out);           /* DE = source */
    emit(out, "ld\thl,%d", -size);
    emit(out, "add\thl,sp");
    emit(out, "ld\tsp,hl");           /* sp = allocated top; HL = dst */
    emit_ex_de_hl(out);           /* HL = source, DE = dst */
    emit_block_copy(out, f, size);
    L.cur_sp_adjust += size;
    invalidate_hl_bc();
    return 0;
}

/* Inlined __builtin_strcpy (IR_STRCPY): src[0] = dst, src[1] = src.
   DE = dst, HL = src, then a NUL-terminated copy loop:
   `xor a; L: cp (hl); ldi; jr nz,L` — cp sets Z when *src==0 (ldi
   leaves Z untouched, only touching P/V), so the NUL is copied and the
   loop exits. `ldi` decrements BC: a live PR_BC tenant is saved/
   restored. Returns dst (the dst vreg reaches its readers via its slot;
   HL/DE/A left junk → invalidate). */
static int gen_strcpy(FILE *out, Func *f, const Op *op)
{
    int lbl = L.cmp_label_counter++;
    load_to_de(out, f, op->src[0]);   /* DE = dst */
    load_to_hl(out, f, op->src[1]);   /* HL = src (preserves DE) */
    int bc_live = (L.rs.bc >= 0);
    int save_bc = L.rs.bc;
    if (bc_live) emit(out, "push\tbc");
    emit(out, "xor\ta");
    fprintf(out, "L_f%d_strcpy_%d:\n", L.func_emit_idx, lbl);
    emit(out, "cp\t(hl)");
    emit(out, "ldi");
    emit(out, "jr\tnz,L_f%d_strcpy_%d", L.func_emit_idx, lbl);
    if (bc_live) emit(out, "pop\tbc");
    invalidate_hl_cache();
    if (bc_live) L.rs.bc = save_bc;
    return 0;
}

/* Inlined __builtin_strchr (IR_STRCHR): dst = result, src[0] = string,
   src[1] = char vreg (or -1 + imm for a literal char). HL = string,
   E = search char, then a scan loop:
       L: ld a,(hl); cp e; jr z,END   ; match → HL points at it
          and a; inc hl; jr nz,L      ; not NUL → keep scanning
          ld h,a; ld l,h              ; hit NUL (a==0) → HL = NULL
       END:
   Pure read (no memory write); result HL stored to dst. */
static int gen_strchr(FILE *out, Func *f, const Op *op)
{
    int start = L.cmp_label_counter++;
    int end   = L.cmp_label_counter++;
    if (op->src[1] >= 0) {
        load_to_de(out, f, op->src[1]);   /* E = search char (low byte) */
        load_to_hl(out, f, op->src[0]);   /* HL = string (preserves DE) */
    } else {
        load_to_hl(out, f, op->src[0]);   /* HL = string */
        emit(out, "ld\te,%d", (int)(op->imm & 0xff));
        invalidate_de_cache();            /* E no longer caches a vreg */
    }
    fprintf(out, "L_f%d_strchr_%d:\n", L.func_emit_idx, start);
    emit(out, "ld\ta,(hl)");
    emit(out, "cp\te");
    emit(out, "jr\tz,L_f%d_strchr_%d", L.func_emit_idx, end);
    emit(out, "and\ta");
    emit(out, "inc\thl");
    emit(out, "jr\tnz,L_f%d_strchr_%d", L.func_emit_idx, start);
    emit(out, "ld\th,a");                 /* a==0 here → HL = 0 (NULL) */
    emit(out, "ld\tl,h");
    fprintf(out, "L_f%d_strchr_%d:\n", L.func_emit_idx, end);
    /* Result is in HL (rs.hl still claims the string vreg — stale, but
       the finalize below overwrites it). The loop clobbered A and (const
       path) E → drop those claims. */
    L.rs.a = -1;
    invalidate_de_cache();
    commit_hl_word(out, f, op->dst);
    return 0;
}

static int gen_poststep(FILE *out, Func *f, const Op *op)
{
    /* dst = old value of src[0]; src[0] += imm (+1 / -1). The stepped
       var is always slot-resident (the allocator pins POSTSTEP's
       src[0] to a slot). Leaves HL = the OLD value, dst cached. */
    int x  = op->src[0];
    int up = (op->imm > 0);
    /* The stepped var is the word DE home: HL = old, then step DE in place. */
    if (g_hc.home_is_word && x >= 0 && x == g_hc.func_whome
        && f->vregs[x].width == 2 && byte_home_holds(x)
        && !opt_disabled("de-poststep")) {
        emit(out, "ld\thl,de");
        emit(out, up ? "inc\tde" : "dec\tde");
        invalidate_hl_cache();
        cache_de(x);
        byte_home_note(x);
        L.cur_de_byte_home_dirty = 1;
        commit_hl_word(out, f, op->dst);
        return 0;
    }
    /* A counter homed in a spare index register: HL = old, then step the
       register. An integer POSTSTEP subject is a counter, not a walking
       pointer, so the index packs may home it; such a home has no slot. */
    if (x >= 0 && x < f->n_vregs && f->vregs[x].width == 2 && vreg_in_idx2(f, x)) {
        const char *r = vreg_idx_name(f, x);
        if (r) {
            emit_idx_word_to_reg(out, f, x, "hl");
            emit(out, up ? "inc\t%s" : "dec\t%s", r);
            invalidate_hl_cache();
            commit_hl_word(out, f, op->dst);
            return 0;
        }
    }
    /* `while (n--)` on a word in its frame slot: step and zero test together. The low byte
       is tested first, and the high byte is touched only when the low byte borrows:
           ld a,(n); dec (n); or a; jr nz,L; or (n+1); jp z,exit; dec (n+1); L:
       about 55 T a pass against 95-105 T for the load, step, store and test through HL. On
       the exit edge only the low byte has stepped, so n must be dead there. At the top of the
       stack `pop hl; ld a,h; or l; dec hl; push hl` is shorter and faster still. The lines
       tagged `;cold` run once in 256 passes; render_ticks leaves them out of the estimate. */
    if (op->imm == -1 && x >= 0 && x < f->n_vregs && f->vregs[x].width == 2
        && op->dst >= 0 && f->vregs[op->dst].width == 2
        && cur_bb && cur_op_idx + 1 < cur_bb->n_ops && !opt_disabled("poststep-test")
        && !(f->vregs[x].flags & (IR_VREG_VOLATILE | IR_VREG_ADDR_TAKEN | IR_VREG_NO_SLOT
                                  | IR_VREG_DEAD_SPILL))
        && ir_home_assigned(f, x) == IR_PR_SPILL && slot_off(f, x) >= 0) {
        const Op *bz = &cur_bb->ops[cur_op_idx + 1];
        const BB *xb = (bz->kind == IR_BR_ZERO && bz->src[0] == op->dst
                        && bz->imm != IR_BRZ_PHANTOM) ? bb_of_id(f, bz->label) : NULL;
        int fp = fp_active(f) && fp_offset_fits(slot_ix_off(f, x))
                 && fp_offset_fits(slot_ix_off(f, x) + 1);
        /* the 8085 forms the slot address as `ld de,sp+N; ex de,hl`, which leaves DE holding the
           old HL: not while DE carries a value */
        int de_busy = IS_8085() && !fp
            && (L.rs.de >= 0 || L.rs.dehl >= 0 || L.cur_func_ehome >= 0 || g_hc.func_whome >= 0);
        if (xb && !de_busy && find_unique_use(f, op->dst) == bz && xb->live_in
            && !ir_bitset_get((const BitSet *)xb->live_in, x)) {
            int tos = !opt_disabled("poststep-test-tos")
                && (fp_tos_slot(f, x)
                    || (!fp_active(f) && tos_pushpop_ok(f) && L.cur_sp_adjust == 0
                        && slot_off(f, x) == 0));
            int n = tos ? 0 : L.cmp_label_counter++;
            if (tos) {
                if (L.lazy_spill_on && L.pending_spill_v >= 0) pending_spill_resolve();
                ss_note_reload(f, x);
                emit_pop_hl(out);
                emit(out, "ld\ta,h");
                emit(out, "or\tl");
                emit(out, "dec\thl");
                emit(out, "push\thl");
                emit(out, "jp\tz,L_f%d_bb_%d", L.func_emit_idx, bz->label);
                invalidate_hl_cache();
            } else if (fp) {
                int d = slot_ix_off(f, x);
                ss_note_reload(f, x);
                emit(out, "ld\ta,(%s%+d)", frame_reg(), d);
                emit(out, "dec\t(%s%+d)", frame_reg(), d);
                emit(out, "or\ta");
                emit(out, "jr\tnz,L_f%d_pd_%d", L.func_emit_idx, n);
                emit(out, "or\t(%s%+d)\t;cold", frame_reg(), d + 1);
                emit(out, "jp\tz,L_f%d_bb_%d", L.func_emit_idx, bz->label);
                emit(out, "dec\t(%s%+d)\t;cold", frame_reg(), d + 1);
                fprintf(out, "L_f%d_pd_%d:\n", L.func_emit_idx, n);
                if (hl_has(x)) invalidate_hl_cache();
            } else {
                ss_note_reload(f, x);
                emit(out, "ld\thl,%d", slot_off(f, x) + L.cur_sp_adjust);
                emit(out, "add\thl,sp");
                emit(out, "ld\ta,(hl)");
                emit(out, "dec\t(hl)");
                emit(out, "or\ta");
                emit(out, "jr\tnz,L_f%d_pd_%d", L.func_emit_idx, n);
                emit(out, "inc\thl\t;cold");
                emit(out, "or\t(hl)\t;cold");
                emit(out, "jp\tz,L_f%d_bb_%d", L.func_emit_idx, bz->label);
                emit(out, "dec\t(hl)\t;cold");
                fprintf(out, "L_f%d_pd_%d:\n", L.func_emit_idx, n);
                invalidate_hl_cache();
            }
            if (de_has(x)) invalidate_de_cache();
            if (bc_has(x)) invalidate_bc_cache();
            invalidate_a_cache();
            L.la.cur_skip_next_op = 1;
            return 0;
        }
    }
    if (fp_active(f)
        && fp_offset_fits(slot_ix_off(f, x))
        && fp_offset_fits(slot_ix_off(f, x) + 1)) {
        int d = slot_ix_off(f, x);
        if (!hl_has(x)) {
            ss_note_reload(f, x);
            emit(out, "ld\tl,(%s%+d)", frame_reg(), d);
            emit(out, "ld\th,(%s%+d)", frame_reg(), d + 1);
        } else {
            ss_note_cache_read(f, x);
        }
        emit(out, up ? "inc\thl" : "dec\thl");
        emit(out, "ld\t(%s%+d),l", frame_reg(), d);
        emit(out, "ld\t(%s%+d),h", frame_reg(), d + 1);
        emit(out, up ? "dec\thl" : "inc\thl");   /* HL = old */
    } else {
        /* Arithmetic in DE, single stack calc, no ex-shuffles. When
           DE holds a live cached value, pay push/pop (11+10T) to keep
           the DE / DEHL caches valid — usually cheaper than the
           downstream reload they'd otherwise eat. */
        int de_live = (L.rs.de >= 0 || L.rs.dehl >= 0);
        int save_de = de_has(x) ? -1 : L.rs.de;     /* a copy of x is now old */
        int save_dehl = L.rs.dehl;
        int save_dehl_stale = L.rs.dehl_stale;
        if (bc_has(x)) invalidate_bc_cache();
        /* The top stack word steps through HL alone, which ends as the old value. */
        if (!fp_active(f) && tos_pushpop_ok(f) && L.cur_sp_adjust == 0
            && slot_off(f, x) == 0 && !opt_disabled("poststep-tos")) {
            if (L.lazy_spill_on && L.pending_spill_v >= 0) pending_spill_resolve();
            ss_note_reload(f, x);
            emit_pop_hl(out);
            emit(out, up ? "inc\thl" : "dec\thl");
            emit(out, "push\thl");
            emit(out, up ? "dec\thl" : "inc\thl");
            invalidate_hl_cache();
            L.rs.de = save_de;
            L.rs.dehl = save_dehl;
            L.rs.dehl_stale = save_dehl_stale;
            commit_hl_word(out, f, op->dst);
            return 0;
        }
        if (de_live)
            emit(out, "push\tde");
        ss_note_reload(f, x);
        int off = slot_off(f, x) + L.cur_sp_adjust + (de_live ? 2 : 0);
        emit(out, "ld\thl,%d", off);
        emit(out, "add\thl,sp");
        emit(out, "ld\te,(hl)");
        emit(out, "inc\thl");
        emit(out, "ld\td,(hl)");        /* DE = old, HL = &x.hi */
        emit(out, up ? "inc\tde" : "dec\tde");
        emit(out, "ld\t(hl),d");
        emit(out, "dec\thl");
        emit(out, "ld\t(hl),e");         /* x = new */
        emit(out, up ? "dec\tde" : "inc\tde");
        emit_ex_de_hl(out);          /* HL = old */
        if (de_live)
            emit(out, "pop\tde");
        /* x changed; HL claims stale. invalidate_hl also clears the
           DE/DEHL caches — restore them when we preserved DE. */
        invalidate_hl_cache();
        if (de_live) {
            L.rs.de   = save_de;
            L.rs.dehl = save_dehl;
            L.rs.dehl_stale = save_dehl_stale;
        }
        commit_hl_word(out, f, op->dst);
        return 0;
    }
    /* fp path: x changed in memory; any HL/DE claim on x is stale. */
    invalidate_hl_cache();
    commit_hl_word(out, f, op->dst);
    return 0;
}

/* True iff switch scrutinee v provably lies in [0, hi]: v has >=1 def and EVERY
   def is an AND with a non-negative immediate <= hi (v & imm <= imm <= hi, and
   >= 0). Lets gen_switch drop the `cp span; jp nc,default` range check for a
   masked selector like `switch (b & 0x0f)` — the mask already bounds it. */
static int switch_index_in_range(const Func *f, int v, int hi)
{
    if (v < 0 || v >= f->n_vregs) return 0;
    int seen = 0;
    for (int b = 0; b < f->n_bbs; b++)
        for (int j = 0; j < f->bbs[b].n_ops; j++) {
            const Op *o = &f->bbs[b].ops[j];
            if (o->dst != v) continue;
            seen = 1;
            if (o->kind != IR_AND || o->src[1] != -1
                || o->imm < 0 || o->imm > hi)
                return 0;
        }
    return seen;
}

/* [switch-chain] Bytes of the inline compare chain for a word switch, or -1 when
   the chain is not available (switched off, or more than 64 cases). */
static int switch_chain_bytes(const SwitchInfo *sw)
{
    if (opt_disabled("switch-chain") || sw->n_cases > 64) return -1;
    int64_t v[64];
    for (int i = 0; i < sw->n_cases; i++) v[i] = (int16_t)sw->values[i];
    for (int i = 1; i < sw->n_cases; i++)
        for (int k = i; k > 0 && v[k] < v[k - 1]; k--) {
            int64_t t = v[k]; v[k] = v[k - 1]; v[k - 1] = t;
        }
    int chain = 3;                              /* jp default */
    unsigned cur = 0;
    for (int i = 0; i < sw->n_cases; i++) {
        unsigned x = (unsigned)v[i] & 0xFFFFu;
        unsigned d = (x - cur) & 0xFFFFu;
        chain += (d <= 3) ? (int)d : (d >= 0xFFFDu) ? (int)(0x10000u - d) : 4;
        chain += IS_RABBIT4K() ? 4 : 5;         /* test hl | ld a,h; or l; jp z */
        cur = x;
    }
    return chain;
}

/* [switch-chain] The chain against `call l_case` + table + `jp default`
   (8 + 4 per case). */
static int switch_chain_ok(const SwitchInfo *sw)
{
    int chain = switch_chain_bytes(sw);
    return chain >= 0 && chain <= 8 + 4 * sw->n_cases;
}

/* [switch-table] A word switch whose case values are dense: a bias, a bounds
   check and an indexed table of targets, `jp (hl)`, instead of `call l_case`
   (which searches its table of value/target pairs one entry at a time) or a
   compare chain. About 25 + 2 * span bytes. Taken only when no larger than both
   of those, so it costs no size and the dispatch is a fixed ~80 T-states. The
   case values are read as 16-bit and the index is (v - min) & 0xFFFF, so signed
   and unsigned selectors alike are in range exactly when index < span. */
static int switch_bias_bytes(int mn)
{
    int a = mn < 0 ? -mn : mn;
    return mn == 0 ? 0 : (a <= 3 ? a : 4);      /* inc/dec hl, or ld de / add hl,de */
}

static int switch_table_plan(const SwitchInfo *sw, int *mn_out, int *span_out)
{
    if (opt_disabled("switch-table") || sw->n_cases < 3) return 0;
    int mn = (int16_t)sw->values[0], mx = mn;
    for (int i = 1; i < sw->n_cases; i++) {
        int v = (int16_t)sw->values[i];
        if (v < mn) mn = v;
        if (v > mx) mx = v;
    }
    int span = mx - mn + 1;
    if (span > 256) return 0;
    /* bias + bounds (a whole byte of index needs only the high-byte test) + the
       index, load and jump + the table */
    int bytes = switch_bias_bytes(mn) + (span < 256 ? 11 : 5) + 10 + 2 * span;
    int other = 8 + 4 * sw->n_cases;
    int chain = switch_chain_bytes(sw);
    if (chain >= 0 && chain < other) other = chain;
    /* [switch-table-speed] A table dispatch is about 100 T whatever the case count; the
       l_case helper scans its table at 83 T per entry, and CoreMark's seven-case state
       switch (a table is one byte bigger) cost 286 T a dispatch. When the alternative is
       that l_case call, and --opt-code-size does not ask for the smaller form, a table up to
       8 bytes over it is taken. A compare chain no bigger than l_case (a tie goes to the chain, as `switch-chain` has it) is left alone:
       for a few cases it is as fast as the table (the test harness's three-case switch). */
    int lcase_is_best = !(chain >= 0 && chain <= 8 + 4 * sw->n_cases);
    int slack = (c_opt_code_size || !lcase_is_best || opt_disabled("switch-table-speed")) ? 0 : 8;
    if (bytes > other + slack) return 0;
    *mn_out = mn;
    *span_out = span;
    return 1;
}

/* `jp (hl)` enters tgt with HL holding the arm address. The block-end
   snapshot is an earlier state, so this edge must not inherit it. */
static void switch_jphl_edge(int pred, int tgt)
{
    if (pred < 0 || tgt < 0) return;
    unsafe_edge_add(pred, tgt, EDGE_REGS | EDGE_HLM);
}

/* Table entries are reached by `jp (hl)`. A bounds check emitted before the
   index sequence still has the pre-index registers, so only the table
   targets (holes included — they are the default) are unsafe. With no such
   check every successor is entered from `jp (hl)`. */
static void switch_jphl_mark(const SwitchInfo *sw, int64_t lo, int64_t hi,
                             int bounds_exit)
{
    int pred = cur_bb ? cur_bb->id : -1;
    if (!sw) return;
    if (bounds_exit) {
        for (int64_t val = lo; val <= hi; val++) {
            int tgt = sw->default_bb;
            for (int i = 0; i < sw->n_cases; i++)
                if (sw->values[i] == val) { tgt = sw->target_bb[i]; break; }
            switch_jphl_edge(pred, tgt);
        }
        return;
    }
    switch_jphl_edge(pred, sw->default_bb);
    for (int i = 0; i < sw->n_cases; i++)
        switch_jphl_edge(pred, sw->target_bb[i]);
}

static int gen_switch(FILE *out, Func *f, const Op *op)
{
    const SwitchInfo *sw = op->sw;
    if (!sw || sw->n_cases <= 0) {
        emit(out, "jp\tL_f%d_bb_%d", L.func_emit_idx,
             sw ? sw->default_bb : 0);
        return 0;
    }

    int is_long = (op->src[0] >= 0 && op->src[0] < f->n_vregs
                   && f->vregs[op->src[0]].width == 4);
    int is_ll   = (op->src[0] >= 0 && op->src[0] < f->n_vregs
                   && f->vregs[op->src[0]].width == 8);

    /* long long (8-byte) dispatch: load the scrutinee into __i64_acc
       (l_i64_load), then l_i64_case with a `defw target ; <8-byte value>`
       table. l_i64_case reads __i64_acc, pops its return address as the
       table pointer, and on no-match continues past the defw 0 terminator
       into the `jp default`. */
    if (is_ll) {
        emit_acc_slot_addr(out, f, op->src[0], 0);
        emit(out, "call\tl_i64_load");
        emit(out, "call\tl_i64_case");
        for (int i = 0; i < sw->n_cases; i++) {
            emit(out, "defw\tL_f%d_bb_%d", L.func_emit_idx, sw->target_bb[i]);
            emit(out, "defw\t%d", (int)(sw->values[i]        & 0xFFFF));
            emit(out, "defw\t%d", (int)((sw->values[i] >> 16) & 0xFFFF));
            emit(out, "defw\t%d", (int)((sw->values[i] >> 32) & 0xFFFF));
            emit(out, "defw\t%d", (int)((sw->values[i] >> 48) & 0xFFFF));
        }
        emit(out, "defw\t0");
        emit(out, "jp\tL_f%d_bb_%d", L.func_emit_idx, sw->default_bb);
        return 0;
    }

    /* A char scrutinee is staged in A, not widened to HL first: the bias/bound
       and the cp chain both work in A, and the table path re-widens for the
       index anyway. */
    if (sw->is_char && !is_long) {
        /* A dense contiguous char switch → jump table + `jp (hl)` instead of the
           linear cp chain. Size-benefit (no span cap — a full 256-way bytecode
           dispatch wins big): table ≈ 15 (dispatch) + span*2 bytes vs cp chain
           ≈ n_cases*5 + 3; use the table when smaller. A bounds check
           (`cp span; jp nc,default`) guards out-of-range, elided when span covers
           the whole byte range; range inference could later drop it for masked
           values (b & 0x0f — the `and 15` already bounds it). */
        {
            int64_t mn = sw->values[0], mx = sw->values[0];
            for (int i = 1; i < sw->n_cases; i++) {
                if (sw->values[i] < mn) mn = sw->values[i];
                if (sw->values[i] > mx) mx = sw->values[i];
            }
            int span = (int)(mx - mn + 1);
            if (mn >= 0 && mx <= 255 && span <= 256
                && sw->n_cases * 5 > 15 + span * 2) {
                int jt = L.cmp_label_counter++;
                /* Bounds check elided when the selector is provably in range:
                   0-based (mn==0) AND every def is an AND-mask <= span-1, so the
                   `& K` already guarantees index < span (`switch (b & 0x0f)`). */
                int in_range = (mn == 0
                                && switch_index_in_range(f, op->src[0], span - 1));
                /* A is only needed to bias (sub mn) or bound-check (cp span);
                   when neither fires, skip the HL->A->HL round-trip — load_to_hl
                   already has the index in HL (avoids a duplicate ld l,a;ld h,0). */
                int need_a = (mn != 0) || (span < 256 && !in_range);
                int via_a  = need_a;
                if (via_a) {
                    /* load_to_hl's widen would be overwritten by the one below
                       without ever being read: 2 instrs, 11 T per dispatch. */
                    load_byte_to_a(out, f, op->src[0]);
                } else {
                    load_to_hl(out, f, op->src[0]);
                }
                if (need_a) {
                    if (!via_a) emit(out, "ld\ta,l");
                    if (mn != 0) {
                        emit(out, "sub\t%d", (int)mn);   /* 0-base */
                        /* The bounds exit is after this sub, so A is no longer
                           the scrutinee. The index load below is not: it sits
                           past `jp nc` and must not rewrite the snapshot. */
                        invalidate_a_cache();
                    }
                    if (span < 256 && !in_range) {  /* span==256 covers all bytes */
                        emit(out, "cp\t%d", span);                /* bounds… */
                        emit(out, "jp\tnc,L_f%d_bb_%d", L.func_emit_idx,
                             sw->default_bb);                     /* …→ default */
                    }
                    emit(out, "ld\tl,a");
                    emit(out, "ld\th,0");
                }
                emit(out, "add\thl,hl");                          /* index*2 */
                emit(out, "ld\tde,L_f%d_jt_%d", L.func_emit_idx, jt);
                emit(out, "add\thl,de");
                emit(out, "ld\ta,(hl)");
                emit(out, "inc\thl");
                emit(out, "ld\th,(hl)");
                emit(out, "ld\tl,a");
                emit(out, "jp\t(hl)");
                fprintf(out, "L_f%d_jt_%d:\n", L.func_emit_idx, jt);
                for (int64_t val = mn; val <= mx; val++) {
                    int tgt = sw->default_bb;
                    for (int i = 0; i < sw->n_cases; i++)
                        if (sw->values[i] == val) { tgt = sw->target_bb[i]; break; }
                    emit(out, "defw\tL_f%d_bb_%d", L.func_emit_idx, tgt);
                }
                /* `jp (hl)` has overwritten HL. Do not hl_about_to_change here:
                   that would also poison the bounds-check edge, which jumped
                   before the index sequence. */
                switch_jphl_mark(sw, mn, mx,
                                 need_a && span < 256 && !in_range);
                return 0;
            }
        }
        /* Inline cp chain — cp is cheap and the table's call/terminator
           overhead doesn't pay for byte compares. */
        /* The chain only compares in A, so the HL widen is pure loss. */
        load_byte_to_a(out, f, op->src[0]);
        for (int i = 0; i < sw->n_cases; i++) {
            int k = (int)(sw->values[i] & 0xFF);
            if (k == 0) emit(out, "and\ta");
            else        emit(out, "cp\t%d", k);
            emit(out, "jp\tz,L_f%d_bb_%d", L.func_emit_idx,
                 sw->target_bb[i]);
        }
        emit(out, "jp\tL_f%d_bb_%d", L.func_emit_idx, sw->default_bb);
        return 0;
    }

    /* Table dispatch. The helper pops its return address as the table
       pointer, so the defw table MUST immediately follow the call. On
       no-match the helper jumps to the byte after the defw 0
       terminator — the `jp default` continuation. Entry layout:
         l_case:      defw target ; defw value
         l_long_case: defw target ; defw value_lo ; defw value_hi */
    int tbl_mn = 0, tbl_span = 0;
    if (is_long) {
        load_to_dehl(out, f, op->src[0]);
        emit(out, "call\tl_long_case");
        for (int i = 0; i < sw->n_cases; i++) {
            emit(out, "defw\tL_f%d_bb_%d", L.func_emit_idx,
                 sw->target_bb[i]);
            emit(out, "defw\t%d", (int)(sw->values[i] & 0xFFFF));
            emit(out, "defw\t%d", (int)((sw->values[i] >> 16) & 0xFFFF));
        }
    } else if (switch_table_plan(sw, &tbl_mn, &tbl_span)) {
        /* [switch-table] bias, bounds, indexed table, jp (hl). */
        int jt = L.cmp_label_counter++;
        load_to_hl(out, f, op->src[0]);
        hl_about_to_change(-1);
        invalidate_de_cache();
        L.rs.a = -1;
        if (tbl_mn != 0) {
            int a = tbl_mn < 0 ? -tbl_mn : tbl_mn;
            if (a <= 3)
                for (int k = 0; k < a; k++) emit(out, tbl_mn > 0 ? "dec\thl" : "inc\thl");
            else {
                emit(out, "ld\tde,%d", (int)((0x10000u - (unsigned)tbl_mn) & 0xFFFFu));
                emit(out, "add\thl,de");
            }
        }
        emit(out, "ld\ta,h");
        emit(out, "or\ta");
        emit(out, "jp\tnz,L_f%d_bb_%d", L.func_emit_idx, sw->default_bb);
        if (tbl_span < 256) {
            emit(out, "ld\ta,l");
            emit(out, "cp\t%d", tbl_span);
            emit(out, "jp\tnc,L_f%d_bb_%d", L.func_emit_idx, sw->default_bb);
        }
        emit(out, "add\thl,hl");
        emit(out, "ld\tde,L_f%d_jt_%d", L.func_emit_idx, jt);
        emit(out, "add\thl,de");
        emit(out, "ld\ta,(hl)");
        emit(out, "inc\thl");
        emit(out, "ld\th,(hl)");
        emit(out, "ld\tl,a");
        emit(out, "jp\t(hl)");
        fprintf(out, "L_f%d_jt_%d:\n", L.func_emit_idx, jt);
        for (int val = tbl_mn; val < tbl_mn + tbl_span; val++) {
            int tgt = sw->default_bb;
            for (int i = 0; i < sw->n_cases; i++)
                if ((int16_t)sw->values[i] == val) { tgt = sw->target_bb[i]; break; }
            emit(out, "defw\tL_f%d_bb_%d", L.func_emit_idx, tgt);
            switch_jphl_edge(cur_bb ? cur_bb->id : -1, tgt);
        }
        return 0;
    } else if (switch_chain_ok(sw)) {
        /* [switch-chain] Walk HL down through the sorted case values and test
           for zero at each: `dec hl` (step <= 3) or `ld de,-d; add hl,de`, then
           `ld a,h; or l; jp z,case` (`test hl` on Rabbit 4000+). Taken only
           when no larger than the
           l_case call + table, so the helper is not linked for small switches. */
        int ord[64];
        int n = sw->n_cases;
        for (int i = 0; i < n; i++) ord[i] = i;
        for (int i = 1; i < n; i++)
            for (int k = i; k > 0 && (int16_t)sw->values[ord[k]]
                                      < (int16_t)sw->values[ord[k - 1]]; k--) {
                int t = ord[k]; ord[k] = ord[k - 1]; ord[k - 1] = t;
            }
        load_to_hl(out, f, op->src[0]);
        hl_about_to_change(-1);
        invalidate_de_cache();
        L.rs.a = -1;
        unsigned cur = 0;
        for (int i = 0; i < n; i++) {
            unsigned v = (unsigned)sw->values[ord[i]] & 0xFFFFu;
            unsigned d = (v - cur) & 0xFFFFu;
            if (d <= 3)
                for (unsigned k = d; k; k--) emit(out, "dec\thl");
            else if (d >= 0xFFFDu)
                for (unsigned k = 0x10000u - d; k; k--) emit(out, "inc\thl");
            else {
                emit(out, "ld\tde,%d", (int)((0x10000u - d) & 0xFFFFu));
                emit(out, "add\thl,de");
            }
            cur = v;
            if (IS_RABBIT4K()) {
                emit(out, "test\thl");    /* 1 byte; 8-bit ops are 2 here */
            } else {
                emit(out, "ld\ta,h");
                emit(out, "or\tl");
            }
            emit(out, "jp\tz,L_f%d_bb_%d", L.func_emit_idx, sw->target_bb[ord[i]]);
        }
        emit(out, "jp\tL_f%d_bb_%d", L.func_emit_idx, sw->default_bb);
        return 0;
    } else {
        load_to_hl(out, f, op->src[0]);  /* no-op on HL hit; records cacheread */
        emit(out, "call\tl_case");
        for (int i = 0; i < sw->n_cases; i++) {
            emit(out, "defw\tL_f%d_bb_%d", L.func_emit_idx,
                 sw->target_bb[i]);
            emit(out, "defw\t%d", (int)(sw->values[i] & 0xFFFF));
        }
    }
    emit(out, "defw\t0");
    emit(out, "jp\tL_f%d_bb_%d", L.func_emit_idx, sw->default_bb);
    return 0;
}

static int gen_ret_misdispatched(FILE *out, Func *f, const Op *op)
{
    (void)out; (void)f; (void)op;
    /* lower_func dispatches IR_RET directly to lower_ret(). */
    fputs("ir_lower: IR_RET dispatched through lower_op\n", stderr);
    return -1;
}

/* Bytes the statement-critical save occupies. The function-level word is
   already in the frame (param_caller_off). This one is pushed in the
   body, after the frame exists, so every sp-relative local and argument
   offset grows by these bytes until l_pop_ei. IX does not move. */
static int crit_stack_bytes(int depth)
{
    if (depth <= 0 || !CPU_HAS_DI_SAVE()) return 0;
    return depth * 2;
}

/* Depth after every enter and leave in the block, including those that
   sit past a branch. The branch itself does not pop. */
static int crit_bb_end_bytes(const BB *bb)
{
    int d = (bb && bb->crit_in > 0) ? bb->crit_in : 0;
    if (!bb) return 0;
    for (int i = 0; i < bb->n_ops; i++) {
        if (bb->ops[i].kind == IR_CRITICAL_ENTER) d++;
        else if (bb->ops[i].kind == IR_CRITICAL_LEAVE && d > 0) d--;
    }
    return crit_stack_bytes(d);
}

/* Depth at op_idx, not counting that op. */
static int crit_depth_at(const BB *bb, int op_idx)
{
    int d = (bb && bb->crit_in > 0) ? bb->crit_in : 0;
    if (!bb) return 0;
    if (op_idx > bb->n_ops) op_idx = bb->n_ops;
    for (int i = 0; i < op_idx; i++) {
        if (bb->ops[i].kind == IR_CRITICAL_ENTER) d++;
        else if (bb->ops[i].kind == IR_CRITICAL_LEAVE && d > 0) d--;
    }
    return d;
}

/* l_push_di and l_pop_ei rewrite AF. The 8085 bodies also rewrite BC,
   because F bit 3 is hardwired 0 and the return address cannot sit in AF.
   Both restore HL and DE. */
static void crit_clobber_saved(void)
{
    invalidate_a_cache();
    invalidate_bc_cache();
}

/* The call line drops a recoverable DE or HL belief. Write the dirty
   word home and any pending HL spill first, so the slot is current.
   Do not push BC around the helper. l_push_di leaves the status word
   on top of anything already pushed, and l_pop_ei reads that word
   from the top. A pop would take the status. A slotless home in BC,
   B, or C is not admitted in a function that contains these ops. */
static void crit_flush_before_call(FILE *out, Func *f)
{
    pending_spill_resolve();
    home_clobber(out, f);
}

static int bc_plain_tenant(const Func *f, int v);
static int bc_op_global_index(const Func *f, const BB *bb, int j);

/* A slotless home in BC, B, or C has no slot. The 8085 helper rewrites
   both halves. The clobber model treats BC as dead on every save CPU.
   Pushing the home would bury the status word, and the pop would take
   the status. Admission keeps this false. A live tenant here is a fault.
   The point query matters for a ranged B home: outside its window the
   value is in a slot, and a whole-function scan would abort a compile
   that does not have the byte at this op. */
static int crit_slotless_bc_at(const Func *f, int v, int g)
{
    PhysReg pr = ir_home_at_op(f, v, g);

    if (pr == IR_PR_B || pr == IR_PR_C) return 1;
    if (pr != IR_PR_BC) return 0;
    return !(f->vregs[v].flags & (IR_VREG_BC_PACK | IR_VREG_CALL_SPLIT));
}

/* Does v hold a value before op g? A range that starts at g is normally g's own result, but
   a parameter has its value on entry, and its range starts at op 0 all the same. */
static int range_enters(const Func *f, int v, const LiveRange *lr, int g)
{
    return lr->start < g || (lr->start == g && g == 0 && (f->vregs[v].flags & IR_VREG_PARAM));
}

static int crit_live_plain_bc(const Func *f)
{
    int g;

    if (!f || !f->vreg_to_phys || !CPU_HAS_DI_SAVE()) return 0;
    if (!cur_bb) {
        for (int v = 0; v < f->n_vregs; v++)
            if (crit_slotless_bc_at(f, v, -1)) return 1;
        return 0;
    }
    g = bc_op_global_index(f, cur_bb, cur_op_idx);
    if (g < 0) {
        for (int v = 0; v < f->n_vregs; v++)
            if (crit_slotless_bc_at(f, v, -1)) return 1;
        return 0;
    }
    for (int v = 0; v < f->n_vregs; v++) {
        const LiveRange *lr;

        if (!crit_slotless_bc_at(f, v, g)) continue;
        lr = ir_live_range(f, v);
        if (!lr || lr->start < 0) return 1;
        if (range_enters(f, v, lr, g) && lr->end > g) return 1;
    }
    return 0;
}

/* True when nothing transient sits above the statement-critical words.
   l_push_di pushes the status at the top of the stack. l_pop_ei pops it
   from there. A park or an argument word in between would be taken instead. */
static int crit_at_baseline(void)
{
    if (L.n_park > 0 || L.af_park_depth > 0) return 0;
    return L.cur_sp_adjust == crit_stack_bytes(crit_depth_at(cur_bb, cur_op_idx));
}

static int gen_critical_enter(FILE *out, Func *f, const Op *op)
{
    (void)op;
    /* Rabbit has no di/ei. ipset 3 raises priority and pushes nothing. */
    if (IS_RABBIT()) {
        emit(out, "ipset\t3");
        return 0;
    }
    /* 8080, gbz80, VM1 cannot read the enable flag. A bare di pushes nothing. */
    if (!CPU_HAS_DI_SAVE()) {
        emit(out, "di");
        return 0;
    }
    if (!crit_at_baseline()) {
        fprintf(stderr, "ir_lower: l_push_di buried under %d stack bytes\n",
                L.cur_sp_adjust);
        return -1;
    }
    if (crit_live_plain_bc(f)) {
        fputs("ir_lower: live BC tenant across statement __critical\n", stderr);
        return -1;
    }
    crit_flush_before_call(out, f);
    emit(out, "call\tl_push_di");
    crit_clobber_saved();
    L.cur_sp_adjust += 2;
    return 0;
}

static int gen_critical_leave(FILE *out, Func *f, const Op *op)
{
    (void)op;
    if (IS_RABBIT()) {
        emit(out, "ipres");
        return 0;
    }
    if (!CPU_HAS_DI_SAVE()) {
        emit(out, "ei");
        return 0;
    }
    /* l_pop_ei pops the return address, then the status word. The status
       word has to be the top of the stack, and the pop has to happen
       before the epilogue reads the function's return address. */
    if (L.cur_sp_adjust < 2 || !crit_at_baseline()) {
        fprintf(stderr, "ir_lower: l_pop_ei with the interrupt word not at "
                        "top of stack (adjust %d)\n", L.cur_sp_adjust);
        return -1;
    }
    if (crit_live_plain_bc(f)) {
        fputs("ir_lower: live BC tenant across statement __critical\n", stderr);
        return -1;
    }
    crit_flush_before_call(out, f);
    emit(out, "call\tl_pop_ei");
    crit_clobber_saved();
    L.cur_sp_adjust -= 2;
    return 0;
}

/* BC tenant saved below a pre-pushed arg block (op->imm==1 on the
   call's first IR_PUSH_ARG). Stack of saved rs.bc values —
   nested calls pair LIFO with their gen_call pops. */
#define BC_ARGS_SAVE_MAX 8
static int bc_args_save_stack[BC_ARGS_SAVE_MAX];
/* Whether the matching `push bc` was actually emitted for that entry — see
   bc_tenant_live_to_call. */
static int bc_args_saved_stack[BC_ARGS_SAVE_MAX];
static int bc_args_save_depth;

/* [bc-save-live=1] Save BC around a call only when a PR_BC tenant is LIVE
   there, instead of whenever the function has one anywhere.

   func_has_pr_bc is a whole-function question and every BC save in the lowerer
   asks it, so a call after the tenant's last use still saves a dead register —
   strbench's str_compute pays that on three calls inside its hot loop. The
   tenant set already excludes IR_VREG_BC_PACK and IR_VREG_CALL_SPLIT, ranged
   homes whose spans are call-free; this adds the liveness the plain
   whole-function home lacks.

   ASK ir_live_range, NOT ir_op_live_in. The per-op live-in sets give a TIGHTER
   answer and it is not a usable one here: driving the skip from them miscompiles
   enigma fp (RXSEC -> RXSC), and per-site bisection shows every save site fails
   independently, so the fault is the query and not any one caller. The hole-free
   [start,end] the allocator itself uses fills liveness holes, which makes it a
   conservative superset — and on that query enigma is correct while strbench
   keeps the whole win. Do not "tighten" this back to the live-in sets.

   It is the necessary PARTNER of
   prepush-narrow and was flipped with it — see the note at
   prepushnarrow_on. */

/* True if v is one of the plain PR_BC tenants a call must preserve. */
static int bc_plain_tenant(const Func *f, int v)
{
    return ir_home_assigned(f, v) == IR_PR_BC
        && !(f->vregs[v].flags & (IR_VREG_BC_PACK | IR_VREG_CALL_SPLIT));
}

/* Op (bb,j) in the allocator's flat op-index space, which is what a LiveRange
   is expressed in. -1 if bb is not this function's. */
static int bc_op_global_index(const Func *f, const BB *bb, int j)
{
    int g = 0;
    for (int b = 0; b < f->n_bbs; b++) {
        if (&f->bbs[b] == bb) return g + j;
        g += f->bbs[b].n_ops;
    }
    return -1;
}

/* Does any plain tenant's live range meet [lo,hi]? Anything unknown answers
   yes, so an incomplete query costs a save, never correctness. */
static int bc_tenant_live_over(const Func *f, int lo, int hi)
{
    for (int v = 0; v < f->n_vregs; v++) {
        if (!bc_plain_tenant(f, v)) continue;
        const LiveRange *lr = ir_live_range(f, v);
        if (!lr || lr->start < 0) return 1;
        if (lr->start <= hi && lr->end >= lo) return 1;
    }
    return 0;
}

/* For a save emitted immediately before the call being lowered. */
static int bc_tenant_live_here(const Func *f)
{
    if (!f || !f->vreg_to_phys || !cur_bb) return 1;
    int g = bc_op_global_index(f, cur_bb, cur_op_idx);
    if (g < 0) return 1;
    if (opt_disabled("bc-save-arg")) return bc_tenant_live_over(f, g, g);
    /* A tenant that starts or ends at this call is its own argument or result:
       nothing of it is live across the call. */
    for (int v = 0; v < f->n_vregs; v++) {
        if (!bc_plain_tenant(f, v)) continue;
        const LiveRange *lr = ir_live_range(f, v);
        if (!lr || lr->start < 0) return 1;
        if (range_enters(f, v, lr, g) && lr->end > g) return 1;
    }
    return 0;
}

/* A value homed in BC, B or C (packed or split ones too) that is live across the op being lowered. A
   16-bit port write loads BC with the port address, so such a value must be saved around it. Anything
   unknown answers yes. */
static int bc_any_home_live_across_here(const Func *f)
{
    if (!f || !f->vreg_to_phys || !cur_bb) return 1;
    int g = bc_op_global_index(f, cur_bb, cur_op_idx);
    if (g < 0) return 1;
    for (int v = 0; v < f->n_vregs; v++) {
        int p = ir_home_assigned(f, v);
        if (p != IR_PR_BC && p != IR_PR_C && p != IR_PR_B) continue;
        const LiveRange *lr = ir_live_range(f, v);
        if (!lr || lr->start < 0) return 1;
        if (range_enters(f, v, lr, g) && lr->end > g) return 1;
    }
    return 0;
}

/* For the pre-pushed variant, where the save is emitted at the call's FIRST arg
   push rather than at the call. Liveness AT that push is not the question — a
   tenant can be defined between the push and the call and still need preserving,
   and under nesting (f(a, g(b))) the next call reached from f's push is g's, not
   f's. Take the window to the END of the block: ir_build only sets pre_pushed
   when the push group and its call share a block, so that covers the whole
   group and anything after it. */
static int bc_tenant_live_to_call(const Func *f)
{
    if (!f || !f->vreg_to_phys || !cur_bb) return 1;
    int lo = bc_op_global_index(f, cur_bb, cur_op_idx);
    if (lo < 0) return 1;
    int hi = bc_op_global_index(f, cur_bb, cur_bb->n_ops - 1);
    if (hi < lo) hi = lo;
    /* The window ends at the call that closes this push group: a nested group
       opens at its own first push (imm == 1) and closes at its own call. The
       rest of the block is not part of this save; a tenant defined after the
       call needs nothing preserved. If the group does not close in the block
       the window stays at the block end. */
    if (!opt_disabled("bc-save-group")) {
        int depth = 1;
        for (int j = cur_op_idx + 1; j < cur_bb->n_ops; j++) {
            const Op *o = &cur_bb->ops[j];
            if (o->kind == IR_PUSH_ARG && o->imm == 1) depth++;
            else if (o->kind == IR_CALL && o->call && o->call->pre_pushed > 0
                     && --depth == 0) {
                int e = bc_op_global_index(f, cur_bb, j);
                if (e < lo) break;
                /* Only a tenant read after the call wants BC back. One that ends in
                   an argument does not, and the restore would come after a byte
                   result has been put in B or C. */
                for (int v = 0; v < f->n_vregs; v++) {
                    if (!bc_plain_tenant(f, v)) continue;
                    const LiveRange *lr = ir_live_range(f, v);
                    if (!lr || lr->start < 0) return 1;
                    if (range_enters(f, v, lr, e) && lr->end > e) return 1;
                }
                return 0;
            }
        }
    }
    return bc_tenant_live_over(f, lo, hi);
}

static int func_has_pr_bc(const Func *f)
{
    if (!f->vreg_to_phys) return 0;
    for (int i = 0; i < f->n_vregs; i++)
        if (ir_home_assigned(f, i) == IR_PR_BC
            && !(f->vregs[i].flags & (IR_VREG_BC_PACK | IR_VREG_CALL_SPLIT)))
            return 1;
    return 0;
}

static int gen_push_arg(FILE *out, Func *f, const Op *op)
{
    /* Call-arg push at the producer (emitted right after the arg's
       producing op, so the HL/DEHL cache is hot — for PR_HL/PR_DEHL arg
       temps with no slot the cache hit is the ONLY way to reach the value).
       cur_sp_adjust keeps intervening slot offsets correct; gen_call
       rebalances it. */
    if (op->imm == 1 && func_has_pr_bc(f)
        && bc_args_save_depth < BC_ARGS_SAVE_MAX) {
        /* First push of this call: save the PR_BC tenant BELOW the
           arg block (a save in gen_call would land above the args).
           gen_call's matching pop restores it after the cleanup.
           An entry is stacked whether or not the push is emitted, and carries
           that fact, so gen_call's pop stays paired with THIS call rather than
           reaching into an enclosing one's save. */
        int save = bc_tenant_live_to_call(f);
        if (save) {
            emit(out, "push\tbc");
            L.cur_sp_adjust += 2;
        }
        bc_args_saved_stack[bc_args_save_depth] = save;
        bc_args_save_stack[bc_args_save_depth++] = L.rs.bc;
    }
    int v = op->src[0];
    int w = (v >= 0 && v < f->n_vregs) ? f->vregs[v].width : 2;
    if (w == 4) {
        /* The call clobbers BC before anything reads this argument back, so
           the BC=low stash load_to_dehl leaves behind is dead. Skipping it
           also drops the DEHL cache claim (publish_dehl_from_hl does both
           under no_bc), which is what makes it correct and not merely
           smaller — a later read reloads from the slot. */
        L.la.cur_load_to_dehl_no_bc = L.la.cur_push_dehl_bc_dead;
        load_to_dehl(out, f, v);
        emit(out, "push\tde");
        emit(out, "push\thl");
        L.cur_sp_adjust += 4;
    } else {
        if (!hl_has(v)) load_to_hl(out, f, v);
        else            ss_note_cache_read(f, v);
        emit_sp(out, 2, "push\thl");
    }
    return 0;
}

static int gen_push_dehl_long(FILE *out, Func *f, const Op *op)
{
    /* The long value to save must currently be in DEHL — ir_opt
       inserts the PUSH immediately after a long-producing op so DEHL
       is hot. We rely on the cache: if dehl_has(src[0]) we skip the
       load (free push); otherwise we load it first. */
    if (op->src[0] < 0) {
        fputs("ir_lower: IR_PUSH_DEHL_LONG with no src vreg\n", stderr);
        return -1;
    }
    if (!dehl_has(op->src[0])) {
        /* The call this argument belongs to clobbers BC before anything reads
           the value back, so the BC=low stash load_to_dehl would leave is
           dead — skip it and drop the cache claim with it (publish_dehl_from_hl
           does both under no_bc, which is what keeps this correct rather than
           merely smaller: a later read reloads from the slot). */
        L.la.cur_load_to_dehl_no_bc = L.la.cur_push_dehl_bc_dead;
        load_to_dehl(out, f, op->src[0]);
        emit(out, "push\tde");       /* high half */
        emit(out, "push\thl");       /* low half — popped first */
    } else {
        /* DEHL-cache hit. The invariant is BC = low half; HL only holds
           the low half when rs.hl advertises it (e.g. after
           cache_dehl_no_spill). The fp byte-direct dead-dst binop path
           caches with BC=low and HL=junk — pushing HL there would push
           garbage as the low half, so push BC unless rs.hl matches. */
        emit(out, "push\tde");       /* high half */
        emit(out, "push\t%s",
             (L.rs.hl == op->src[0]) ? "hl" : "bc");
    }
    L.cur_sp_adjust += 4;
    /* Option B: advertise the vreg as stack-resident so a later
       long-binop consumer (OR/AND/XOR/ADD/SUB) can absorb it directly
       via its stack-resident fastpath, eliding both the POP and a
       fresh slot spill of the intermediate result. */
    L.la.cur_stack_long_top = op->src[0];
    return 0;
}

static int gen_pop_dehl_long(FILE *out, Func *f, const Op *op)
{
    /* Restore the saved long into DEHL. Must be paired with a matching
       IR_PUSH_DEHL_LONG; the stack frame at this point must have the
       saved value on top. */
    if (L.cur_sp_adjust < 4) {
        fprintf(stderr,
            "ir_lower: IR_POP_DEHL_LONG with insufficient stack "
            "(cur_sp_adjust=%d)\n", L.cur_sp_adjust);
        return -1;
    }
    emit_pop_hl(out);            /* low half (pushed last) */
    emit(out, "pop\tde");            /* high half */
    L.cur_sp_adjust -= 4;
    if (L.la.cur_stack_long_top == op->src[0])
        L.la.cur_stack_long_top = -1;
    if (op->src[0] >= 0) {
        /* DEHL invariant wants BC = low half: mirror HL → BC. The pops
           physically clobbered HL and DE — drop stale tenant claims BEFORE
           re-advertising DEHL, else e.g. gen_st_mem's DEHL-hit path
           stale-hits hl_has(base) and stores through itself as the address. */
        emit(out, "ld\tbc,hl");
        invalidate_hl_cache();
        cache_dehl(op->src[0]);
        L.rs.dehl_stale = 1;   /* popped from the stack, not stored to its slot */
    } else {
        invalidate_hl_bc();
    }
    return 0;
}

static int gen_asm(FILE *out, Func *f, const Op *op)
{
    if (op->asm_text) {
        /* Raw passthrough — text is one or more newline-separated
           lines the user wrote inside __asm{}. Emit verbatim. */
        fputs(op->asm_text, out);
        if (op->asm_text[0]
            && op->asm_text[strlen(op->asm_text) - 1] != '\n')
            fputc('\n', out);
    }
    /* Inline asm is opaque — assume full register/cache clobber. Its text does
       not go through vemit, so A is dropped here. */
    invalidate_hl_bc();
    invalidate_a_cache();
    /* asm-as-expression: capture the result the asm left in the return
       register(s) into op->dst, mirroring a call return — HL for width<=2,
       DEHL for width 4. No HL->DEHL widening: a width-4 context trusts the
       asm to have filled DEHL. (Statement-level asm has dst<0 and is left
       exactly as before.) */
    if (op->dst >= 0) {
        int w = f->vregs[op->dst].width;
        invalidate_de_cache();   /* asm clobbered DE too; clean before store */
        if (w == 4)
            store_dehl_cached(out, f, op->dst);
        else if (w == 1) {
            emit(out, "ld\ta,l");
            if (L.la.cur_dst_dead || vreg_in_register_pool(f, op->dst))
                cache_a(op->dst);
            else
                store_a_byte(out, f, op->dst);
        } else
            store_hl(out, f, op->dst);
    }
    return 0;
}

static int gen_neg(FILE *out, Func *f, const Op *op)
{
    if (op->dst >= 0 && f->vregs[op->dst].width == 1) {
        /* Byte NEG: A = -src[0], stored as ONE byte. Without this the width-2
           fallback below (commit_hl_word) writes two bytes into a one-byte slot
           — the extra byte clobbers the neighbouring slot (e.g. a byte-narrowed
           `r` overwriting the low byte of an adjacent long). `cpl;inc a` is the
           two's-complement (~x+1); the unused carry makes INC safe here. */
        load_byte_to_a(out, f, op->src[0]);
        emit(out, "cpl");
        /* The byte result is the only live value here; add's carry is not
           modelled by IR_NEG, so INC is equivalent and one byte smaller. */
        emit(out, "inc\ta");
        return finalize_byte_result(out, f, op, 1);
    }
    if (op->dst >= 0 && f->vregs[op->dst].width == 4) {
        /* Long NEG: DEHL = 0 - src[0], done as ~x + 1 byte-wise to
           avoid l_long_sub for a trivial constant LHS. */
        load_to_dehl(out, f, op->src[0]);
        emit(out, "ld\ta,l"); emit(out, "cpl");
        emit(out, "add\ta,1");        /* +1, sets carry if a was 0xff */
        emit(out, "ld\tl,a");
        emit(out, "ld\ta,h"); emit(out, "cpl");
        emit(out, "adc\ta,0");
        emit(out, "ld\th,a");
        emit(out, "ld\ta,e"); emit(out, "cpl");
        emit(out, "adc\ta,0");
        emit(out, "ld\te,a");
        emit(out, "ld\ta,d"); emit(out, "cpl");
        emit(out, "adc\ta,0");
        emit(out, "ld\td,a");
        store_dehl_finalize(out, f, op->dst);
        return 0;
    }
    /* HL = -src[0]. Rabbit r4k negates HL in place; else load src to DE
       and sbc HL=0,DE. */
    if (IS_RABBIT4K()) {
        if (!hl_has(op->src[0]))
            load_to_hl(out, f, op->src[0]);
        else
            ss_note_cache_read(f, op->src[0]);
        emit(out, "neg\thl");
    } else if (!CPU_HAS_SBC_HL()) {
        /* No `sbc hl,de` here, and z80asm substitutes `call
           __z80asm__sbc_hl_de` - 86T on the 8080, 82T on the 8085, 80T on the
           gbz80, plus 19 bytes of linked helper. Most of that is the helper
           being a SUBROUTINE: 31T of its 69T body preserves A and BC, and
           neither is live at this site (the `or a` it replaces clobbered A
           anyway). Negating byte-wise inline is the same 7 bytes and 29T.
           `ld a,0` rather than `xor a` for the high half: it must not disturb
           the borrow that `sub e` just set. */
        load_to_de(out, f, op->src[0]);
        emit(out, "xor\ta");            /* A = 0, CY = 0 */
        emit(out, "sub\te");            /* A = 0 - e,  CY = borrow */
        emit(out, "ld\tl,a");
        emit(out, "ld\ta,0");           /* flags untouched */
        emit(out, "sbc\ta,d");          /* A = 0 - d - borrow */
        emit(out, "ld\th,a");
        invalidate_a_cache();
    } else {
        load_to_de(out, f, op->src[0]);
        emit(out, "ld\thl,0");
        emit(out, "or\ta");
        emit(out, "sbc\thl,de");
    }
    commit_hl_word(out, f, op->dst);
    return 0;
}

/* Word AND/OR/XOR/NOT with the result in the BC home: read the operands in
   place through A and write C/B directly (pair_bitop_shape_ok). HL and DE are
   untouched, so a DE home survives. `mnem` NULL means NOT. Returns 1 if emitted. */
static int try_pair_bitop(FILE *out, Func *f, const Op *op, const char *mnem)
{
    if (!pair_bitop_shape_ok(f, op)) return 0;
    int idxhalf_ok = ((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N());
    int n = mnem ? 2 : 1;
    char lo[2][16], hi[2][16];
    int cls[2];
    for (int k = 0; k < n; k++) {
        int v = op->src[k];
        cls[k] = cmp_byte_src(f, v, idxhalf_ok, lo[k], hi[k], sizeof lo[k]);
        if (cls[k] == 0 && vreg_in_pr_bc(f, v)) {
            emit_bc_reload(out, f, v, 0);
            cls[k] = cmp_byte_src(f, v, idxhalf_ok, lo[k], hi[k], sizeof lo[k]);
        }
        if (cls[k] == 0) return 0;
    }
    if (L.lazy_spill_on && L.pending_spill_v >= 0) pending_spill_resolve();
    for (int k = 0; k < n; k++) {
        int v = op->src[k];
        if (cls[k] == 2 && op_is_ixd_slot(f, v)) ss_note_reload(f, v);
        else                                     ss_note_cache_read(f, v);
    }
    if (mnem) {
        emit(out, "ld\ta,%s", lo[0]);
        emit(out, "%s\t%s", mnem, lo[1]);
        emit(out, "ld\tc,a");
        emit(out, "ld\ta,%s", hi[0]);
        emit(out, "%s\t%s", mnem, hi[1]);
        emit(out, "ld\tb,a");
    } else {
        emit(out, "ld\ta,%s", lo[0]);
        emit(out, "cpl");
        emit(out, "ld\tc,a");
        emit(out, "ld\ta,%s", hi[0]);
        emit(out, "cpl");
        emit(out, "ld\tb,a");
    }
    invalidate_a_cache();
    if (hl_has(op->dst)) invalidate_hl_cache();
    if (de_has(op->dst)) invalidate_de_cache();
    cache_bc(op->dst);
    return 1;
}

/* The two byte registers of a word held in a register pair, for reading or
   writing it half by half. */
static void pair_half_names(const Func *f, int v, char *lo, char *hi, size_t n)
{
    if (g_hc.home_is_word && v == g_hc.func_whome) { snprintf(lo, n, "e"); snprintf(hi, n, "d"); }
    else if (vreg_in_pr_bc(f, v))                  { snprintf(lo, n, "c"); snprintf(hi, n, "b"); }
    else { const char *r = vreg_idx_name(f, v); snprintf(lo, n, "%sl", r); snprintf(hi, n, "%sh", r); }
}

/* A source pair read in place: HL first when it holds the newest value. */
static int pair_src_halves(FILE *out, Func *f, int v, char *lo, char *hi, size_t n)
{
    if (hl_has(v)) { snprintf(lo, n, "l"); snprintf(hi, n, "h"); return 1; }
    if (g_hc.home_is_word && v == g_hc.func_whome && !byte_home_holds(v)) {
        if (!rehome_word_home(out, f)) load_to_de(out, f, v);
    }
    int idxhalf_ok = ((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N() || IS_EZ80());
    int c = cmp_byte_src(f, v, idxhalf_ok, lo, hi, n);
    if (c == 0 && vreg_in_pr_bc(f, v)) {
        emit_bc_reload(out, f, v, 0);
        c = cmp_byte_src(f, v, idxhalf_ok, lo, hi, n);
    }
    return c;
}

/* After writing dst's halves directly: beliefs that named its old value are stale,
   and the register it lives in now holds it. */
static void pair_dst_written(const Func *f, int d)
{
    if (hl_has(d)) invalidate_hl_cache();
    if (de_has(d)) invalidate_de_cache();
    if (bc_has(d)) invalidate_bc_cache();
    invalidate_a_cache();
    if (g_hc.home_is_word && d == g_hc.func_whome) {
        cache_de(d);
        byte_home_note(d);
        L.cur_de_byte_home_dirty = 1;
    } else if (vreg_in_pr_bc(f, d)) {
        cache_bc(d);
    }
}

/* Register-pair MOV while a word DE home is live (pair_mov_shape_ok). */
static int try_pair_mov(FILE *out, Func *f, const Op *op)
{
    if (!pair_mov_shape_ok(f, op)) return 0;
    char slo[16], shi[16], dlo[16], dhi[16];
    if (L.lazy_spill_on && L.pending_spill_v >= 0) pending_spill_resolve();
    if (pair_src_halves(out, f, op->src[0], slo, shi, sizeof slo) == 0) return 0;
    pair_half_names(f, op->dst, dlo, dhi, sizeof dlo);
    ss_note_cache_read(f, op->src[0]);
    emit(out, "ld\t%s,%s", dlo, slo);
    emit(out, "ld\t%s,%s", dhi, shi);
    pair_dst_written(f, op->dst);
    return 1;
}

/* `home = x - y`, byte-wise through A into E/D (pair_sub_home_shape_ok). */
static int try_pair_sub_home(FILE *out, Func *f, const Op *op)
{
    if (!pair_sub_home_shape_ok(f, op)) return 0;
    char lo[2][16], hi[2][16];
    if (L.lazy_spill_on && L.pending_spill_v >= 0) pending_spill_resolve();
    for (int k = 0; k < 2; k++)
        if (pair_src_halves(out, f, op->src[k], lo[k], hi[k], sizeof lo[k]) == 0) return 0;
    ss_note_cache_read(f, op->src[0]);
    ss_note_cache_read(f, op->src[1]);
    emit(out, "ld\ta,%s", lo[0]);
    emit(out, "sub\t%s", lo[1]);
    emit(out, "ld\te,a");
    emit(out, "ld\ta,%s", hi[0]);
    emit(out, "sbc\ta,%s", hi[1]);
    emit(out, "ld\td,a");
    pair_dst_written(f, op->dst);
    return 1;
}

static int gen_not(FILE *out, Func *f, const Op *op)
{
    if (op->dst >= 0 && f->vregs[op->dst].width == 1) {
        /* Byte NOT: A = ~src[0], stored as ONE byte. The width-2 path below
           commits a word, which overruns a one-byte slot. */
        load_byte_to_a(out, f, op->src[0]);
        emit(out, "cpl");
        return finalize_byte_result(out, f, op, 1);
    }
    if (try_pair_bitop(out, f, op, NULL)) return 0;
    if (op->dst >= 0 && f->vregs[op->dst].width == 4) {
        /* Fused load+cpl: walk HL through the source slot reading
           each byte into A, complement, write into the target
           register. Avoids the separate full DEHL load + 4× byte
           cpl chain (~16T saved per occurrence). Gated on a slot
           read (no DEHL cache hit, no FP mode). */
        if (!fp_active(f) && !dehl_has(op->src[0])) {
            int off = slot_sp_off(f, op->src[0]);
            emit(out, "ld\thl,%d", off);
            emit(out, "add\thl,sp");
            emit(out, "ld\ta,(hl)"); emit(out, "cpl");
            emit(out, "ld\tc,a");           /* C = ~byte0 */
            emit(out, "inc\thl");
            emit(out, "ld\ta,(hl)"); emit(out, "cpl");
            emit(out, "ld\tb,a");           /* B = ~byte1 */
            emit(out, "inc\thl");
            emit(out, "ld\ta,(hl)"); emit(out, "cpl");
            emit(out, "ld\te,a");           /* E = ~byte2 */
            emit(out, "inc\thl");
            emit(out, "ld\ta,(hl)"); emit(out, "cpl");
            emit(out, "ld\td,a");           /* D = ~byte3 */
            emit(out, "ld\thl,bc");         /* HL = low half */
            store_dehl_finalize(out, f, op->dst);
            return 0;
        }
        /* Long ~: cpl each byte of DEHL. The chain reads H/L/E/D
           only — no BC use. Tell load_to_dehl's FP path to skip
           its BC stash (saves 2B). store_dehl_finalize at the
           tail handles re-publishing BC for the new dst. */
        L.la.cur_load_to_dehl_no_bc = 1;
        load_to_dehl(out, f, op->src[0]);
        emit(out, "ld\ta,l"); emit(out, "cpl"); emit(out, "ld\tl,a");
        emit(out, "ld\ta,h"); emit(out, "cpl"); emit(out, "ld\th,a");
        emit(out, "ld\ta,e"); emit(out, "cpl"); emit(out, "ld\te,a");
        emit(out, "ld\ta,d"); emit(out, "cpl"); emit(out, "ld\td,a");
        store_dehl_finalize(out, f, op->dst);
        return 0;
    }
    /* Bitwise complement: HL = ~src[0]. */
    if (!hl_has(op->src[0]))
        load_to_hl(out, f, op->src[0]);
    else
        ss_note_cache_read(f, op->src[0]);
    emit(out, "ld\ta,h");
    emit(out, "cpl");
    emit(out, "ld\th,a");
    emit(out, "ld\ta,l");
    emit(out, "cpl");
    emit(out, "ld\tl,a");
    commit_hl_word(out, f, op->dst);
    return 0;
}

/* HL = max(src[0], 0), signed word. The negative path loads zero over a local
   label, not an ASMPC skip: the text passes treat a label as a merge point,
   so none of them carries "HL = 0" past it. */
static int gen_smax0(FILE *out, Func *f, const Op *op)
{
    if (!hl_has(op->src[0]))
        load_to_hl(out, f, op->src[0]);
    else
        ss_note_cache_read(f, op->src[0]);
    int lbl = L.cmp_label_counter++;
    if (CPU_HAS_CB_SHIFTS()) {
        emit(out, "bit\t7,h");
        emit(out, "jr\tz,L_f%d_cmp_ok_%d", L.func_emit_idx, lbl);
    } else {
        emit(out, "ld\ta,h");
        emit(out, "add\ta,a");
        emit(out, "jp\tnc,L_f%d_cmp_ok_%d", L.func_emit_idx, lbl);
        invalidate_a_cache();
    }
    emit(out, "ld\thl,0");
    fprintf(out, "L_f%d_cmp_ok_%d:\n", L.func_emit_idx, lbl);
    commit_hl_word(out, f, op->dst);
    return 0;
}

static int fold_producer_skip(Func *f, const Op *prod);
/* Does anything besides the current op read v? Then the byte a load-through-A
   leaves in A may serve that read, and its slot store must stay avoidable. */
static int read_again_soon(const Func *f, int v)
{
    if (!cur_bb || cur_op_idx < 0 || cur_op_idx >= cur_bb->n_ops) return 1;
    /* Only this op reads v: nothing later can use the byte left in A. */
    return find_unique_use(f, v) != &cur_bb->ops[cur_op_idx];
}

static int pack8_direct_ok(const Func *f, int v);
static int pack8_sp_direct_ok(const Func *f, int v);

/* A frame byte read once more than here and not again soon: load it straight
   into register `r` (e, l, d) instead of through A. Returns 1 when it did. */
static int byte_to_reg_direct_ex(FILE *out, const Func *f, int v, const char *r, int check_soon)
{
    /* A already holds the byte: a slot reload is pointless, and if lazy spill
       elided the store it reads a slot that was never written. */
    if (a_has(v)) return 0;
    if (byte_is_parked(f, v) && (*r == 'l' || *r == 'e')) {        /* [byte-park] */
        if (*r == 'l') pending_spill_resolve();
        park_byte_pop(out, f, v, *r == 'l' ? "hl" : "de", 1);
        if (*r == 'l') hl_about_to_change(-1);
        else           invalidate_de_cache();
        return 1;
    }
    if (opt_disabled("byte-direct-l") || (check_soon && read_again_soon(f, v))) return 0;
    if (check_soon == 2 && opt_disabled("byte-direct-st")) return 0;
    if (!(pack8_direct_ok(f, v) || pack8_sp_direct_ok(f, v))) return 0;
    ss_note_reload(f, v);
    if (fp_active(f)) {
        emit(out, "ld\t%s,(%s%+d)", r, frame_reg(), slot_ix_off(f, v));
    } else {
        pending_spill_resolve();
        emit_byte_slot_addr(out, f, v);
        emit(out, "ld\t%s,(hl)", r);
        hl_about_to_change(-1);
    }
    return 1;
}

static int byte_to_reg_direct(FILE *out, const Func *f, int v, const char *r)
{
    return byte_to_reg_direct_ex(out, f, v, r, !strcmp(r, "e") ? 2 : 1);
}

/* `x ^= (unsigned)b << 8` (or `|=`) updated in place, x not in BC: the shifted
   value only has a high half, so the update is one byte op on the high byte of
   x. With the byte b already in A and x in HL, in a frame slot or at the top of
   the stack, load x into HL, `xor h; ld h,a` and commit: the `ld h,a; ld l,0;
   ex de,hl` build of the shifted byte and the six-instruction two-byte xor go.
   The window (zero-extend, shift, xor) is decided at the zero-extend, which and
   the shift then emit nothing; the XOR does the work, so the commit sees its
   own op's liveness. Both checks below are made at the zero-extend and hold at
   the XOR, since nothing is emitted in between. */
static int hibyte_hl_ok(Func *f, int byte_v, const Op *xr)
{
    int dst = xr->dst;
    if (opt_disabled("hl-hibyte") || opt_disabled("bc-hibyte")) return 0;
    PhysReg h = ir_home_assigned(f, dst);
    if (h != IR_PR_SPILL && h != IR_PR_STACK && h != IR_PR_HL) return 0;
    if (f->vregs[dst].flags & (IR_VREG_VOLATILE | IR_VREG_ADDR_TAKEN)) return 0;
    if (g_hc.home_is_word && dst == g_hc.func_whome) return 0;
    if (!a_has(byte_v)) return 0;               /* the byte was just loaded: it is in A */
    /* Loading x into HL must leave A alone, because A holds the byte and it has
       no slot to come back from. A value already in HL/BC/DE, or parked on the
       stack, is read without A; a frame word is only on a CPU with an IX frame
       (the sp frames and gbz80 read it through `ld a,(hl+)`, which takes A),
       except the word at the top of the stack, read by `pop hl; push hl`. */
    return hl_has(dst) || bc_has(dst) || de_has(dst)
        || (vreg_is_pr_stack(f, dst) && stack_parked(dst))
        || (fp_active(f) && !IS_GBZ80() && h == IR_PR_SPILL && slot_off(f, dst) >= 0
            && !(f->vregs[dst].flags & (IR_VREG_NO_SLOT | IR_VREG_DEAD_SPILL
                                        | IR_VREG_PARAM_IN_PLACE)))
        || (!fp_active(f) && h == IR_PR_SPILL && tos_pushpop_load_ok(f)
            && slot_off(f, dst) + L.cur_sp_adjust == 0
            && !(f->vregs[dst].flags & (IR_VREG_NO_SLOT | IR_VREG_DEAD_SPILL
                                        | IR_VREG_PARAM_IN_PLACE)));
}

/* The XOR/OR of a window decided by hibyte_hl_ok. */
static void hibyte_hl_emit(FILE *out, Func *f, int byte_v, const Op *xr)
{
    int dst = xr->dst;
    load_to_hl(out, f, dst);
    if (!a_has(byte_v)) {                       /* a path took A after all: the byte is gone */
        ir_lower_loc();
        fprintf(stderr, "ir_lower: internal error: the high-byte merge lost its byte in A\n");
        exit(1);
    }
    emit(out, "%s\th", xr->kind == IR_XOR ? "xor" : "or");
    emit(out, "ld\th,a");
    invalidate_a_cache();
    hl_about_to_change(-1);
    commit_hl_result(out, f, dst);
}

static int gen_conv_zx(FILE *out, Func *f, const Op *op)
{
    int src_w = f->vregs[op->src[0]].width;
    int dst_w = f->vregs[op->dst].width;
    if (dst_w == 4 && long_zx_of(f, op->dst) && fold_producer_skip(f, op)) return 0;
    /* `x ^= (unsigned)b << 8` (or `|=`) into a word held in BC: zero-extend,
       shift and update are one byte op on B. The two ops behind this one are
       consumed here (see gen_shl for the same fusion starting at the shift). */
    if (src_w == 1 && dst_w == 2 && cur_bb && cur_op_idx + 2 < cur_bb->n_ops
        && !opt_disabled("bc-hibyte")) {
        const Op *sh = &cur_bb->ops[cur_op_idx + 1];
        const Op *xr = &cur_bb->ops[cur_op_idx + 2];
        if (sh->kind == IR_SHL && sh->src[0] == op->dst && sh->src[1] == -1
            && (sh->imm & 0x1f) == 8 && sh->dst >= 0 && f->vregs[sh->dst].width == 2
            && (xr->kind == IR_XOR || xr->kind == IR_OR)
            && xr->src[1] == sh->dst && xr->src[0] == xr->dst
            && xr->src[0] != sh->dst && xr->src[0] != op->dst
            && f->vregs[xr->dst].width == 2
            && find_unique_use(f, op->dst) == sh
            && find_unique_use(f, sh->dst) == xr
            && (bc_word_home_ok(f, xr->dst) || hibyte_hl_ok(f, op->src[0], xr))) {
            if (bc_word_home_ok(f, xr->dst)) {
                load_byte_to_a(out, f, op->src[0]);
                emit(out, "%s\tb", xr->kind == IR_XOR ? "xor" : "or");
                emit(out, "ld\tb,a");
                invalidate_a_cache();
                if (hl_has(xr->dst)) invalidate_hl_cache();
                if (de_has(xr->dst)) invalidate_de_cache();
                cache_bc(xr->dst);
                L.la.cur_skip_next_op = 2;
                return 0;
            }
            /* HL form: emit nothing here or at the shift; the XOR merges */
            L.la.cur_hibyte_byte = op->src[0] + 1;
            L.la.cur_hibyte_shl = sh->dst + 1;
            return 0;
        }
    }
    if (dst_w == 1) {
        /* Zero-extend whose result is only consumed at byte width
           (ir_opt_narrow_byte narrowed the dst): the low byte of the
           source IS the result — a byte copy through A, no widening. */
        load_byte_to_a(out, f, op->src[0]);
        return finalize_byte_result(out, f, op, 1);
    }
    if (src_w == 1 && dst_w == 2 && byte_to_reg_direct(out, f, op->src[0],
                                                       vreg_is_pr_de(f, op->dst) ? "e" : "l")) {
        /* A frame byte read once: straight into the low half, not through A. */
        if (vreg_is_pr_de(f, op->dst)) {
            emit(out, "ld\td,0");
            cache_de(op->dst);
            return 0;
        }
        const Op *use = find_unique_use(f, op->dst);
        if (!(use && use->kind == IR_PUSH_ARG && use->hi_dc))
            emit(out, "ld\th,0");
        commit_hl_word(out, f, op->dst);
        return 0;
    }
    if (src_w == 1 && dst_w == 2) {
        load_byte_to_a(out, f, op->src[0]);
        /* PR_DE: write into E,D directly. Same instruction count
           as L,H but no spill follows. */
        if (vreg_is_pr_de(f, op->dst)) {
            emit(out, "ld\te,a");
            emit(out, "ld\td,0");
            cache_de(op->dst);
            return 0;
        }
        emit(out, "ld\tl,a");
        const Op *use = find_unique_use(f, op->dst);
        if (!(use && use->kind == IR_PUSH_ARG && use->hi_dc))
            emit(out, "ld\th,0");
        commit_hl_word(out, f, op->dst);
        return 0;
    }
    if (src_w == 1 && dst_w == 4) {
        /* Char → long zero-extend: A into L, clear H/E/D. */
        load_byte_to_a(out, f, op->src[0]);
        emit(out, "ld\tl,a");
        emit(out, "ld\th,0");
        emit(out, "ld\tde,0");
        store_dehl_finalize(out, f, op->dst);
        return 0;
    }
    if (src_w == 2 && dst_w == 4) {
        /* Int → long zero-extend: load HL, clear DE. */
        load_to_hl(out, f, op->src[0]);
        emit(out, "ld\tde,0");
        store_dehl_finalize(out, f, op->dst);
        return 0;
    }
    if (src_w == 4 && dst_w == 4) {     /* identity (same-width zero-extend) */
        load_to_dehl(out, f, op->src[0]);
        store_dehl_finalize(out, f, op->dst);
        return 0;
    }
    if (src_w == 2 && dst_w == 2) {     /* identity */
        load_to_hl(out, f, op->src[0]);
        store_hl(out, f, op->dst);
        return 0;
    }
    fprintf(stderr, "ir_lower: CONV_ZX %d→%d not supported\n", src_w, dst_w);
    return -1;
}

static int gen_conv_sx(FILE *out, Func *f, const Op *op)
{
    int src_w = f->vregs[op->src[0]].width;
    int dst_w = f->vregs[op->dst].width;
    if (dst_w == 1) {
        /* Sign-extend whose result is only consumed at byte width
           (ir_opt_narrow_byte narrowed the dst): the low byte of the
           source IS the result — a byte copy through A, the high-byte
           sign-fill is dead. Mirrors the gen_conv_zx dst_w==1 path. */
        load_byte_to_a(out, f, op->src[0]);
        return finalize_byte_result(out, f, op, 1);
    }
    if (src_w == 1 && dst_w == 2) {
        load_byte_to_a(out, f, op->src[0]);
        /* PR_DE: write into E,D. The rlca/sbc-a-a sign-extend
           trick is unchanged — it leaves the extended byte in A,
           we just store to D instead of H. */
        if (vreg_is_pr_de(f, op->dst)) {
            emit(out, "ld\te,a");
            emit(out, "rlca");
            emit(out, "sbc\ta,a");
            emit(out, "ld\td,a");
            cache_de(op->dst);
            return 0;
        }
        emit(out, "ld\tl,a");
        /* Sign-extend A into H via the rlca/sbc-a-a trick:
           rlca rotates bit 7 into CF; sbc a,a fills A with 0 or -1. */
        emit(out, "rlca");
        emit(out, "sbc\ta,a");
        emit(out, "ld\th,a");
        commit_hl_word(out, f, op->dst);
        return 0;
    }
    if (src_w == 1 && dst_w == 4) {
        /* Char → long sign-extend: A's bit 7 fills H, E, D. */
        load_byte_to_a(out, f, op->src[0]);
        emit(out, "ld\tl,a");
        emit(out, "rlca");
        emit(out, "sbc\ta,a");           /* A = 0 or 0xff */
        emit(out, "ld\th,a");
        emit(out, "ld\te,a");
        emit(out, "ld\td,a");
        store_dehl_finalize(out, f, op->dst);
        return 0;
    }
    if (src_w == 2 && dst_w == 4) {
        /* Int → long sign-extend: H's bit 7 fills DE. */
        load_to_hl(out, f, op->src[0]);
        emit(out, "ld\ta,h");
        emit(out, "rlca");
        emit(out, "sbc\ta,a");
        emit(out, "ld\te,a");
        emit(out, "ld\td,a");
        store_dehl_finalize(out, f, op->dst);
        return 0;
    }
    if (src_w == 2 && dst_w == 2) {
        load_to_hl(out, f, op->src[0]);
        store_hl(out, f, op->dst);
        return 0;
    }
    if (src_w == 4 && dst_w == 4) {
        /* Same-width long sign-extend = identity; copy through DEHL. */
        load_to_dehl(out, f, op->src[0]);
        store_dehl_finalize(out, f, op->dst);
        return 0;
    }
    fprintf(stderr, "ir_lower: CONV_SX %d→%d not supported\n", src_w, dst_w);
    return -1;
}

static int frame_slot_of(const Func *f, const Op *op, int *ofs);
static const char *idx_deref_reg(const Func *f, const Op *op, int width);

/* A word->byte truncation whose only reader is the byte store right after it,
   with the word resident in BC and no offset or post-step: the store writes C
   itself (`ld (hl),c`), so the truncation emits nothing. */
/* The truncation last left to its store. The store goes by this and does not ask again:
   a truncation that was not fused may itself have put the word in BC. */
static const Op *trunc_fused;
static int trunc_fuses_to_store(const Func *f, const Op *tr, const Op *st)
{
    if (!tr || !st || opt_disabled("trunc-store-bc")) return 0;
    if (tr->kind != IR_CONV_TRUNC || st->kind != IR_ST_MEM) return 0;
    if (st->mem.kind != IR_MEM_VREG || st->src[0] != tr->dst
        || st->mem.base == tr->dst || st->mem.offset != 0
        || st->mem.post_step || st->mem.volatile_ || st->mem.bank_fn)
        return 0;
    if (tr->dst < 0 || f->vregs[tr->dst].width != 1
        || tr->src[0] < 0 || f->vregs[tr->src[0]].width != 2)
        return 0;
    if (vreg_use_count_fn(f, tr->dst) != 1) return 0;
    if (f->vregs[tr->dst].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE)) return 0;
    /* The walking pointer homed in DE: `ld a,c; ld (de),a`. */
    if (g_hc.home_is_word && g_hc.de_home >= 0 && f->de_home_is_ptr
        && st->mem.base == g_hc.func_whome && vreg_in_pr_de(f, st->mem.base)
        && !st->mem.chain && !opt_disabled("de-ptr-trunc-store")) {
        return bc_has(tr->src[0]) && !hl_has(st->mem.base);
    }
    /* Only where the store takes the generic byte path: every earlier form
       (chain, symbol base, DE home, frame slot, index register, BC/DE pointer)
       loads the byte through A itself. */
    if (st->mem.chain || g_hc.de_home >= 0 || g_hc.func_whome >= 0) return 0;
    if (st->mem.base < 0 || st->mem.base >= f->n_vregs) return 0;
    if (g_hc.remat_def && g_hc.remat_def[st->mem.base]) return 0;
    if (vreg_in_pr_bc(f, st->mem.base) || vreg_in_pr_de(f, st->mem.base)) return 0;
    if (vreg_is_pr_stack(f, st->mem.base)) return 0;
    { int ofs; if (frame_slot_of(f, st, &ofs) >= 0) return 0; }
    if (idx_deref_reg(f, st, 1)) return 0;
    return bc_has(tr->src[0]) && st->mem.base != tr->src[0];
}

/* Is the value just truncated into byte vreg v returned straight away? The ops
   after the current one must be nothing but byte-wide copies or extends of it,
   each its only reader, ending in the RET of a byte-returning function. The
   char-return ABI hands the byte back in L and A is dead at the return, so a
   byte written to A for such a value is never read; nothing between can clobber
   HL either, as there is nothing between. */
static int byte_feeds_only_ret(const Func *f, int v)
{
    if (f->ret_width != 1 || !cur_bb || opt_disabled("ret-byte-l")) return 0;
    for (int j = cur_op_idx + 1; j < cur_bb->n_ops; j++) {
        const Op *u = &cur_bb->ops[j];
        if (f->vregs[v].width != 1 || vreg_use_count_fn(f, v) != 1) return 0;
        int us[16];
        int nu = ir_op_uses(u, us, 16);
        if (nu != 1 || us[0] != v) return 0;
        if (u->kind == IR_RET) return 1;
        if ((u->kind != IR_CONV_ZX && u->kind != IR_CONV_SX && u->kind != IR_MOV)
            || u->dst < 0)
            return 0;
        v = u->dst;
    }
    return 0;
}

static int gen_conv_trunc(FILE *out, Func *f, const Op *op)
{
    int src_w = f->vregs[op->src[0]].width;
    int dst_w = f->vregs[op->dst].width;
    const Op *br = byte_remat_of(f, op->dst);
    trunc_fused = NULL;
    if (dst_w == 1 && br && br->kind == IR_LD_IMM) return 0;
    if (cur_bb && cur_op_idx + 1 < cur_bb->n_ops
        && trunc_fuses_to_store(f, op, &cur_bb->ops[cur_op_idx + 1])) {
        trunc_fused = op;
        return 0;
    }
    if ((src_w == 1 || src_w == 2) && dst_w == 1) {
        /* 2→1 narrow, or 1→1 no-op trunc (e.g. `(signed char)(char_expr)`
           where the expr was already evaluated at byte width, or a
           narrowed binop feeding `c = c<op>x`). Either way the low byte
           is the result; copy it through A. A width-1 src stays in A
           (no HL widening) and hits the producer's A-cache.
           IR_CONV_TRUNC_HI means the shr8trunc ir_match pattern fused a
           dead `(x>>8)` into this op — op->src[0] is the PRE-shift value
           and the result is its HIGH byte, not its low one. */
        if (src_w == 1) {
            load_byte_to_a(out, f, op->src[0]);
        } else if (op->kind != IR_CONV_TRUNC_HI && hl_has(op->src[0])
                   && byte_feeds_only_ret(f, op->dst)) {
            /* the byte is returned straight from L: no copy through A */
            cache_hl(op->dst);
            return 0;
        } else if (op->kind != IR_CONV_TRUNC_HI && hl_has(op->src[0])) {
            /* the word is in HL: its low byte goes to the slot straight from L */
            ss_note_cache_read(f, op->src[0]);
            store_byte_from_reg(out, f, op->dst, "l");
            return 0;
        } else {
            load_byte_half_to_a(out, f, op->src[0], op->kind == IR_CONV_TRUNC_HI);
        }
        store_a_byte(out, f, op->dst);
        return 0;
    }
    if (src_w == 2 && dst_w == 2) {
        /* UNREACHABLE in practice — the frontend folds a same-width conversion
           and never emits CONV_TRUNC for it. Instrumented 2026-09-03 across the
           28-bench corpus, the whole long_ir suite, emu.c and clisp: zero hits.
           So do not bother giving this the commit_hl_result treatment the 4->2
           case below gets; it was tried and is worth exactly nothing. */
        load_to_hl(out, f, op->src[0]);
        store_hl(out, f, op->dst);
        return 0;
    }
    if (src_w == 4 && dst_w == 2) {
        /* Long → int: just take the low half (HL of DEHL). A frame-resident
           long not held in registers is read as its low word only. */
        if (fp_active(f) && !dehl_has(op->src[0]) && !hl_has(op->src[0])
            && ir_home_assigned(f, op->src[0]) == IR_PR_SPILL
            && !vreg_is_remat(f, op->src[0])
            && !fp_tos_slot(f, op->src[0])
            && fp_offset_fits(slot_ix_off(f, op->src[0]))) {
            pending_spill_resolve();
            ss_note_reload(f, op->src[0]);
            emit(out, "ld\thl,(%s%+d)", frame_reg(), slot_ix_off(f, op->src[0]));
            invalidate_hl_cache();
        } else
        load_to_dehl(out, f, op->src[0]);
        /* [trunc-res] HL holds the result — say so. The old form spilled it
           and then invalidated the cache, so the consumer one op later reloaded
           the slot that had just been written (`ld (ix-N),hl; ld de,(ix-N)`
           where `ex de,hl` would do). commit_hl_result also lets the dead-store
           pass drop the spill outright and routes a PR_DE dst into DE. */
        commit_hl_result(out, f, op->dst);
        return 0;
    }
    if (src_w == 4 && dst_w == 1) {
        /* Long → char: take low byte of low half. The store reads L and
           leaves DEHL as it was, so a later byte of the same long is still
           taken from the registers. */
        load_to_dehl(out, f, op->src[0]);
        ss_note_cache_read(f, op->src[0]);
        store_byte_from_reg(out, f, op->dst, "l");
        return 0;
    }
    fprintf(stderr, "ir_lower: CONV_TRUNC %d→%d not supported\n", src_w, dst_w);
    return -1;
}

static int gen_conv_byte_to_high(FILE *out, Func *f, const Op *op)
{
    int src_w = f->vregs[op->src[0]].width;
    int dst_w = f->vregs[op->dst].width;
    if (src_w == 1 && dst_w == 2) {
        load_byte_to_a(out, f, op->src[0]);
        if (vreg_is_pr_de(f, op->dst)) {
            emit(out, "ld\td,a");
            emit(out, "ld\te,0");
            cache_de(op->dst);
            return 0;
        }
        emit(out, "ld\th,a");
        emit(out, "ld\tl,0");
        commit_hl_word(out, f, op->dst);
        return 0;
    }
    fprintf(stderr, "ir_lower: CONV_BYTE_TO_HIGH %d→%d not supported\n",
            src_w, dst_w);
    return -1;
}

/* A byte read straight from its IX frame slot: held nowhere else. */
/* Slot offset without the accounting slot_off/slot_ix_off do: a predicate must
   not count as an IX access or as a use of the slot. */
static int slot_raw(const Func *f, int v)
{
    return (f->vregs[v].flags & IR_VREG_PARAM_IN_PLACE) ? param_caller_off(f, v)
                                                         : f->vreg_spill_slot[v];
}

static int pack8_direct_ok(const Func *f, int v)
{
    if (opt_disabled("pack8-direct") || !fp_active(f) || v < 0) return 0;
    if (f->vregs[v].width != 1 || slot_raw(f, v) < 0) return 0;
    if (!fp_offset_fits(slot_raw(f, v) - f->frame_size)) return 0;
    if (L.af_park_depth > 0 || a_has(v) || hl_has(v) || de_has(v) || bc_has(v)) return 0;
    if (vreg_is_pr_stack(f, v) || vreg_is_remat(f, v) || byte_remat_of(f, v)) return 0;
    if (idxhalf_phys(f, v) != IR_PR_NONE || byte_home_phys(f, v) != IR_PR_NONE) return 0;
    if (vreg_in_idx2(f, v)) return 0;
    return 1;
}

/* A byte read from its sp-relative frame slot: held nowhere else. */
static int pack8_sp_direct_ok(const Func *f, int v)
{
    if (opt_disabled("pack8-direct") || fp_active(f) || v < 0) return 0;
    if (f->vregs[v].width != 1 || slot_raw(f, v) < 0) return 0;
    if (L.af_park_depth > 0 || a_has(v) || hl_has(v) || de_has(v) || bc_has(v)) return 0;
    if (vreg_is_pr_stack(f, v) || vreg_is_remat(f, v) || byte_remat_of(f, v)) return 0;
    if (idxhalf_phys(f, v) != IR_PR_NONE || byte_home_phys(f, v) != IR_PR_NONE) return 0;
    if (vreg_in_idx2(f, v)) return 0;
    return 1;
}

/* dst = src + (src < 0 ? mask : 0), width 2: the rounding bias of a signed
   division by 2^k (mask = 2^k - 1), added only when the value is negative. */
static int gen_biasneg(FILE *out, Func *f, const Op *op)
{
    if (op->dst >= 0 && op->src[0] >= 0 && f->vregs[op->dst].width == 2
        && f->vregs[op->src[0]].width == 1) {
        /* Narrowed since: a word that fits a byte is never negative, so there is
           nothing to add. */
        load_to_hl(out, f, op->src[0]);
        commit_hl_result(out, f, op->dst);
        return 0;
    }
    if (op->dst < 0 || op->src[0] < 0 || f->vregs[op->dst].width != 2
        || f->vregs[op->src[0]].width != 2 || op->imm < 1 || op->imm > 15) {
        fprintf(stderr, "ir_lower: BIASNEG needs a word and a mask of 1..15\n");
        return -1;
    }
    load_to_hl(out, f, op->src[0]);
    int lbl = L.cmp_label_counter++;
    emit(out, "ld\ta,h");
    emit(out, "rla");                           /* carry = sign */
    emit(out, "jr\tnc,L_f%d_cmp_ok_%d", L.func_emit_idx, lbl);
    if (op->imm <= 3) {
        for (int i = 0; i < (int)op->imm; i++) emit(out, "inc\thl");
    } else {
        emit(out, "ld\tde,%d", (int)op->imm);
        emit(out, "add\thl,de");
        invalidate_de_cache();
    }
    fprintf(out, "L_f%d_cmp_ok_%d:\n", L.func_emit_idx, lbl);
    invalidate_a_cache();
    hl_about_to_change(-1);
    commit_hl_word(out, f, op->dst);
    return 0;
}

/* dst (word) = (src[1] << 8) | src[0], both sources bytes. load_binop_operands
   zero-extends each into a register pair (HL = low byte, DE = high byte), so the
   pack is one move. */
static int gen_pack8(FILE *out, Func *f, const Op *op)
{
    if (op->dst < 0 || op->src[0] < 0 || op->src[1] < 0
        || f->vregs[op->dst].width != 2
        || f->vregs[op->src[0]].width != 1 || f->vregs[op->src[1]].width != 1) {
        fprintf(stderr, "ir_lower: PACK8 needs two bytes and a word\n");
        return -1;
    }
    if (pack8_direct_ok(f, op->src[0]) && pack8_direct_ok(f, op->src[1])) {
        /* Both bytes sit in IX-addressed frame slots: load each straight into
           its half of the target pair, no zero-extension. */
        int o0 = slot_ix_off(f, op->src[0]), o1 = slot_ix_off(f, op->src[1]);
        ss_note_reload(f, op->src[0]);
        ss_note_reload(f, op->src[1]);
        if (vreg_is_pr_de(f, op->dst)) {
            emit(out, "ld\te,(%s%+d)", frame_reg(), o0);
            emit(out, "ld\td,(%s%+d)", frame_reg(), o1);
            cache_de(op->dst);
            return 0;
        }
        hl_about_to_change(-1);
        emit(out, "ld\tl,(%s%+d)", frame_reg(), o0);
        emit(out, "ld\th,(%s%+d)", frame_reg(), o1);
        if (de_has(op->dst)) invalidate_de_cache();
        commit_hl_word(out, f, op->dst);
        return 0;
    }
    if (pack8_sp_direct_ok(f, op->src[0]) && pack8_sp_direct_ok(f, op->src[1])
       ) {
        /* sp mode: read each byte through one slot address, walking from the
           first to the second; the first goes through A, the second straight
           into its register half. */
        pending_spill_resolve();
        ss_note_reload(f, op->src[0]);
        ss_note_reload(f, op->src[1]);
        int de = vreg_is_pr_de(f, op->dst);
        emit_byte_slot_addr(out, f, op->src[0]);
        if (de) {
            emit(out, "ld\te,(hl)");
            emit_byte_slot_addr(out, f, op->src[1]);
            emit(out, "ld\td,(hl)");
            hl_about_to_change(-1);
            cache_de(op->dst);
            return 0;
        }
        emit(out, "ld\ta,(hl)");
        emit_byte_slot_addr(out, f, op->src[1]);
        emit(out, "ld\th,(hl)");
        emit(out, "ld\tl,a");
        invalidate_a_cache();
        if (de_has(op->dst)) invalidate_de_cache();
        commit_hl_word(out, f, op->dst);
        return 0;
    }
    load_binop_operands(out, f, op);
    if (vreg_is_pr_de(f, op->dst)) {
        emit(out, "ld\td,e");              /* D = high byte */
        emit(out, "ld\te,l");              /* E = low byte */
        cache_de(op->dst);                  /* HL still holds src[0] */
        return 0;
    }
    emit(out, "ld\th,e");
    commit_hl_word(out, f, op->dst);
    if (de_has(op->dst)) invalidate_de_cache();       /* DE holds the old value */
    return 0;
}

/* dst (long) = (src[1] << 16) | src[0], both sources words: the long lives in
   DE:HL, so loading the two operands IS the join. */
static int gen_join16(FILE *out, Func *f, const Op *op)
{
    if (op->dst < 0 || op->src[0] < 0 || op->src[1] < 0
        || f->vregs[op->dst].width != 4
        || f->vregs[op->src[0]].width != 2 || f->vregs[op->src[1]].width != 2) {
        fprintf(stderr, "ir_lower: JOIN16 needs two words and a long\n");
        return -1;
    }
    L.join_tos_ok = 1;
    load_binop_operands(out, f, op);
    L.join_tos_ok = 0;
    store_dehl_finalize(out, f, op->dst);
    return 0;
}

/* A barrel-shift result whose only reader is the call-argument push right after
   it is pushed straight from DE. Returns 1 when it did (the push op is
   skipped). */
static int barrel_push_fuse(FILE *out, const Func *f, const Op *op)
{
    if (opt_disabled("barrel-push")) return 0;
    if (!cur_bb || cur_op_idx < 0 || cur_op_idx + 1 >= cur_bb->n_ops) return 0;
    if (&cur_bb->ops[cur_op_idx] != op) return 0;
    const Op *nx = &cur_bb->ops[cur_op_idx + 1];
    if (nx->kind != IR_PUSH_ARG || nx->src[0] != op->dst || op->dst < 0) return 0;
    if (f->vregs[op->dst].width != 2 || func_has_pr_bc(f)) return 0;
    if (vreg_is_pr_de(f, op->dst) || vreg_is_pr_stack(f, op->dst)) return 0;
    if (find_unique_use(f, op->dst) != nx) return 0;
    emit_sp(out, 2, "push\tde");
    L.la.cur_skip_next_op = 1;
    invalidate_hl_cache();
    invalidate_de_cache();
    return 1;
}

/* z80n constant 16-bit shift via `bsla/bsrl de,b`. Fires only when it
   does NOT grow code vs the unrolled form: SHL unrolls to N `add hl,hl`
   (1B each), SHR to N `srl h;rr l` (2B each), both with a ld-pair
   reduction at >=8 (cost N-6 there). The barrel form adds a fixed
   `ld b,N` + `ex de,hl` + `bsxa de,b` (+ `ex de,hl` unless dst is PR_DE)
   on top of the shared load_to_hl. So it wins for SHR N>=3 and SHL N>=6
   (and high counts) where add-hl-hl's cheapness no longer dominates.
   bsxa sets no flags, but the result is a value, never a branch cond.
   Returns 1 if it emitted the shift. */
static void emit_z80n_barrel_shift(FILE *out, Func *f, const Op *op,
                                   const char *mnem);
static int try_const_barrel(FILE *out, Func *f, const Op *op, int is_shr)
{
    if (!(IS_Z80N()) || op->src[1] >= 0)
        return 0;
    int n = (int)op->imm & 0x1f;
    if (n < 1 || n >= 16) return 0;          /* 0 and >=16 handled by caller */
    int unroll = (n >= 8) ? (n - 6) : (is_shr ? 2 * n : n);
    int pr_de  = vreg_is_pr_de(f, op->dst);
    /* +2 when a live BC must be saved around the count load (see below). */
    int barrel = 5 + (pr_de ? 0 : 1) + (L.rs.bc >= 0 ? 2 : 0);
    if (unroll < barrel) return 0;
    /* `ld b,N` clobbers B; a live BC tenant (rs.bc>=0) may be
       register-resident with a stale slot, so push/pop it — bsxa sets no
       flags and pop bc doesn't touch them, so K/CF etc. are irrelevant
       here anyway and BC is restored intact. */
    int bc_live = (L.rs.bc >= 0);
    if (!opt_disabled("barrel-load-de")) {
        load_to_de(out, f, op->src[0]);  /* DE = value */
        if (bc_live) emit(out, "push\tbc");
        emit(out, "ld\tb,%d", n);
    } else {
        load_to_hl(out, f, op->src[0]);
        if (bc_live) emit(out, "push\tbc");
        emit(out, "ld\tb,%d", n);
        emit_ex_de_hl(out);              /* DE = value */
    }
    emit(out, is_shr ? "bsrl\tde,b" : "bsla\tde,b");
    if (bc_live) emit(out, "pop\tbc");       /* restore live BC */
    invalidate_hl_cache();
    invalidate_de_cache();
    if (!bc_live) invalidate_bc_cache();
    if (barrel_push_fuse(out, f, op)) return 1;
    if (pr_de) { cache_de(op->dst); return 1; }
    emit_ex_de_hl(out);                  /* HL = result */
    commit_hl_word(out, f, op->dst);
    return 1;
}

/* True when block `b` lies inside a loop, judged from back edges in layout
   order: some block at or after `b` branches to one at or before it. Cheap and
   slightly generous (an irreducible shape counts as a loop), which only costs
   a missed saving or a few bytes, never correctness. */
static int bb_in_back_edge_span(const Func *f, int b)
{
    for (int t = b; t < f->n_bbs; t++) {
        const BB *bb = &f->bbs[t];
        int ns = ir_bb_n_succ(bb);
        for (int k = 0; k < ns; k++) {
            int h = ir_bb_succ_at(bb, k);
            if (h >= 0 && h <= b) return 1;
        }
    }
    return 0;
}

/* 8080/8085 constant long (width-4) shift. Whole-byte shifts are free
   register moves (no CB ops); only the count%8 residual goes to the
   l_lsl_dehl/l_lsr_dehl bit-loop. Without this split a `>>25` would loop
   the helper 25× instead of "drop 3 bytes + >>1".
   DEHL byte layout: L=b0, H=b1, E=b2, D=b3 (D = MSB).
   Caller has already handled count==0 and count>=32. */
static void gen_808x_long_const_shift(FILE *out, Func *f, const Op *op,
                                      int count, int is_shr)
{
    int byte_shift = count / 8;
    int bit_shift  = count % 8;
    /* Whole-byte part. When src isn't in the DEHL cache the slot is
       authoritative, so partial_load_long_{shr,shl} reads ONLY the
       surviving bytes straight into their final DEHL slots (e.g. >>24
       loads just byte 3 into L) — no wasted loads. But when src IS
       cached the slot may be stale (the partial load would read garbage,
       like the z80 path which also gates its partial load on !dehl_has),
       so recover the live value via load_to_dehl and shift the bytes in
       registers. byte_shift==0 needs the whole value either way. */
    if (byte_shift == 0) {
        load_to_dehl(out, f, op->src[0]);
    } else if (!dehl_has(op->src[0])) {
        if (is_shr) partial_load_long_shr(out, f, op->src[0], byte_shift);
        else        partial_load_long_shl(out, f, op->src[0], byte_shift);
    } else {
        /* Cached: DEHL/BC hold src (L=b0,H=b1,E=b2,D=b3). Move whole
           bytes in registers toward LSB (shr) or MSB (shl). */
        load_to_dehl(out, f, op->src[0]);
        if (is_shr && shr_trunc_dehl_moves(out, count, bit_shift != 0)) {
            /* only the bytes the truncation keeps were moved */
        } else if (is_shr) {
            switch (byte_shift) {
            case 1: emit(out,"ld\tl,h"); emit(out,"ld\th,e");
                    emit(out,"ld\te,d"); emit(out,"ld\td,0"); break;
            case 2: emit_de_to_hl(out);
                    emit(out,"ld\te,0"); emit(out,"ld\td,0"); break;
            case 3: emit(out,"ld\tl,d"); emit(out,"ld\th,0");
                    emit(out,"ld\te,0"); emit(out,"ld\td,0"); break;
            default: break;
            }
        } else {
            switch (byte_shift) {
            case 1: emit(out,"ld\td,e"); emit(out,"ld\te,h");
                    emit(out,"ld\th,l"); emit(out,"ld\tl,0"); break;
            case 2: emit_hl_to_de(out);
                    emit(out,"ld\th,0"); emit(out,"ld\tl,0"); break;
            case 3: emit(out,"ld\td,l"); emit(out,"ld\te,0");
                    emit(out,"ld\th,0"); emit(out,"ld\tl,0"); break;
            default: break;
            }
        }
    }
    /* Residual bit-shift (1..7). 8085 has native 16-bit shift ops the CB-less
       808x path otherwise can't use: `rl de` (RDEL) and `add hl,hl` chain a
       32-bit left shift in 2 ops/bit; a right shift has no native DE rotate so
       it falls to an `or a` + `rra` byte-chain MSB→LSB. The left chain is lean
       (2 ops/bit) so inline small counts; the right chain is 13 ops/bit so
       inline ONLY a single bit (the CRC `>>1` hot case) — multi-bit right
       shifts bloat with no real gain and keep the helper call. */
    int inline_8085 = IS_8085()
        && (is_shr ? (bit_shift == 1) : (bit_shift <= 3));
    /* Plain 8080 (no RDEL): the same chains through A. Per bit the helper loop
       costs the call, the count tests and the loop branch on top of the very
       same 7 (left) / 13 (right) instructions, so a few unrolled bits are far
       cheaper. Speed mode, up to 3 left / 2 right bits, inside a loop only. A left bit is 7 bytes against the helper call's 5, a
       right bit 13, so one-off shifts outside any loop (md5's rotates) cost
       more bytes than the ticks they save. */
    int inline_8080 = !IS_8085() && !c_opt_code_size
        && !opt_disabled("long-shift-inline")
        && (is_shr ? (bit_shift <= 2) : (bit_shift <= 3))
        && cur_bb && bb_in_back_edge_span(f, cur_bb->id);
    if (bit_shift && (inline_8085 || inline_8080)) {
        for (int i = 0; i < bit_shift; i++) {
            if (is_shr) {
                emit(out, "or\ta");            /* CY=0 → logical 0 into MSB */
                emit(out, "ld\ta,d"); emit(out, "rra"); emit(out, "ld\td,a");
                emit(out, "ld\ta,e"); emit(out, "rra"); emit(out, "ld\te,a");
                emit(out, "ld\ta,h"); emit(out, "rra"); emit(out, "ld\th,a");
                emit(out, "ld\ta,l"); emit(out, "rra"); emit(out, "ld\tl,a");
            } else if (inline_8085) {
                emit(out, "add\thl,hl");        /* low16<<1, bit15 -> CY */
                emit(out, "rl\tde");            /* RDEL: high16<<1 through CY */
            } else {
                emit(out, "add\thl,hl");        /* low16<<1, bit15 -> CY */
                emit(out, "ld\ta,e"); emit(out, "rla"); emit(out, "ld\te,a");
                emit(out, "ld\ta,d"); emit(out, "rla"); emit(out, "ld\td,a");
            }
        }
        if (is_shr || inline_8080) invalidate_a_cache();
    } else if (bit_shift) {
        emit(out, "ld\ta,%d", bit_shift);
        emit(out, is_shr ? "call\tl_lsr_dehl" : "call\tl_lsl_dehl");
    }
    invalidate_hl_bc();
    store_dehl_finalize(out, f, op->dst);
}

/* ---- Width-1 (8-bit) ALU lowering ---------------------------------
   The byte ops below keep the value in A and never widen to HL — no
   `ld h,0`, no 16-bit form on a known-zero high byte. ir_opt_narrow_byte
   produces the width-1 binops (a promoted int op whose result is only
   truncated back to a byte). */

/* Emit `<prefix><operand>` where the operand is the low byte of vreg m
   and A holds the OTHER operand. `prefix` is the instruction up to the
   operand: "and\t" / "or\t" / "xor\t" / "sub\t" / "add\ta," etc. Does
   not disturb A; may clobber HL (sp-rel slot addressing). */
/* Bit position if `m` (a byte mask) has exactly one bit set, else -1. */
static int single_bit_index(unsigned m)
{
    m &= 0xff;
    if (m == 0 || (m & (m - 1)) != 0) return -1;
    int n = 0;
    while ((m >> n) != 1) n++;
    return n;
}

/* A = A +/- K for a width-1 result. ±1 is `inc a` / `dec a`: 1 byte and 4T
   against `add a,1`'s 2 bytes and 7T. The two differ in CARRY -- inc/dec leave
   CF alone -- which is why this is confined to the byte add/sub sites, where
   the result is the byte in A and the carry-out is not a modelled value (the
   widening long paths build their carry with explicit `adc`, and the `cpl;
   add a,1` negations depend on the carry and do not come through here).
   `sub` is spelled without the `a,` operand to match the existing site. */
static void emit_byte_add_imm(FILE *out, unsigned k, int is_sub)
{
    k &= 0xff;
    int delta = is_sub ? -(int)k : (int)k;      /* value change mod 256 */
    if (((delta % 256) + 256) % 256 == 1)   { emit(out, "inc\ta"); return; }
    if (((delta % 256) + 256) % 256 == 255) { emit(out, "dec\ta"); return; }
    if (is_sub) emit(out, "sub\t%u", k);
    else        emit(out, "add\ta,%u", k);
}

/* True for the byte-ALU prefixes that leave Z/S set from the value they leave
   in A — and/or/xor. `cp` flags a value it does not keep, and add/sub also move
   carry, so neither qualifies. */
static int alu_prefix_sets_z_from_a(const char *p)
{
    return (p[0]=='a' && p[1]=='n' && p[2]=='d')
        || (p[0]=='o' && p[1]=='r')
        || (p[0]=='x' && p[1]=='o' && p[2]=='r');
}

/* Wrapper: whatever route the operand takes, an and/or/xor leaves Z set from
   the byte now in A, so record it for a following truth-test. */
static void byte_alu_operand_emit(FILE *out, const Func *f,
                                  const char *prefix, int m);
static void byte_alu_operand(FILE *out, const Func *f,
                             const char *prefix, int m)
{
    byte_alu_operand_emit(out, f, prefix, m);
    if (alu_prefix_sets_z_from_a(prefix)) L.rs.z_from_a = 1;
}

/* The byte ALU ops that have an r6k `a,(sp+n)` form: add sub and or xor cp
   (49 89/a9/c9/e9/d9/f9 nn). adc/sbc are NOT in that set, so they keep the
   address-in-HL path. */
static int alu_mem_prefix_ok(const char *p)
{
    static const char *ok[] = { "add\t", "sub\t", "and\t", "or\t",
                                "xor\t", "cp\t", NULL };
    for (int i = 0; ok[i]; i++) {
        size_t n = strlen(ok[i]);
        if (strncmp(p, ok[i], n) == 0) return 1;
    }
    return 0;
}

static void byte_alu_operand_emit(FILE *out, const Func *f,
                                  const char *prefix, int m)
{
    /* [byte-park] HL is free here in sp mode: the slot read below takes it for the
       address. With an IX frame the caller may still hold a value in it. */
    if (!fp_active(f) && byte_is_parked(f, m)) {
        pending_spill_resolve();
        emit(out, "%s%s", prefix, park_byte_pop(out, f, m, "hl", 0));
        hl_about_to_change(-1);
        return;
    }
    if (a_has(m))  { emit(out, "%sa", prefix); return; }
    /* Index-half home as an ALU source (add a,iyl / sub iyl / cp iyl …): the
       half is always valid and A is always the other operand, so no prefix
       reinterpretation issue. Must precede the slot read — an index home has
       no slot. */
    PhysReg ih = idxhalf_phys(f, m);
    if (ih != IR_PR_NONE) { emit(out, "%s%s", prefix, idxhalf_reg(ih)); return; }
    /* Byte home (PR_C/E/D/B) currently live in its register: read it directly
       (`xor e`, `add a,c` …). Must precede the slot read — a slot-backed E/D
       home may be DIRTY (the live value is in the register, the slot stale), and
       a slotless C/B home has no slot at all. (Latent before index halves: the
       commutative-operand order always loaded the byte home to A via
       load_byte_to_a; a home value only reaches here as the 2nd operand once
       another home occupies A.) */
    if (byte_home_holds(m)) {
        PhysReg bh = byte_home_phys(f, m);
        if (bh != IR_PR_NONE) { emit(out, "%s%s", prefix, byte_home_reg(bh)); return; }
    }
    if (hl_has(m)) { ss_note_cache_read(f, m); emit(out, "%sl", prefix); return; }
    if (de_has(m)) { ss_note_cache_read(f, m); emit(out, "%se", prefix); return; }
    if (bc_has(m)) { ss_note_cache_read(f, m); emit(out, "%sc", prefix); return; }
    /* A word homed in an index register has no slot: bring it into HL and take
       the low byte (A is the other operand, so it cannot carry it). */
    if (f->vregs[m].width == 2 && vreg_idx_home(f, m) != IR_PR_NONE) {
        emit_idx_word_to_reg(out, f, m, "hl");
        invalidate_hl_keep_de();     /* only HL changed */
        emit(out, "%sl", prefix);
        return;
    }
    /* [IR_BYTE_REMAT] Rematerialise a single-use global byte load as a memory
       operand: `ld hl,sym; <op> (hl)` — no slot store+reload. */
    {
        const Op *br = byte_remat_of(f, m);
        if (br) {
            char s[SYMREF_BUFSZ]; byte_remat_symstr(s, sizeof s, br);
            emit(out, "ld\thl,%s", s);
            emit(out, "%s(hl)", prefix);
            hl_about_to_change(-1);
            return;
        }
    }
    /* A rematerialised constant has no slot: its low byte is the operand. */
    if (g_hc.remat_def && m >= 0 && m < f->n_vregs) {
        const Op *rd = g_hc.remat_def[m];
        if (rd && rd->kind == IR_LD_IMM) {
            emit(out, "%s%u", prefix, (unsigned)((uint64_t)rd->imm & 0xff));
            return;
        }
    }
    ss_note_reload(f, m);
    require_slot(f, m);
    if (fp_active(f)) {
        int ix = slot_ix_off(f, m);
        if (fp_offset_fits(ix)) {
            emit(out, "%s(%s%+d)", prefix, frame_reg(), ix);
            return;
        }
    }
    /* sp-mode: route through emit_byte_slot_addr so an HL that ALREADY holds a
       slot address is reused (exact hit is free, a near slot costs an inc/dec)
       and the address stays advertised for the next same-slot access. The
       hand-rolled `ld hl,off; add hl,sp` would always recompute and then
       throw the address away via hl_about_to_change(-1), so three accesses
       to one slot would emit three copies of it. Worst on gbz80/808x,
       which have no (ix+d) and reach every slot through HL.
       A live address belief implies no pending spill (store_a_byte leans on the
       same invariant), so only resolve when there is none — pending_spill_resolve
       itself clobbers HL and would drop the address we are about to reuse. */
    /* Rabbit 6000 reads the slot as the ALU operand directly — `xor a,(sp+n)`
       (49 d9 nn) instead of computing the address in HL and going through
       `(hl)`. Only the 6000 has it; r3k/r4k/r5k reject the encoding. The
       operand form REQUIRES the explicit accumulator (`xor a,(sp+4)` assembles,
       `xor (sp+4)` does not), so normalise the prefix, which is spelled with
       the `a,` for add/adc and without it for the rest. */
    if (IS_R6K() && !fp_active(f) && alu_mem_prefix_ok(prefix)) {
        int off = slot_sp_off(f, m);
        if (off >= 0 && off <= 255) {
            char mn[8];
            size_t n = 0;
            while (n < sizeof mn - 1 && prefix[n] && prefix[n] != '\t') {
                mn[n] = prefix[n]; n++;
            }
            mn[n] = 0;
            emit(out, "%s\ta,(sp+%d)", mn, off);
            return;
        }
    }
    if (L.cur_hl_addr_off < 0) pending_spill_resolve();
    emit_byte_slot_addr(out, f, m);
    emit(out, "%s(hl)", prefix);
}

/* Commit a width-1 result sitting in A. When the op is the condition of
   an immediately-following BR_ZERO/COND (cur_branch_test_kind set, dst
   dead) the test is fused onto the flags A already carries — the
   producing ALU op set Z (pass want_flags=0); a bare load/copy did not
   (want_flags=1 → `or a`). Otherwise A is cached on a dead/reg dst or
   spilled to the byte slot. */
static int finalize_byte_result(FILE *out, Func *f, const Op *op,
                                int want_flags)
{
    if (g_hc.branch_test_kind != 0) {
        if (want_flags) emit(out, "or\ta");
        const char *cc = (g_hc.branch_test_kind == IR_BR_ZERO) ? "z" : "nz";
        emit(out, "jp\t%s,L_f%d_bb_%d",
             cc, L.func_emit_idx, L.la.cur_branch_test_label);
        L.la.cur_skip_next_op = 1;
        invalidate_a_cache();
        return 0;
    }
    commit_a_byte(out, f, op->dst);
    return 0;
}

/* [shl-add-pair] `t = x << n; r = t + x` and `r = t - x` on longs (the 2^a+1 and
   2^a-1 constant multiplies, and any C of that shape). The shift saves x on the
   stack (push de; push hl, 2 bytes) and the add or subtract pops it back, where
   reloading x from its slot costs 14 bytes for an add and 27 for a subtract.
   The pair is decided when the shift is lowered, by looking at the next op, and
   the add or subtract must follow immediately: if it does not take the saved
   words the stack is wrong, so that is a hard error. */
static const Op *sap_pair;
static int       sap_adj, sap_t;

static const Op *shl_addsub_pair(const Func *f, const Op *op)
{
    if (opt_disabled("shl-add-pair")) return NULL;
    if (IS_808x() || IS_GBZ80()) return NULL;
    if (!cur_bb || cur_op_idx < 0 || cur_op_idx + 1 >= cur_bb->n_ops) return NULL;
    if (&cur_bb->ops[cur_op_idx] != op) return NULL;
    const Op *nx = &cur_bb->ops[cur_op_idx + 1];
    if (nx->kind != IR_ADD && nx->kind != IR_SUB) return NULL;
    int x = op->src[0], t = op->dst;
    if (x < 0 || t < 0 || x == t || nx->dst < 0 || nx->src[0] < 0 || nx->src[1] < 0)
        return NULL;
    if (f->vregs[x].width != 4 || f->vregs[t].width != 4
        || f->vregs[nx->dst].width != 4)
        return NULL;
    if (!vreg_kind_is_integer(f, t) || !vreg_kind_is_integer(f, nx->dst))
        return NULL;
    int ok = (nx->src[0] == t && nx->src[1] == x)
          || (nx->kind == IR_ADD && nx->src[0] == x && nx->src[1] == t);
    if (!ok) return NULL;
    if (find_unique_use(f, t) != nx) return NULL;
    if (cur_bb->live_out && ir_bitset_get((const BitSet *)cur_bb->live_out, t))
        return NULL;
    if (vreg_is_pr_stack(f, t)
        || (f->vregs[t].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE)))
        return NULL;
    return nx;
}

/* The add or subtract half: DEHL = t, x's two words on the stack. */
static int sap_tail(FILE *out, Func *f, const Op *op)
{
    if (sap_pair != op || L.cur_sp_adjust != sap_adj || !dehl_has(sap_t)) {
        ir_lower_loc();
        fprintf(stderr, "ir_lower: shl-add-pair lost its saved operand\n");
        ir_lower_src();
        exit(1);
    }
    sap_pair = NULL;
    if (op->kind == IR_ADD) {
        emit_sp(out, -2, "pop\tbc");           /* BC = x.LOW */
        emit(out, "add\thl,bc");
        emit_ex_de_hl(out);                    /* DE = LOW result, HL = t.HIGH */
        emit_sp(out, -2, "pop\tbc");           /* BC = x.HIGH */
        emit(out, "adc\thl,bc");
    } else {
        emit_sp(out, -2, "pop\tbc");
        emit(out, "or\ta");                    /* clear carry */
        emit(out, "sbc\thl,bc");
        emit_ex_de_hl(out);
        emit_sp(out, -2, "pop\tbc");
        emit(out, "sbc\thl,bc");
    }
    emit_ex_de_hl(out);                        /* DEHL = result */
    invalidate_hl_bc();
    invalidate_de_cache();
    store_dehl_finalize(out, f, op->dst);
    return 0;
}

/* [shl-copy-de] `t = x << n; r = t + x` and `r = t - x` on words (the 2^a+1
   and 2^a-1 constant multiplies). x is still needed by the add, so without this
   the shift spills it to its slot and the add reloads it; a copy in DE costs two
   bytes. Only where nothing lives in DE and the add is the very next op. */
static int shl_word_copy_de_ok(const Func *f, const Op *op)
{
    if (opt_disabled("shl-copy-de")) return 0;
    /* Only where a slot word costs a synthesised pair of byte accesses; the
       8085, Rabbit and kc160 have a native word slot access. So does the ez80
       through IX, but in sp mode it has to form the address first
       (`ld hl,n; add hl,sp; ld de,(hl)`), which is dearer than the copy. */
    if (IS_8085() || IS_RABBIT() || IS_KC160()) return 0;
    if (IS_EZ80() && (fp_active(f) || opt_disabled("ez80-shl-copy-de"))) return 0;
    if (!cur_bb || cur_op_idx < 0 || cur_op_idx + 1 >= cur_bb->n_ops) return 0;
    if (&cur_bb->ops[cur_op_idx] != op) return 0;
    const Op *nx = &cur_bb->ops[cur_op_idx + 1];
    if (nx->kind != IR_ADD && nx->kind != IR_SUB) return 0;
    int x = op->src[0], t = op->dst;
    if (x < 0 || t < 0 || x == t || nx->dst < 0 || nx->src[0] < 0 || nx->src[1] < 0)
        return 0;
    if (f->vregs[x].width != 2 || f->vregs[t].width != 2
        || f->vregs[nx->dst].width != 2)
        return 0;
    int ok = (nx->src[0] == t && nx->src[1] == x)
          || (nx->kind == IR_ADD && nx->src[0] == x && nx->src[1] == t);
    if (!ok) return 0;
    if (find_unique_use(f, t) != nx) return 0;
    if (cur_bb->live_out && ir_bitset_get((const BitSet *)cur_bb->live_out, t))
        return 0;
    if (vreg_is_pr_stack(f, t) || vreg_is_pr_de(f, t) || vreg_is_pr_de(f, x)
        || (f->vregs[t].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE)))
        return 0;
    /* No test of the DEHL cache: it is only a belief (invalidate_de_cache
       drops it before the copy), and it is what lazy spill changes between
       the passes. A store pass 1 keeps can clobber DE; pass 2 drops it, so
       DEHL still holds a long there. Refusing then would make the add reload
       x from the slot whose store pass 1 found dead. */
    if (L.cur_de_byte_home_vreg >= 0 || bc_has(x))
        return 0;
    if (ir_home_at(f, x) != IR_PR_SPILL && ir_home_at(f, x) != IR_PR_STACK)
        return 0;                                   /* x reads from its own home */
    /* A vreg homed in DE must not be live over the shift and the add. */
    int g = bc_op_global_index(f, cur_bb, cur_op_idx);
    if (g < 0) return 0;
    for (int i = 0; i < f->n_vregs; i++) {
        if (ir_home_assigned(f, i) != IR_PR_DE) continue;
        const LiveRange *lr = ir_live_range(f, i);
        if (!lr || lr->start < 0 || (lr->start <= g + 1 && lr->end >= g))
            return 0;
    }
    return 1;
}

/* dst = (src << 1) ^ (bit shifted out ? K : 0): shift first, then skip the xor on no carry.
   A byte lives in A, a word in HL, a long in DE:HL; the xor goes through A one byte at a time
   (a zero byte of K costs nothing). */
static void cxor_bytes(FILE *out, uint32_t k, const char **regs, int n)
{
    for (int i = 0; i < n; i++) {
        uint8_t b = (uint8_t)(k >> (8 * i));
        if (!b) continue;
        emit(out, "ld\ta,%s", regs[i]);
        emit(out, "xor\t%u", (unsigned)b);
        emit(out, "ld\t%s,a", regs[i]);
    }
}

static void cx_shift1(FILE *out, int w, int right);

/* ---- ops on the value held in DE:HL across a loop (see struct DhState) ---- */
static void dh_clobbered(void)
{
    invalidate_hl_cache();
    invalidate_de_cache();
    invalidate_bc_cache();
    invalidate_a_cache();
}

/* `v <<= k` on the region value: add hl,hl / rl e / rl d per bit. */
static int dh_tmp = -1;     /* a shifted temp the next bit-op reads as the home */

static int dh_shl(FILE *out, const Op *op)
{
    if (!dh.active || dh.home < 0 || op->src[0] != dh.home || op->src[1] != -1)
        return 0;
    if (op->dst != dh.home && !(op->dst >= 0 && dh_tmp < 0)) return 0;
    dh_tmp = op->dst == dh.home ? -1 : op->dst;
    int count = (int)op->imm & 0x1f;
    for (int k = 0; k < count; k++) {
        if (op->kind == IR_SHR) {
            emit(out, "srl\td");
            emit(out, "rr\te");
            emit(out, "rr\th");
            emit(out, "rr\tl");
        } else {
            cx_shift1(out, 4, 0);                 /* add hl,hl; rl e; rl d - or rl de on the 8085 */
        }
    }
    dh_clobbered();
    return 1;
}

/* `v OP= K` in place on the region value, byte-wise through A (bytes l,h,e,d), and
   the single-byte mask test `v & K` that feeds a branch. */
static int dh_bitop(FILE *out, const Op *op)
{
    static const char *regs[4] = { "l", "h", "e", "d" };
    if (!dh.active || dh.home < 0) return 0;
    if ((op->src[0] != dh.home && op->src[0] != dh_tmp) || op->src[1] != -1 || op->imm_sym) return 0;
    if (op->src[0] == dh_tmp && dh_tmp >= 0) dh_tmp = -1;
    uint32_t kk = (uint32_t)op->imm;
    uint8_t b[4] = { (uint8_t)kk, (uint8_t)(kk >> 8), (uint8_t)(kk >> 16), (uint8_t)(kk >> 24) };
    if (op->dst == dh.home && (op->kind == IR_AND || op->kind == IR_OR || op->kind == IR_XOR)) {
        const char *mn = op->kind == IR_AND ? "and" : op->kind == IR_OR ? "or" : "xor";
        uint8_t identity = op->kind == IR_AND ? 0xff : 0x00;
        for (int i = 0; i < 4; i++) {
            if (op->kind == IR_AND && b[i] == 0) { emit(out, "ld\t%s,0", regs[i]); continue; }
            if (b[i] == identity) continue;
            emit(out, "ld\ta,%s", regs[i]);
            emit(out, "%s\t%u", mn, (unsigned)b[i]);
            emit(out, "ld\t%s,a", regs[i]);
        }
        dh_clobbered();
        return 1;
    }
    if (op->kind == IR_AND && g_hc.branch_test_kind != 0) {
        int nz = -1, nzc = 0;
        for (int i = 0; i < 4; i++) if (b[i]) { nz = i; nzc++; }
        if (nzc != 1) return 0;                       /* dh_select only admits one byte */
        int bidx = single_bit_index((unsigned)b[nz]);
        if (bidx >= 0 && CPU_HAS_CB_SHIFTS()) {
            emit(out, "bit\t%d,%s", bidx, regs[nz]);
        } else {
            emit(out, "ld\ta,%s", regs[nz]);
            emit(out, "and\t%u", (unsigned)b[nz]);
            invalidate_a_cache();
        }
        emit(out, "jp\t%s,L_f%d_bb_%d", g_hc.branch_test_kind == IR_BR_ZERO ? "z" : "nz",
             L.func_emit_idx, L.la.cur_branch_test_label);
        L.la.cur_skip_next_op = 1;
        return 1;
    }
    return 0;
}

/* In the DE:HL region: `v = (v << 1) ^ (carry ? K : 0)` in place. */
/* One shift of the value in A (byte), HL (word) or DE:HL (long), leaving the bit it moves out in
   carry. Left: add a,a / add hl,hl / rl e; rl d. Right (logical): srl / rr. The CPUs with no CB
   prefix go through A (`or a` first, so the rotate-right is a logical shift). */
static void cx_shift1(FILE *out, int w, int right)
{
    int cb = CPU_HAS_CB_SHIFTS();
    if (w == 1) {
        if (!right) { emit(out, "add\ta,a"); return; }
        if (cb) emit(out, "srl\ta");
        else { emit(out, "or\ta"); emit(out, "rra"); }
        return;
    }
    if (!right) {
        emit(out, "add\thl,hl");
        if (w == 2) return;
        if (IS_8085() && !opt_disabled("rdel-shift")) { emit(out, "rl\tde"); return; }   /* RDEL */
        if (cb) { emit(out, "rl\te"); emit(out, "rl\td"); }
        else { emit(out, "ld\ta,e"); emit(out, "rla"); emit(out, "ld\te,a");
               emit(out, "ld\ta,d"); emit(out, "rla"); emit(out, "ld\td,a"); }
        return;
    }
    if (w == 4) {
        if (cb) { emit(out, "srl\td"); emit(out, "rr\te"); }
        else { emit(out, "ld\ta,d"); emit(out, "or\ta"); emit(out, "rra"); emit(out, "ld\td,a");
               emit(out, "ld\ta,e"); emit(out, "rra"); emit(out, "ld\te,a"); }
        if (cb) { emit(out, "rr\th"); emit(out, "rr\tl"); }
        else { emit(out, "ld\ta,h"); emit(out, "rra"); emit(out, "ld\th,a");
               emit(out, "ld\ta,l"); emit(out, "rra"); emit(out, "ld\tl,a"); }
        return;
    }
    if (cb) { emit(out, "srl\th"); emit(out, "rr\tl"); }
    else { emit(out, "ld\ta,h"); emit(out, "or\ta"); emit(out, "rra"); emit(out, "ld\th,a");
           emit(out, "ld\ta,l"); emit(out, "rra"); emit(out, "ld\tl,a"); }
}

/* In the DE:HL region: `v = (v shifted) ^ (carry ? K : 0)` in place. */
static int dh_shl_cxor(FILE *out, const Op *op, int n)
{
    static const char *regs[4] = { "l", "h", "e", "d" };
    if (!dh.active || dh.home < 0 || op->src[0] != dh.home || op->dst != dh.home) return 0;
    uint32_t k = (uint32_t)op->imm;
    cx_shift1(out, 4, (op->imm & IR_CX_RIGHT) != 0);
    if (k) {
        emit(out, "jr\tnc,L_f%d_cx_%d", L.func_emit_idx, n);
        cxor_bytes(out, k, regs, 4);
        fprintf(out, "L_f%d_cx_%d:\n", L.func_emit_idx, n);
    }
    dh_clobbered();
    return 1;
}

/* The BC -> HL region's value is in HL: shift it there, then xor through A. */
static int hw_shl_cxor(FILE *out, const Op *op, int n)
{
    static const char *regs[2] = { "l", "h" };
    if (!hw.active || hw.home < 0 || op->src[0] != hw.home || op->dst != hw.home) return 0;
    uint32_t k = (uint32_t)op->imm;
    cx_shift1(out, 2, (op->imm & IR_CX_RIGHT) != 0);
    if (k & 0xffff) {
        emit(out, "jr\tnc,L_f%d_cx_%d", L.func_emit_idx, n);
        cxor_bytes(out, k, regs, 2);
        fprintf(out, "L_f%d_cx_%d:\n", L.func_emit_idx, n);
    }
    invalidate_hl_cache();
    invalidate_a_cache();
    return 1;
}

/* dst is redefined: whatever register pair was believed to hold its old value no longer does. */
static void cx_kill_dst(const Op *op)
{
    if (op->dst < 0) return;
    if (hl_has(op->dst)) invalidate_hl_cache();
    if (de_has(op->dst)) invalidate_de_cache();
    if (bc_has(op->dst)) invalidate_bc_cache();
}

static int gen_shl_cxor(FILE *out, Func *f, const Op *op)
{
    static const char *wregs[4] = { "l", "h", "e", "d" };
    int w = f->vregs[op->dst].width;
    int right = (op->imm & IR_CX_RIGHT) != 0;
    uint32_t k = (uint32_t)op->imm;
    int n = L.cmp_label_counter++;
    if (dh_shl_cxor(out, op, n)) return 0;
    if (hw_shl_cxor(out, op, n)) return 0;
    /* A word held in BC shifts there: `sla c; rl b` is 16 T against the 27 T of
       a round trip through HL, and the xor goes through A into C and B. */
    if (w == 2 && op->dst == op->src[0] && g_hc.branch_test_kind == 0
        && CPU_HAS_CB_SHIFTS() && bc_word_home_ok(f, op->dst)
        && !opt_disabled("shl-cxor-bc")) {
        static const char *bregs[2] = { "c", "b" };
        if (right) { emit(out, "srl\tb"); emit(out, "rr\tc"); }
        else       { emit(out, "sla\tc"); emit(out, "rl\tb"); }
        if (k & 0xffff) {
            emit(out, "jr\tnc,L_f%d_cx_%d", L.func_emit_idx, n);
            cxor_bytes(out, k, bregs, 2);
            fprintf(out, "L_f%d_cx_%d:\n", L.func_emit_idx, n);
        }
        invalidate_a_cache();
        hl_about_to_change(-1);
        cache_bc(op->dst);
        return 0;
    }
    if (w == 1) {
        /* The value is resident in a byte home: shift it there, then xor through A. */
        if (op->dst == op->src[0] && g_hc.branch_test_kind == 0
            && byte_home_holds(op->dst) && byte_home_phys(f, op->dst) != IR_PR_NONE) {
            PhysReg pr = byte_home_phys(f, op->dst);
            const char *r = byte_home_reg(pr);
            if (CPU_HAS_CB_SHIFTS()) {
                emit(out, "%s\t%s", right ? "srl" : "sla", r);
                if (k & 0xff) {
                    emit(out, "jr\tnc,L_f%d_cx_%d", L.func_emit_idx, n);
                    emit(out, "ld\ta,%s", r);
                    emit(out, "xor\t%u", (unsigned)(k & 0xff));
                    emit(out, "ld\t%s,a", r);
                    fprintf(out, "L_f%d_cx_%d:\n", L.func_emit_idx, n);
                }
            } else {
                emit(out, "ld\ta,%s", r);
                cx_shift1(out, 1, right);
                if (k & 0xff) {
                    emit(out, "jr\tnc,L_f%d_cx_%d", L.func_emit_idx, n);
                    emit(out, "xor\t%u", (unsigned)(k & 0xff));
                    fprintf(out, "L_f%d_cx_%d:\n", L.func_emit_idx, n);
                }
                emit(out, "ld\t%s,a", r);
            }
            byte_home_bc_written(pr);
            if (byte_home_slotbacked(pr)) L.cur_de_byte_home_dirty = 1;
            invalidate_a_cache();
            cx_kill_dst(op);
            return 0;
        }
        load_byte_to_a(out, f, op->src[0]);
        cx_shift1(out, 1, right);
        if (k & 0xff) {
            emit(out, "jr\tnc,L_f%d_cx_%d", L.func_emit_idx, n);
            emit(out, "xor\t%u", (unsigned)(k & 0xff));
            fprintf(out, "L_f%d_cx_%d:\n", L.func_emit_idx, n);
        }
        cx_kill_dst(op);
        return finalize_byte_result(out, f, op, 0);
    }
    if (w == 2) {
        load_to_hl(out, f, op->src[0]);
        cx_shift1(out, 2, right);
        if (k & 0xffff) {
            emit(out, "jr\tnc,L_f%d_cx_%d", L.func_emit_idx, n);
            cxor_bytes(out, k, wregs, 2);
            fprintf(out, "L_f%d_cx_%d:\n", L.func_emit_idx, n);
        }
        invalidate_a_cache();
        cx_kill_dst(op);
        commit_hl_result(out, f, op->dst);
        return 0;
    }
    /* A long that sits at the top of the stack and is rewritten in place: pop it, and push the
       result back, instead of a peek (pop, pop, push, push) followed by a discard-and-store. */
    int tos = 0;
    if (op->dst == op->src[0] && !opt_disabled("shl-cxor-tos")) {
        g_dehl_tos_nopush = 1;
        g_dehl_tos_popped = 0;
    }
    load_to_dehl(out, f, op->src[0]);
    g_dehl_tos_nopush = 0;
    tos = g_dehl_tos_popped;
    g_dehl_tos_popped = 0;
    cx_shift1(out, 4, right);
    if (k) {
        emit(out, "jr\tnc,L_f%d_cx_%d", L.func_emit_idx, n);
        cxor_bytes(out, k, wregs, 4);
        fprintf(out, "L_f%d_cx_%d:\n", L.func_emit_idx, n);
    }
    invalidate_a_cache();
    if (tos) {
        emit(out, "push\tde");
        emit(out, "push\thl");
        emit(out, "ld\tbc,hl");        /* BC = low half (the DEHL contract) */
        ss_note_store(f, op->dst);
        invalidate_hl_cache();
        cache_dehl(op->dst);
        L.rs.dehl_stale = 0;            /* the slot was written */
        return 0;
    }
    store_dehl_finalize(out, f, op->dst);
    return 0;
}

static int gen_shl(FILE *out, Func *f, const Op *op)
{
    sap_pair = NULL;
    int skip_byte = L.la.cur_skip_shl_byte;
    L.la.cur_skip_shl_byte = 0;
    if (dh_shl(out, op)) return 0;
    if (L.la.cur_skip_shl_bc) {
        L.la.cur_skip_shl_bc = 0;
        return 0;                   /* the fused `sla c; rl b` did this shift */
    }
    if (L.la.cur_hibyte_shl && op->dst + 1 == L.la.cur_hibyte_shl) {
        return 0;                   /* the shift of a high-byte merge: the XOR does it */
    }
    /* `x ^= (unsigned)b << 8` (or `|=`) into a word held in BC: the shifted
       byte only has a high half, so the update is one byte op on B. The shift
       emits nothing and the update, the very next op, is consumed here; HL and
       DE are not touched, which keeps a loop around it clear of both. */
    if (op->dst >= 0 && f->vregs[op->dst].width == 2 && op->src[1] == -1
        && (op->imm & 0x1f) == 8 && cur_bb && cur_op_idx + 1 < cur_bb->n_ops
        && !opt_disabled("bc-hibyte")) {
        const Op *nx = &cur_bb->ops[cur_op_idx + 1];
        if ((nx->kind == IR_XOR || nx->kind == IR_OR)
            && nx->src[1] == op->dst && nx->src[0] == nx->dst
            && nx->src[0] != op->dst && f->vregs[nx->dst].width == 2
            && find_unique_use(f, op->dst) == nx
            && bc_word_home_ok(f, nx->dst)) {
            load_byte_to_a(out, f, op->src[0]);              /* A = low byte of the source */
            emit(out, "%s\tb", nx->kind == IR_XOR ? "xor" : "or");
            emit(out, "ld\tb,a");
            invalidate_a_cache();
            if (hl_has(nx->dst)) invalidate_hl_cache();
            if (de_has(nx->dst)) invalidate_de_cache();
            cache_bc(nx->dst);
            L.la.cur_skip_next_op = 1;
            return 0;
        }
    }
    if (op->dst >= 0 && f->vregs[op->dst].width == 4 && long_zx_of(f, op->dst)
        && fold_producer_skip(f, op))
        return 0;
    /* General DE-home indexed deref: when this const-shift's ONLY use is an
       ADD that try_de_home_indexed_add rematerializes from BC (`add hl,bc`),
       its result is dead — skip the whole op (compute + store). */
    if (g_hc.de_home >= 0 && op->dst >= 0 && op->src[1] < 0
        && f->vregs[op->dst].width == 2) {
        const Op *use = find_unique_use(f, op->dst);
        if (use && use->kind == IR_ADD && de_home_indexed_add_ok(f, use))
            return 0;
    }
    if (op->dst >= 0 && f->vregs[op->dst].width == 1) {
        /* Byte shift+test fuse already did `home<<=1` via `sla <home>`: the
           shifted value is in the home register. In-place SHL → nothing to
           emit (home holds it); fresh-temp SHL → republish the home reg to
           A and advertise it as the temp for the next op. */
        if (skip_byte) {
            if (op->dst != op->src[0]) {
                PhysReg pr = byte_home_phys(f, op->src[0]);
                if (pr != IR_PR_NONE) {
                    emit(out, "ld\ta,%s", byte_home_reg(pr));
                    cache_a(op->dst);
                }
            }
            return 0;
        }
        /* Variable-count byte <<. The imm path below uses op->imm as
           the count (0 here) and would emit <<0. Count in B or E, value in
           A, `add a,a` loop — same portable body as const, no djnz. */
        if (op->src[1] >= 0) {
            int n = L.cmp_label_counter++;
            int stage_value = !IS_808x() && !IS_Z80N() && !IS_RABBIT();
            int byte_home = L.cur_byte_home_vreg;
            int de_home = L.cur_de_byte_home_vreg;
            int e_home = de_home >= 0
                      && byte_home_phys(f, de_home) == IR_PR_E;
            int use_e = stage_value && L.rs.bc >= 0 && L.rs.de < 0 && !e_home;
            int bc_live = (L.rs.bc >= 0) || func_has_bc_byte_home(f);
            int source_b_home = !use_e && byte_home == op->src[0]
                             && byte_home >= 0
                             && byte_home_phys(f, byte_home) == IR_PR_B;
            int save_a = source_b_home
                      || (a_has(op->src[0])
                          && !(hl_has(op->src[1]) || bc_has(op->src[1])
                               || de_has(op->src[1])));
            const char *counter = use_e ? "e" : "b";
            if (stage_value) {
                if (!use_e && byte_home >= 0
                    && byte_home_phys(f, byte_home) == IR_PR_B)
                    bc_live = 1;   /* B is also a persistent byte home */
                if (!use_e && bc_live) emit_sp(out, 2, "push\tbc");
                if (save_a) {
                    load_byte_to_a(out, f, op->src[0]);
                    emit_sp(out, 2, "push\taf");
                }
                if (!hl_has(op->src[1]))
                    load_to_hl(out, f, op->src[1]);
                else
                    ss_note_cache_read(f, op->src[1]);
                emit(out, "ld\t%s,l", counter);
                if (save_a) emit_sp(out, -2, "pop\taf");
                else         load_byte_to_a(out, f, op->src[0]);
                cache_a(op->src[0]);
            } else {
                if (!hl_has(op->src[1]))
                    load_to_hl(out, f, op->src[1]);
                else
                    ss_note_cache_read(f, op->src[1]);
                if (bc_live) emit_sp(out, 2, "push\tbc");
                emit(out, "ld\tb,l");
                load_byte_to_a(out, f, op->src[0]);
            }
            if (c_opt_code_size) {
                /* Test at the bottom: counter+1 into the decrement runs the body
                   `counter` times, and zero runs it not at all. Smallest, but it
                   pays a taken jump on entry. */
                emit(out, "inc\t%s", counter);
                emit(out, "jp\tL_f%d_bshl_test_%d", L.func_emit_idx, n);
                fprintf(out, "L_f%d_bshl_loop_%d:\n", L.func_emit_idx, n);
                emit(out, "add\ta,a");
                fprintf(out, "L_f%d_bshl_test_%d:\n", L.func_emit_idx, n);
                if (!use_e && shift_djnz_ok()) {
                    emit(out, "djnz\tL_f%d_bshl_loop_%d", L.func_emit_idx, n);
                } else {
                    emit(out, "dec\t%s", counter);
                    emit(out, "jr\tnz,L_f%d_bshl_loop_%d", L.func_emit_idx, n);
                }
            } else {
                emit(out, "inc\t%s", counter);
                emit(out, "dec\t%s", counter);
                emit(out, "jr\tz,L_f%d_bshl_end_%d", L.func_emit_idx, n);
                fprintf(out, "L_f%d_bshl_loop_%d:\n", L.func_emit_idx, n);
                emit(out, "add\ta,a");
                if (!use_e && shift_djnz_ok()) {
                    emit(out, "djnz\tL_f%d_bshl_loop_%d", L.func_emit_idx, n);
                } else {
                    emit(out, "dec\t%s", counter);
                    emit(out, "jr\tnz,L_f%d_bshl_loop_%d", L.func_emit_idx, n);
                }
                fprintf(out, "L_f%d_bshl_end_%d:\n", L.func_emit_idx, n);
            }
            if (!use_e) {
                if (bc_live) emit_sp(out, -2, "pop\tbc");
                else         invalidate_bc_cache();
            }
            return finalize_byte_result(out, f, op, 0);
        }
        /* Byte << const, in A (ir_opt_narrow_byte only narrows the
           imm-count form). `add a,a` per bit — CPU-portable (no CB
           shift needed on 8080/8085/gbz80). */
        int count = (int)op->imm & 7;
        /* `home <<= 1` on the resident home → `sla e` (1 op). CB-gated. */
        if (count == 1 && try_inplace_home_unop(out, f, op, "sla", 1))
            return 0;
        if ((int)(op->imm & 0xff) >= 8) {  /* all data shifted out */
            emit(out, "xor\ta");
            return finalize_byte_result(out, f, op, 0);
        }
        load_byte_to_a(out, f, op->src[0]);
        cache_a(op->src[0]);
        for (int k = 0; k < count; k++) emit(out, "add\ta,a");
        return finalize_byte_result(out, f, op, count == 0);
    }
    if (op->dst >= 0 && f->vregs[op->dst].width == 4) {
        if (op->src[1] >= 0) {
            /* Variable-count long shift → l_lsl_dehl helper (DEHL = value,
               A = count, result in DEHL; helper is IX-clean). Stage count
               into HL, copy low byte to A, then load value into DEHL. Mark
               A live first so load_to_dehl's gbz80 byte-walk uses the
               A-preserving `ld r,(hl); inc hl` (not `ld a,(hl+)`, which
               would clobber the count); inert on z80. Drop the A cache
               after (helper clobbers A). */
            if (!hl_has(op->src[1]))
                load_to_hl(out, f, op->src[1]);
            else
                ss_note_cache_read(f, op->src[1]);
            emit(out, "ld\ta,l");
            cache_a(op->src[1]);
            load_to_dehl(out, f, op->src[0]);
            emit(out, "call\tl_lsl_dehl");
            invalidate_a_cache();
            invalidate_hl_bc();
            store_dehl_finalize(out, f, op->dst);
            return 0;
        }
        int count = (int)op->imm & 0x1f;
        /* In-place long << 1 on a stack slot. Walks the 4 bytes
           via `sla (hl); rl (hl); rl (hl); rl (hl)` from LSB up,
           skipping the DEHL roundtrip. Smaller than 4 × `sla
           (ix+d)`; works in FP mode (sp still valid). CB-gated: the
           808x parts fall through to gen_808x_long_const_shift below,
           as the >> lowering already does. Also gated on !dehl_has:
           this shifts the slot in memory, so the slot has to be the
           live copy. With src cached in DEHL the slot is stale and
           the shift lands on whatever the frame reserved. */
        if (CPU_HAS_CB_SHIFTS()
            && count == 1
            && op->dst == op->src[0]
            && !L.la.cur_dst_dead
            && !vreg_in_pr_bc(f, op->dst)
            && !dehl_has(op->src[0])
            && vreg_is_spilled(f, op->dst)) {
            int off = slot_sp_off(f, op->dst);
            if (off == 0 && !opt_disabled("long-shl-tos")) {
                /* The slot is the top of the stack: pop it into HL/DE, shift
                   through the pair and push it back — 9 bytes and about 70 T
                   against the 15 B and 100 T byte walk below. */
                emit_sp(out, -2, "pop\thl");
                emit_sp(out, -2, "pop\tde");
                emit(out, "add\thl,hl");
                emit(out, "rl\te");
                emit(out, "rl\td");
                emit_sp(out, 2, "push\tde");
                emit_sp(out, 2, "push\thl");
                if (!opt_disabled("long-shl-tos-cache")) {
                    /* DE:HL still hold the result: claim the long cache (BC =
                       low half is its contract) so a test of one byte reads the
                       register, not the stack slot. */
                    emit(out, "ld\tbc,hl");
                    invalidate_hl_cache();
                    cache_dehl(op->dst);
                    L.rs.dehl_stale = 0;   /* push hl/de wrote the slot */
                    return 0;
                }
                invalidate_hl_bc();
                invalidate_de_cache();
                return 0;
            }
            emit(out, "ld\thl,%d", off);
            emit(out, "add\thl,sp");        /* HL = &slot[0] (LSB) */
            ss_note_reload(f, op->dst);
            emit(out, "sla\t(hl)");          /* byte0: low bit=0, hi→C */
            emit(out, "inc\thl");
            emit(out, "rl\t(hl)");           /* byte1: C in low, hi→C */
            emit(out, "inc\thl");
            emit(out, "rl\t(hl)");           /* byte2 */
            emit(out, "inc\thl");
            emit(out, "rl\t(hl)");           /* byte3 */
            invalidate_hl_bc();
            return 0;
        }
        if (count == 0) {
            load_to_dehl(out, f, op->src[0]);
            store_dehl_finalize(out, f, op->dst);
            return 0;
        }
        if (count >= 32) {
            emit(out, "ld\thl,0");
            emit(out, "ld\tde,0");
            store_dehl_finalize(out, f, op->dst);
            return 0;
        }
        /* 8080/8085: no CB shifts — byte-boundary split (whole-byte moves
           inline, only count%8 bits via l_lsl_dehl). */
        if (IS_808x()) {
            gen_808x_long_const_shift(out, f, op, count, 0);
            return 0;
        }
        {
            const Op *pr = (op->dst != op->src[0]) ? shl_addsub_pair(f, op) : NULL;
            if (pr) {
                load_to_dehl(out, f, op->src[0]);
                emit_sp(out, 2, "push\tde");       /* x.HIGH */
                emit_sp(out, 2, "push\thl");       /* x.LOW */
                sap_pair = pr;
                sap_t = op->dst;
                sap_adj = L.cur_sp_adjust;
            }
        }
        int byte_shift = count / 8;
        int bit_shift  = count % 8;
        /* Partial-load fastpath: for byte_shift ≥ 1 the high bytes
           of the source are discarded. Skip them at load time and
           write the surviving source bytes directly into their
           final target positions. Only fires on a slot read — if
           DEHL is already cached we keep the existing 2-inst cache
           hit + strength-reduced byte shuffle path. */
        if (byte_shift >= 1 && !dehl_has(op->src[0])) {
            partial_load_long_shl(out, f, op->src[0], byte_shift);
            /* DEHL no longer reflects src[0] as a whole; clear the
               caches so a subsequent op can't mistake the shifted
               bytes for the original source. */
            invalidate_hl_cache();
            goto shl_long_bit_shift;
        }
        load_to_dehl(out, f, op->src[0]);
        /* Byte shift left, strength-reduced to a fixed 4-inst sequence
           targeting the final byte positions directly. Layout:
           D=byte3 E=byte2 H=byte1 L=byte0; each byte moves up by
           `byte_shift`, the lowest `byte_shift` bytes become zero. */
        switch (byte_shift) {
        case 0: break;
        case 1:
            emit(out, "ld\td,e");
            emit(out, "ld\te,h");
            emit(out, "ld\th,l");
            emit(out, "ld\tl,0");
            break;
        case 2: /* D=H E=L H=0 L=0; chain the zero through r,r */
            emit_hl_to_de(out);
            emit(out, "ld\th,0");
            emit(out, "ld\tl,h");
            break;
        case 3: /* D=L E=0 H=0 L=0; chain the zeros */
            emit(out, "ld\td,l");
            emit(out, "ld\te,0");
            emit(out, "ld\th,e");
            emit(out, "ld\tl,h");
            break;
        default: break; /* count<32 ensures byte_shift∈[0,3] */
        }
    shl_long_bit_shift:
        /* Bit shift left through carry. After a partial load the low
           `byte_shift` bytes are zero, so trim the chain to bytes with
           data. For larger bit_shift, wrap the body in a djnz loop rather
           than unroll — `bit_shift * body_sz > body_sz + 4` is the exact
           size break-even (djnz adds ld b,N + djnz = 4 bytes); strict form
           never grows code. */
        {
        static const int body_sz_shl[4] = { 5, 6, 4, 2 };
        int body_sz = body_sz_shl[byte_shift];
        int use_djnz = (bit_shift * body_sz > body_sz + 4);
        int iters = use_djnz ? 1 : bit_shift;
        int loop_label = 0;
        if (use_djnz) {
            loop_label = L.cmp_label_counter++;
            emit(out, "ld\tb,%d", bit_shift);
            fprintf(out, "L_f%d_shl_loop_%d:\n",
                    L.func_emit_idx, loop_label);
        }
        for (int i = 0; i < iters; i++) {
            switch (byte_shift) {
            case 0: /* all 4 bytes have data */
                emit(out, "add\thl,hl");
                emit(out, "rl\te");
                emit(out, "rl\td");
                break;
            case 1: /* L=0; H,E,D have data */
                emit(out, "sla\th");
                emit(out, "rl\te");
                emit(out, "rl\td");
                break;
            case 2: /* L=H=0; only D,E have data */
                emit(out, "sla\te");
                emit(out, "rl\td");
                break;
            case 3: /* L=H=E=0; only D has data */
                emit(out, "sla\td");
                break;
            }
        }
        if (use_djnz) {
            emit(out, "djnz\tL_f%d_shl_loop_%d",
                 L.func_emit_idx, loop_label);
            invalidate_bc_cache();
        }
        }
        store_dehl_finalize(out, f, op->dst);
        return 0;
    }
    /* Imm count: unroll. Variable count: loop. */
    if (op->src[1] < 0) {
        int count = (int)op->imm & 0x1f;
        /* Shifts of 16+ produce zero — short-circuit before
           touching src[0]. */
        if (count >= 16) {
            if (vreg_is_pr_de(f, op->dst)) {
                emit(out, "ld\tde,0");
                cache_de(op->dst);
                return 0;
            }
            emit(out, "ld\thl,0");
            commit_hl_word(out, f, op->dst);
            return 0;
        }
        if (try_const_barrel(out, f, op, 0)) return 0;
        /* SHL >= 8 keeps only the source's low byte (into H): read that
           byte alone. Slot reads only; a register-homed source falls through
           to load_to_hl + `ld h,l`. [frame-byte-trunc] Skipped in sp mode
           where rabbit/kc160 read the word with one `ld hl,(sp+N)`. */
        if (count >= 8 && !hl_has(op->src[0])
            && !bc_has(op->src[0]) && !de_has(op->src[0])
            && !a_has(op->src[0])
            && byte_home_phys(f, op->src[0]) == IR_PR_NONE
            && idxhalf_phys(f, op->src[0]) == IR_PR_NONE
            && ((f->vreg_spill_slot && f->vreg_spill_slot[op->src[0]] >= 0)
                || (f->vregs[op->src[0]].flags & IR_VREG_PARAM_IN_PLACE))) {
            if (fp_active(f)) {
                int ix = slot_ix_off(f, op->src[0]);
                if (fp_offset_fits(ix)) {
                    ss_note_reload(f, op->src[0]);
                    emit(out, "ld\th,(%s%+d)", frame_reg(), ix);
                    emit(out, "ld\tl,0");
                    goto shl_int_bit_remainder;
                }
            } else {
                int off = slot_sp_off(f, op->src[0]);
                if (!(off >= 0 && off <= sp_rel_max(f))) {
                    ss_note_reload(f, op->src[0]);
                    emit(out, "ld\thl,%d", off);
                    emit(out, "add\thl,sp");
                    emit(out, "ld\th,(hl)");        /* H = byte 0 */
                    emit(out, "ld\tl,0");
                    goto shl_int_bit_remainder;
                }
            }
        }
        /* The high byte shifts out, so a source that is not already in a pair
           needs only its low byte, not the whole word and a dead `ld h,0`. */
        if (count >= 8 && !hl_has(op->src[0]) && !bc_has(op->src[0])
            && !de_has(op->src[0]) && !opt_disabled("shl8-byte-src")
            && !IS_RABBIT() && !IS_KC160()) {   /* native (sp+N) word loads */
            load_byte_to_a(out, f, op->src[0]);
            emit(out, "ld\th,a");
            emit(out, "ld\tl,0");
            invalidate_a_cache();
            invalidate_hl_cache();
            goto shl_int_bit_remainder;
        }
        load_to_hl(out, f, op->src[0]);  /* no-op on HL hit; records cacheread */
        if (count > 0 && shl_word_copy_de_ok(f, op)) {
            invalidate_de_cache();
            emit_hl_to_de(out);
            cache_de(op->src[0]);
        }
        /* Shifts of 8+: high byte shifts out entirely → low byte in H, 0
           in L, then extra shifts above 8 are `add hl,hl`. Saves 8 inst vs
           the straight unroll at count==8 (the `byte << 8` promote). */
        int skip = L.la.cur_skip_shl_add_hl;
        L.la.cur_skip_shl_add_hl = 0;
        if (count >= 8) {
            emit(out, "ld\th,l");
            emit(out, "ld\tl,0");
        shl_int_bit_remainder:
            for (int k = 8; k < count; k++) emit(out, "add\thl,hl");
        } else {
            for (int k = skip; k < count; k++) emit(out, "add\thl,hl");
        }
        /* PR_DE dst: wrap with ex de,hl. +4 T-states; saves the
           ~28-T spill. HL becomes junk (old DE). */
        commit_hl_result(out, f, op->dst);
        return 0;
    }
    /* z80n: variable 16-bit shift-left as a flat `bsla de,b` (8T)
       instead of the add-hl-hl;dec;jr loop (~per-bit). bsla sets no
       flags, but the result feeds a value dst, not a branch. */
    if (IS_Z80N()) {
        emit_z80n_barrel_shift(out, f, op, "bsla");
        return 0;
    }
    int n = L.cmp_label_counter++;
    load_binop_operands(out, f, op);    /* HL=src[0], DE=src[1] */
    emit(out, "ld\ta,e");               /* count into A */
    emit(out, "or\ta");
    emit(out, "jr\tz,L_f%d_shift_end_%d", L.func_emit_idx, n);
    fprintf(out, "L_f%d_shift_loop_%d:\n", L.func_emit_idx, n);
    emit(out, "add\thl,hl");
    emit(out, "dec\ta");
    emit(out, "jr\tnz,L_f%d_shift_loop_%d", L.func_emit_idx, n);
    fprintf(out, "L_f%d_shift_end_%d:\n", L.func_emit_idx, n);
    commit_hl_result(out, f, op->dst);
    return 0;
}

/* Add a small constant to HL. |off| <= 3 uses inc/dec hl (1 byte /
   6T each); larger offsets load the scratch pair (BC when DE must be
   preserved, e.g. long loads). */
static void emit_pair_add_de_clean(FILE *out, const char *pair, const char *lo,
                                   const char *hi, int k, int a_free);

/* Add `off` to HL. `use_bc` picks BC vs DE as the `ld rp,off; add hl,rp` scratch
   (a caller with a live DE value passes use_bc=1, and vice-versa). `avoid_bc`
   is stronger: keep BOTH BC and DE intact (e.g. an offset store where DE holds
   the value AND a BC-resident base/value must survive) — small offsets use an
   inc/dec chain, larger ones an A-through add (emit_pair_add_de_clean). This is
   what lets a struct-field STORE preserve a BC-homed base, so offset stores no
   longer disqualify the function from register residency. */
static void emit_hl_add_offset(FILE *out, int off, int use_bc, int avoid_bc)
{
    if (off == 0) return;
    if (off > 0 && off <= 3) {
        for (int i = 0; i < off; i++) emit(out, "inc\thl");
        return;
    }
    if (off < 0 && off >= -3) {
        for (int i = 0; i < -off; i++) emit(out, "dec\thl");
        return;
    }
    if (avoid_bc) {
        /* BC- and DE-clean: inc/dec chain (small) or A-through add (larger,
           when A is free). Never touches BC, so a BC-homed base survives. */
        emit_pair_add_de_clean(out, "hl", "l", "h", off, L.rs.a < 0);
        return;
    }
    /* 8085: `ld de,hl+n; ex de,hl` is 3 bytes and 14 T against 4 bytes and 20 T
       for `ld rr,n; add hl,rr`, and it leaves BC alone. DE is the scratch: a
       four-byte load overwrites it with the high half anyway, and the word and
       byte callers already clobber it here. LDHI's offset is an unsigned byte. */
    if (IS_8085() && off >= 4 && off <= 255 && !opt_disabled("ldhi-offset")) {
        emit(out, "ld\tde,hl+%d", off);
        emit_ex_de_hl(out);
        invalidate_de_cache();
        L.rs.dehl = -1;
        return;
    }
    emit(out, "ld\t%s,%d", use_bc ? "bc" : "de", off);
    emit(out, "add\thl,%s", use_bc ? "bc" : "de");
    /* The scratch pair just got clobbered — drop any cached value living
       there, INCLUDING a long whose halves the DEHL cache splits across
       DE (high) + BC (low), else an offset compute corrupts a
       register-resident long. */
    if (use_bc) { invalidate_bc_cache(); L.rs.dehl = -1; }
    else        invalidate_de_cache();
}

/* Add a constant `k` (any sign) to a register pair while keeping DE intact —
   for a word DE-home body, where DE holds the accumulator and BC the stepped
   base, so neither is free as `add hl,de`/`ld de,k` scratch. Two DE-clean
   forms, both leaving DE (and HL, when pair!=hl) untouched:
     - A free: `ld a,lo; add a,k.lo; ld a,hi; adc a,k.hi` — 6 bytes for ANY k.
     - else  : an inc/dec <pair> chain — |k| bytes, A-clean, any k.
   Because BOTH are DE-clean for any k, op_de_clean can treat the step/offset
   as clean regardless of magnitude (no cap). `a_free` is the caller's belief
   that A holds nothing live (rs.a < 0, or A is about to be reloaded). */
static void emit_pair_add_de_clean(FILE *out, const char *pair, const char *lo,
                                   const char *hi, int k, int a_free)
{
    if (k == 0) return;
    if (a_free && (k > 4 || k < -4)) {           /* A-add wins past the inc range */
        emit(out, "ld\ta,%s", lo);
        emit(out, "add\ta,%d", k & 0xff);
        emit(out, "ld\t%s,a", lo);
        emit(out, "ld\ta,%s", hi);
        emit(out, "adc\ta,%d", (k >> 8) & 0xff);
        emit(out, "ld\t%s,a", hi);
        invalidate_a_cache();
        return;
    }
    /* A not free and past the inc range: a stack-scratched `add pair,de` is
       O(1) bytes and preserves DE, BC and A — vastly better than an inc/dec
       chain of length |k| (a +40 struct-field offset was 40 `inc hl`). */
    if ((k > 4 || k < -4) && !strcmp(pair, "bc")) {
        /* No `add bc,de`: go through HL, which is saved, leaving DE alone. */
        emit(out, "push\thl");
        emit(out, "ld\thl,%d", k);
        emit(out, "add\thl,bc");
        emit(out, "ld\tc,l");
        emit(out, "ld\tb,h");
        emit(out, "pop\thl");
        return;
    }
    if (k > 4 || k < -4) {
        emit(out, "push\tde");
        emit(out, "ld\tde,%d", k);
        emit(out, "add\t%s,de", pair);
        emit(out, "pop\tde");
        return;
    }
    const char *op = k > 0 ? "inc" : "dec";
    int n = k > 0 ? k : -k;
    for (int i = 0; i < n; i++) emit(out, "%s\t%s", op, pair);
}

/* gbz80 has no `ld rr,(nn)` / `ld (nn),rr`: z80asm emulates them wrapped in
   push af/pop af (the emulation shuttles through A), ~10 bytes each. Lowering
   the absolute access ourselves lets us own the A clobber (invalidate the A
   cache) and drop the wrapper — `ld` never affects flags, so nothing else
   needs preserving. gbz80 only; callers gate on IS_GBZ80(). */
static void gb_symref(char *b, size_t n, const char *sym, int off) {
    int w = off ? snprintf(b, n, "_%s+%d", sym, off)
                : snprintf(b, n, "_%s", sym);
    /* A chopped reference is a different symbol. Refuse it. */
    if (w < 0 || (size_t)w >= n) {
        errorfmt("a symbol name is too long", 1);
        b[0] = 0;
    }
}
/* Word load into HL via the cheap post-inc walk (6 B). HL is the destination,
   so using it as the walk pointer is free; A is clobbered. */
static void emit_gb_word_load_hl(FILE *out, const char *sym, int off) {
    char a[SYMREF_BUFSZ]; gb_symref(a, sizeof a, sym, off);
    emit(out, "ld\thl,%s", a);
    emit(out, "ld\ta,(hl+)");        /* A = low, HL -> +1 */
    emit(out, "ld\th,(hl)");         /* H = high */
    emit(out, "ld\tl,a");            /* HL = word */
    invalidate_a_cache();
}
/* Word load into a pair (lo/hi bytes) via absolute reads — preserves HL. */
static void emit_gb_word_load_abs(FILE *out, const char *sym, int off,
                                  const char *lo, const char *hi) {
    char a0[SYMREF_BUFSZ], a1[SYMREF_BUFSZ];
    gb_symref(a0, sizeof a0, sym, off);
    gb_symref(a1, sizeof a1, sym, off + 1);
    emit(out, "ld\ta,(%s)", a0); emit(out, "ld\t%s,a", lo);
    emit(out, "ld\ta,(%s)", a1); emit(out, "ld\t%s,a", hi);
    invalidate_a_cache();
}
/* Word store of a pair (lo/hi bytes) via absolute writes — preserves HL/DE. */
static void emit_gb_word_store_abs(FILE *out, const char *sym, int off,
                                   const char *lo, const char *hi) {
    char a0[SYMREF_BUFSZ], a1[SYMREF_BUFSZ];
    gb_symref(a0, sizeof a0, sym, off);
    gb_symref(a1, sizeof a1, sym, off + 1);
    emit(out, "ld\ta,%s", lo); emit(out, "ld\t(%s),a", a0);
    emit(out, "ld\ta,%s", hi); emit(out, "ld\t(%s),a", a1);
    invalidate_a_cache();
}
/* Long load: post-inc walk into BC(low)/DE(high) then HL=low — establishes the
   DEHL contract (HL=low, DE=high, BC=low) for store_dehl_finalize. Clobbers
   A + BC. */
static void emit_gb_long_load(FILE *out, const char *sym, int off) {
    char a[SYMREF_BUFSZ]; gb_symref(a, sizeof a, sym, off);
    emit(out, "ld\thl,%s", a);
    emit(out, "ld\ta,(hl+)"); emit(out, "ld\tc,a");   /* C = b0 */
    emit(out, "ld\ta,(hl+)"); emit(out, "ld\tb,a");   /* B = b1  -> BC = low */
    emit(out, "ld\ta,(hl+)"); emit(out, "ld\te,a");   /* E = b2 */
    emit(out, "ld\td,(hl)");                          /* D = b3  -> DE = high */
    emit_bc_to_hl(out);                              /* HL = low */
    invalidate_a_cache();
    invalidate_bc_cache();
}
/* gbz80: if the word being stored is a rematerialisable constant/label
   (remat_def = LD_IMM/LD_SYM), write it straight to the destination with
   `ld (hl),n` — no value load into HL, no A shuttle. The `+((expr) %% 256)`
   form forces z80asm to evaluate the byte as a constant expression (works for a
   link-time symbol address too). Returns 1 if it emitted. */
static int emit_gb_const_word_store(FILE *out, const Func *f, int src,
                                    const char *dsym, int doff) {
    if (!g_hc.remat_def || src < 0 || src >= f->n_vregs) return 0;
    const Op *o = g_hc.remat_def[src];
    /* An IR_LEA remat_def (&local, [remat-lea]) is sp-relative, not a
       link-time constant: it has no symbol to print. */
    if (!o || o->kind == IR_LEA) return 0;
    char v[SYMREF_BUFSZ];
    if (o->kind == IR_LD_IMM)
        snprintf(v, sizeof v, "%lld", (long long)o->imm);
    else if (o->kind == IR_LD_STR)
        snprintf(v, sizeof v, "i_%d+%lld", o->mem.offset, (long long)o->imm);
    else if (o->mem.offset)
        snprintf(v, sizeof v, "%s%s+%d", ir_sym_prefix(o->mem.sym),
                 ir_sym_name(o->mem.sym), o->mem.offset);
    else
        snprintf(v, sizeof v, "%s%s", ir_sym_prefix(o->mem.sym),
                 ir_sym_name(o->mem.sym));
    char d[SYMREF_BUFSZ]; gb_symref(d, sizeof d, dsym, doff);
    emit(out, "ld\thl,%s", d);
    /* Byte-split with & 255 / (>> 8) & 255, NOT % 256 / / 256: z80asm's `/` on a
       negative constant truncates toward zero (`(-5)/256` == 0), giving a wrong
       high byte, while `((-5) >> 8) & 255` == 0xff. Both forms are constant/
       link-time-symbol expressions. */
    emit(out, "ld\t(hl),+((%s) & 255)", v);
    emit(out, "inc\thl");
    emit(out, "ld\t(hl),+(((%s) >> 8) & 255)", v);
    hl_about_to_change(-1);          /* HL now holds an address, not a value */
    return 1;
}

/* ----- __sfr I/O ports ---------------------------------------------------

   A `__sfr __at N x;` symbol is a PORT NUMBER, not storage: `_x` resolves to
   the literal N, so every form below references it as an immediate and never
   as an address. These mirror sccz80's gen_intrinsic_in/out so both compilers
   honour the same declaration identically.

   Three CPU families need entirely different instructions:
     - Rabbit has no in/out at all. An `ioi`/`ioe` prefix redirects the NEXT
       memory access to an I/O space, so the access looks like a load/store.
       The prefix binds to the instruction and must share its line: a lone
       `ioi` is a z80asm syntax error, not a standalone opcode.
       The R2000 needs a following `nop` (errata).
     - gbz80 likewise has no in/out; `ldh` addresses the 0xFF00 page.
     - Z180/eZ80 have in0/out0, which reach L directly and save the A shuffle.
   The 16-bit (`__banked`) form puts the high byte in A, which Z80's `in a,(n)`
   drives onto the high address bus, and uses BC for the write. */

/* Rabbit I/O space selector. Both spaces address 16 bits and carry a byte, so
   the only thing that varies is the prefix: plain `__sfr` is internal (ioi,
   where the on-chip peripheral registers live, and what inp()/outp() use),
   `__sfr __banked` is external (ioe). */
static const char *rabbit_io_prefix(const Op *op)
{
    return op->mem.port->kind == IR_PORT_KIND_16 ? "ioe" : "ioi";
}

static void gen_port_in(FILE *out, const Op *op)
{
    const char *s = ir_sym_name(op->mem.sym);
    if (IS_RABBIT()) {
        /* Byte-wide: the port carries one byte, and `ld hl,(N)` would read
           the adjacent port N+1 as the high half. */
        emit(out, "%s\tld\ta,(_%s)", rabbit_io_prefix(op), s);
        if (c_cpu == CPU_R2KA) emit(out, "nop");
        emit(out, "ld\tl,a");
        emit(out, "ld\th,0");
        return;
    }
    if (IS_GBZ80()) {
        emit(out, "ldh\ta,(_%s)", s);
        emit(out, "ld\tl,a");
        emit(out, "ld\th,0");
        return;
    }
    if (op->mem.port->kind == IR_PORT_KIND_8) {
        if (c_cpu == CPU_Z180 || IS_EZ80()) {
            emit(out, "in0\tl,(_%s)", s);
        } else {
            emit(out, "in\ta,(_%s)", s);
            emit(out, "ld\tl,a");
        }
        emit(out, "ld\th,0");
        return;
    }
    emit(out, "ld\ta,_%s / 256", s);
    emit(out, "in\ta,(_%s %% 256)", s);
    emit(out, "ld\tl,a");
    emit(out, "ld\th,0");
}

/* Value to write arrives in HL (the port is a byte, so only L is used). */
static void gen_port_out(FILE *out, const Op *op)
{
    const char *s = ir_sym_name(op->mem.sym);
    if (IS_RABBIT()) {
        emit(out, "ld\ta,l");
        emit(out, "%s\tld\t(_%s),a", rabbit_io_prefix(op), s);
        if (c_cpu == CPU_R2KA) emit(out, "nop");
        return;
    }
    if (IS_GBZ80()) {
        emit(out, "ld\ta,l");
        emit(out, "ldh\t(_%s),a", s);
        return;
    }
    if (op->mem.port->kind == IR_PORT_KIND_8) {
        if (c_cpu == CPU_Z180 || IS_EZ80()) {
            emit(out, "out0\t(_%s),l", s);
        } else {
            emit(out, "ld\ta,l");
            emit(out, "out\t(_%s),a", s);
        }
        return;
    }
    emit(out, "ld\ta,l");
    emit(out, "ld\tbc,_%s", s);       /* clobbers BC — caller invalidates */
    emit(out, "out\t(c),a");
}

/* A load/store through `&local + K` is a frame access at a known displacement,
   so it can take the same `(ix+d)` form a scalar local already uses rather than
   materialising the address in HL first. Returns the ix displacement, or
   INT_MIN when this is not a frame address or the displacement (both bytes of a
   word) is out of the signed-8-bit range — the caller then falls back to the
   existing sp-relative path, which is cheaper than reaching IX by hand anyway.
   fp mode only: without a frame register there is no indexed form to reach. */
#define FRAME_IX_NONE (-100000)

/* The frame slot this access names, or -1. `*ofs` receives the byte
   displacement into it (the LEA's folded member offset plus the access's own
   offset). */
static int frame_slot_of(const Func *f, const Op *op, int *ofs)
{
    if (op->mem.kind != IR_MEM_VREG || op->mem.base < 0) return -1;
    if (op->mem.base >= f->n_vregs || !g_hc.lea_def) return -1;
    const Op *d = g_hc.lea_def[op->mem.base];
    if (!d || d->src[0] < 0 || d->src[0] >= f->n_vregs) return -1;
    if (slot_off(f, d->src[0]) < 0) return -1;
    *ofs = (int)d->imm + op->mem.offset;
    return d->src[0];
}

/* True when a word at `ofs` into `slot`'s frame slot has a direct addressing
   form on this target — the same ladder load_to_hl_adj walks for a scalar
   local: indexed off the frame register, Rabbit/kc160 sp-relative, or 8085
   LDSI. Out of every range, the caller materialises the address instead. */
static int frame_direct_ok(const Func *f, int slot, int ofs, int width)
{
    if (fp_active(f) && !L.cur_frameless) {
        int d = slot_ix_off(f, slot) + ofs;
        if (fp_offset_fits(d) && (width == 1 || fp_offset_fits(d + 1))) return 1;
    }
    int off = slot_off(f, slot) + L.cur_sp_adjust + ofs;
    if (off < 0) return 0;
    if (width == 2 && off <= sp_rel_max(f)) return 1;
    /* 8085 LDSI+LHLX/SHLX is deliberately NOT offered here. The scalar slot
       path uses it, but routing a member access through it miscompiled
       long_ir test_struct (`struct copy *ptr = *ptr`) and the cause is not
       yet understood — the emitted offsets account for the in-flight `push
       de`, so something else about parking DE across the access is wrong. */
    return 0;
}

static int frame_ix_disp(const Func *f, const Op *op, int width)
{
    int ofs, slot = frame_slot_of(f, op, &ofs);
    if (slot < 0) return FRAME_IX_NONE;
    if (!fp_active(f) || L.cur_frameless) return FRAME_IX_NONE;
    int disp = slot_ix_off(f, slot) + ofs;
    if (!fp_offset_fits(disp)) return FRAME_IX_NONE;
    if (width == 2 && !fp_offset_fits(disp + 1)) return FRAME_IX_NONE;
    return disp;
}

/* Word load from a frame slot at a displacement, via whichever direct form the
   target has. Advertises nothing about the slot's own vreg — this is a part of
   the slot, not its value. Returns 1 if emitted. */
static int emit_frame_word_load(FILE *out, const Func *f, int slot, int ofs,
                                const char *vol)
{
    if (fp_active(f) && !L.cur_frameless) {
        int d = slot_ix_off(f, slot) + ofs;
        if (fp_offset_fits(d) && fp_offset_fits(d + 1)) {
            emit(out, "ld\thl,(%s%+d)%s", frame_reg(), d, vol);
            return 1;
        }
    }
    int off = slot_off(f, slot) + L.cur_sp_adjust + ofs;
    if (off >= 0 && off <= sp_rel_max(f)) {
        emit(out, "ld\thl,(sp+%d)%s", off, vol);
        return 1;
    }
    return 0;
}

/* Word store of HL to a frame slot at a displacement. Mirror of the load.
   Returns 1 if emitted; HL still holds the value afterwards. */
static int emit_frame_word_store(FILE *out, const Func *f, int slot, int ofs,
                                 const char *vol)
{
    if (fp_active(f) && !L.cur_frameless) {
        int d = slot_ix_off(f, slot) + ofs;
        if (fp_offset_fits(d) && fp_offset_fits(d + 1)) {
            emit(out, "ld\t(%s%+d),hl%s", frame_reg(), d, vol);
            return 1;
        }
    }
    int off = slot_off(f, slot) + L.cur_sp_adjust + ofs;
    if (off >= 0 && off <= sp_rel_max(f)) {
        emit(out, "ld\t(sp+%d),hl%s", off, vol);
        return 1;
    }
    return 0;
}

/* A store to a frame slot through a pointer changes the vreg that owns it, so
   no register may go on claiming that vreg's old value. */
static void frame_store_drops_beliefs(int slot)
{
    if (L.rs.de == slot || L.rs.dehl == slot) invalidate_de_cache();
    if (L.rs.bc == slot || L.rs.dehl == slot) invalidate_bc_cache();
    if (L.rs.a == slot) invalidate_a_cache();
}

/* ---- [idx-deref] (ix+d)/(iy+d) through an INDEX-HOMED deref base ----------
   80cc's index home has always been a VALUE carrier: emit_idx_word_to_reg
   reads it with `push iy;pop hl`, so a pointer homed there still had to come
   back to HL before it could be dereferenced — the corpus contained ZERO
   `(iy+d)` accesses where sdcc's had 47. This rung makes the home an
   ADDRESSING MODE: when the base of a MEM_VREG access is homed in IX or IY
   and the field offset fits the displacement byte, read or write the field in
   place. `ir_opt_deref_offset` is the other half — it is what puts the field
   offset in mem.offset instead of a separate address temp, and neither half
   pays without the other.

   Only IX/IY qualify. The VM1's idx2 is the RS-prefixed h'/l' pair, which has
   no displaced form, and idx_pr_name would happily spell it `hl'` — so test
   the PhysReg, not the name. 808x/gbz80 have no index home at all.

   Exclusions mirror the frame rung above: post_step reads the base itself,
   and a banked (__addressmod) access recovers its namespace through the base.
   A word access needs d+1 in range too.
   */
static const char *idx_deref_reg(const Func *f, const Op *op, int width)
{
    if (!f || !op || op->mem.kind != IR_MEM_VREG) return NULL;
    if (op->mem.post_step != 0 || mem_bank_fn(&op->mem)) return NULL;
    int b = op->mem.base;
    if (b < 0) return NULL;
    int pr = vreg_idx_home(f, b);
    if (pr != IR_PR_IX && pr != IR_PR_IY) return NULL;
    int d = op->mem.offset;
    if (d < -128 || d > 127) return NULL;
    if (width == 2 && (d + 1 > 127)) return NULL;
    if (width == 4 && (d + 3 > 127)) return NULL;
    return idx_pr_name(pr);
}

/* True when the LEA's dst is read only as the base of loads/stores that
   frame_ix_disp will handle indexed — so the address is never needed in a
   register. Any other reader (a call argument, pointer arithmetic, a
   post-stepped access) makes the address real and returns 0. */
static int lea_all_uses_indexed(const Func *f, const Op *lea)
{
    if (!lea || lea->dst < 0) return 0;
    int v = lea->dst, seen = 0;
    for (int b = 0; b < f->n_bbs; b++)
        for (int j = 0; j < f->bbs[b].n_ops; j++) {
            const Op *o = &f->bbs[b].ops[j];
            if (o == lea) continue;
            if (o->src[0] == v || o->src[1] == v) return 0;
            /* A call's args are listed in the call, not in src[]: the address
               is needed if it is one of them, not merely because a call exists
               (that made every LEA in a calling function look live, so it was
               parked with a push its folded uses never popped). */
            if (o->call && opt_disabled("lea-call-args")) return 0;
            if (o->call)
                for (int a = 0; a < o->call->n_args; a++)
                    if (o->call->args[a] == v) return 0;
            if (o->hcall)
                for (int a = 0; a < o->hcall->n_args; a++)
                    if (o->hcall->args[a] == v) return 0;
            if (o->mem.kind != IR_MEM_VREG || o->mem.base != v) continue;
            if (o->kind != IR_LD_MEM && o->kind != IR_ST_MEM) return 0;
            /* This must mirror the guards in gen_st_mem / gen_ld_mem: if it says
               indexed and they take the address path, gen_lea has emitted
               nothing for them to read. */
            /* a constant is stored through the frame register or not at all */
            int imm_st = o->kind == IR_ST_MEM && o->src[0] < 0;
            if (imm_st && opt_disabled("frame-imm")) return 0;
            if (o->mem.post_step != 0 || mem_bank_fn(&o->mem)) return 0;
            int w = (o->kind == IR_LD_MEM)
                  ? ((o->dst >= 0) ? f->vregs[o->dst].width : 0)
                  : kind_scalar_width(o->mem.elem);
            if (w != 1 && w != 2) return 0;
            int uofs, uslot = frame_slot_of(f, o, &uofs);
            if (uslot < 0) return 0;
            if (w == 1 || imm_st) { if (frame_ix_disp(f, o, w) == FRAME_IX_NONE) return 0; }
            else if (!frame_direct_ok(f, uslot, uofs, 2)) return 0;
            seen++;
        }
    return seen > 0;
}

/* A word read at offset 0 whose pointer is stored through again soon after
   (`a[i] = f(a[i])`) is the shape the read-modify-write rewrites match as the
   byte walk, so leave it as the walk. */
static int rab_rmw_walk(const Op *op, int mem_off)
{
    if (mem_off != 0 || !cur_bb || op->mem.base < 0) return 0;
    for (int k = cur_op_idx + 1; k < cur_bb->n_ops && k < cur_op_idx + 16; k++) {
        const Op *o = &cur_bb->ops[k];
        if (o->kind == IR_ST_MEM && o->mem.kind == IR_MEM_VREG
            && o->mem.base == op->mem.base && o->mem.offset == 0)
            return 1;
    }
    return 0;
}

/* The IR_BSWAP that immediately follows this four-byte load and is its only
   reader, or NULL. Lets the load read its bytes in reverse order instead of
   loading and then permuting. */
static const Op *bswap_of_load(const Func *f, const Op *op)
{
    if (opt_disabled("bswap-fuse") || IS_GBZ80()) return NULL;
    if (op->dst < 0 || f->vregs[op->dst].width != 4) return NULL;
    if (!cur_bb || cur_op_idx < 0 || cur_op_idx + 1 >= cur_bb->n_ops) return NULL;
    if (&cur_bb->ops[cur_op_idx] != op) return NULL;
    const Op *nx = &cur_bb->ops[cur_op_idx + 1];
    if (nx->kind != IR_BSWAP || nx->src[0] != op->dst || nx->dst < 0) return NULL;
    if (find_unique_use(f, op->dst) != nx) return NULL;
    if (cur_bb->live_out && ir_bitset_get((const BitSet *)cur_bb->live_out, op->dst))
        return NULL;
    if (f->vregs[op->dst].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE)) return NULL;
    return nx;
}

/* Word load through a pointer with the bytes in reverse order (a fused 16-bit
   byte swap, set by ir_opt_fuse_bswap_load): H = first byte, L = second. */
static int gen_ld_bswap16(FILE *out, Func *f, const Op *op)
{
    const char *ixr = idx_deref_reg(f, op, 2);
    if (ixr) {
        hl_about_to_change(-1);
        emit(out, "ld\th,(%s%+d)", ixr, op->mem.offset);
        emit(out, "ld\tl,(%s%+d)", ixr, op->mem.offset + 1);
    } else {
        load_to_hl(out, f, op->mem.base);
        emit_hl_add_offset(out, op->mem.offset, 1, 1);
        emit(out, "ld\ta,(hl)");
        emit(out, "inc\thl");
        emit(out, "ld\tl,(hl)");
        emit(out, "ld\th,a");
        invalidate_a_cache();
        hl_about_to_change(-1);
    }
    commit_hl_result(out, f, op->dst);
    return 0;
}

static int gen_ld_mem(FILE *out, Func *f, const Op *op)
{
    if (op->mem.bswap16)
        return gen_ld_bswap16(out, f, op);
    /* Port read. Result is a zero-extended byte in HL, matching the width-2
       vreg the frontend gives a port access. No ns switch: a port has no
       address space to page in. */
    if (op->mem.kind == IR_MEM_PORT) {
        hl_about_to_change(-1);
        gen_port_in(out, op);
        commit_hl_word(out, f, op->dst);
        return 0;
    }
    /* A wide-mem value is read in place only when it IS a load of a global. The
       stored-copy form maps the value to the store that follows its definition,
       and then the definition, a load through a pointer here, must still run:
       the store takes the value from the registers. */
    {
        const Op *wmo = wide_mem_of(f, op->dst);
        if (long_mem_of(f, op->dst) || long_rmw_ld_of(f, op->dst)
            || word_mem_of(f, op->dst) || (wmo && wmo->kind == IR_LD_MEM))
            return 0;                           /* read in place by its user */
    }
    emit_ns_switch(out, mem_bank_fn(&op->mem));   /* __addressmod: page in */
    if (op->dst >= 0 && f->vregs[op->dst].width > 4) {
        /* Wide load: address into HL, acc_load→accumulator, store→dst slot. */
        if (op->mem.kind == IR_MEM_POOL) {
            /* Big-constant literal pool: `i_<litlab>` (const.c bigconst). */
            emit(out, "ld\thl,i_%d", op->mem.offset);
        } else if (op->mem.kind == IR_MEM_SYM) {
            if (op->mem.offset)
                emit(out, "ld\thl,_%s+%d", ir_sym_name(op->mem.sym), op->mem.offset);
            else
                emit(out, "ld\thl,_%s", ir_sym_name(op->mem.sym));
        } else {
            load_to_hl(out, f, op->mem.base);
            emit_hl_add_offset(out, op->mem.offset, 0, 0);  /* base+off (DE free) */
        }
        emit(out, "call\t%s", acc_prim(f, op->dst, "load"));
        if (!wide_acc_result_dead_in_acc(f, op->dst) && !wide_prepush(out, f, op->dst)) {
            emit_acc_slot_addr(out, f, op->dst, 0);
            emit_acc_store_hl(out, f, op->dst);
        }
        invalidate_hl_bc();          /* the acc_load clobbered HL/BC regardless */
        *wide_acc_cell(f, op->dst) = op->dst;
        return 0;
    }
    if (op->mem.kind == IR_MEM_VREG && op->mem.elem == KIND_CPTR
        && op->dst >= 0 && f->vregs[op->dst].width == 4
        && !op->mem.post_step && op->mem.base >= 0) {
        /* __far pointer VALUE through a pointer (`*pp`, `a[i]`): three bytes in
           memory. Read the offset and the bank byte, never the fourth byte (it
           is the next element), and give DEHL its invariant D=0, E=bank,
           HL=offset. */
        load_to_hl(out, f, op->mem.base);
        emit_hl_add_offset(out, op->mem.offset, 1, 1);
        emit(out, "ld\te,(hl)");
        emit(out, "inc\thl");
        emit(out, "ld\td,(hl)");              /* DE = offset */
        emit(out, "inc\thl");
        emit(out, "ld\ta,(hl)");              /* A = bank */
        emit_ex_de_hl(out);                    /* HL = offset */
        emit(out, "ld\te,a");
        emit(out, "ld\td,0");                 /* DE = 0:bank */
        invalidate_hl_cache();
        invalidate_de_cache();
        invalidate_a_cache();
        store_dehl_finalize(out, f, op->dst);
        return 0;
    }
    if (op->mem.kind == IR_MEM_SYM) {
        int dst_w = (op->dst >= 0)
                  ? f->vregs[op->dst].width : 2;
        if (dst_w == 4) {
            /* Long load from a global, mirror of the long-store path:
               `ld hl,(_sym)` low half, `ld de,(_sym+2)` high half
               (else the read truncates to int). */
            int off = op->mem.offset;
            if (IS_GBZ80()) {
                emit_gb_long_load(out, ir_sym_name(op->mem.sym), off);
            } else if (IS_808x()) {
                /* 8080-family z80asm has no native absolute `ld de,(nn)`;
                   it expands that form to ex/ld hl/ex. Load the high half
                   into HL first, move it to DE once, then load the low half
                   directly into HL: 7 bytes instead of 8. */
                if (off)
                    emit(out, "ld\thl,(_%s+%d)",
                         ir_sym_name(op->mem.sym), off + 2);
                else
                    emit(out, "ld\thl,(_%s+2)", ir_sym_name(op->mem.sym));
                emit_ex_de_hl(out);
                if (off)
                    emit(out, "ld\thl,(_%s+%d)",
                         ir_sym_name(op->mem.sym), off);
                else
                    emit(out, "ld\thl,(_%s)", ir_sym_name(op->mem.sym));
            } else {
            if (off)
                emit(out, "ld\thl,(_%s+%d)",
                     ir_sym_name(op->mem.sym), off);
            else
                emit(out, "ld\thl,(_%s)", ir_sym_name(op->mem.sym));
            emit(out, "ld\tde,(_%s+%d)",
                 ir_sym_name(op->mem.sym), off + 2);
            }
            /* __far pointer VALUE is 3 bytes in memory: the 4th byte read
               by `ld de,(sym+2)` is garbage (it's sym+3). Zero D to keep
               the DEHL far-ptr invariant (D=0, E=bank, HL=offset). */
            if (op->mem.elem == KIND_CPTR)
                emit(out, "ld\td,0");
            store_dehl_finalize(out, f, op->dst);
            return 0;
        }
        if (dst_w == 1) {
            /* [IR_BYTE_REMAT] Single-use global byte load with no intervening
               memory write: emit nothing — the value is re-loaded `ld a,(sym)`
               at its use (load_byte_to_a / byte_alu_operand), skipping the slot
               store+reload entirely. */
            if (byte_remat_of(f, op->dst))
                return 0;
            /* Byte load from a global. Value stays in A; consumers widen
               via load_to_hl's width-1 path / load_byte_to_a. The spill
               MUST be byte-sized (store_a_byte, not store_hl): a word spill
               into a trailing 1-byte slot writes one past the frame and
               clobbers the return address. */
            if (!op->mem.volatile_ && cur_bb && cur_op_idx >= 0
                && &cur_bb->ops[cur_op_idx] == op
                && rmw_chain_to_store(f, cur_bb, cur_op_idx + 1, op->dst,
                                      op->mem.sym, op->mem.offset)) {
                hl_about_to_change(-1);
                if (op->mem.offset)
                    emit(out, "ld\thl,_%s+%d", ir_sym_name(op->mem.sym), op->mem.offset);
                else
                    emit(out, "ld\thl,_%s", ir_sym_name(op->mem.sym));
                emit(out, "ld\ta,(hl)");
                L.hla_on = 1; L.hla_sym = op->mem.sym; L.hla_off = op->mem.offset;
                commit_a_byte(out, f, op->dst);
                return 0;
            }
            if (op->mem.offset)
                emit(out, "ld\ta,(_%s+%d)%s",
                     ir_sym_name(op->mem.sym), op->mem.offset, mem_vol_stamp(op));
            else
                emit(out, "ld\ta,(_%s)%s", ir_sym_name(op->mem.sym),
                     mem_vol_stamp(op));
            commit_a_byte(out, f, op->dst);
            return 0;
        }
        /* PR_DE dst: load into DE directly, no spill. */
        if (vreg_in_pr_de(f, op->dst)) {
            if (IS_GBZ80())
                emit_gb_word_load_abs(out, ir_sym_name(op->mem.sym),
                                      op->mem.offset, "e", "d");
            else if (op->mem.offset)
                emit(out, "ld\tde,(_%s+%d)%s",
                     ir_sym_name(op->mem.sym), op->mem.offset, mem_vol_stamp(op));
            else
                emit(out, "ld\tde,(_%s)%s", ir_sym_name(op->mem.sym),
                     mem_vol_stamp(op));
            cache_de(op->dst);
            return 0;
        }
        /* [hl-mem-carry] HL already holds this word: a predecessor's test
           loaded it and nothing since wrote HL or memory. */
        int hlm_hit = L.hlm_on && !op->mem.volatile_ && op->dst >= 0
                      && f->vregs[op->dst].width == 2
                      && L.hlm_sym == op->mem.sym && L.hlm_off == op->mem.offset
                      && L.pending_spill_v < 0;
        if (!hlm_hit) {
            if (IS_GBZ80())
                emit_gb_word_load_hl(out, ir_sym_name(op->mem.sym), op->mem.offset);
            else if (op->mem.offset)
                emit(out, "ld\thl,(_%s+%d)%s",
                     ir_sym_name(op->mem.sym), op->mem.offset, mem_vol_stamp(op));
            else
                emit(out, "ld\thl,(_%s)%s", ir_sym_name(op->mem.sym),
                     mem_vol_stamp(op));
        }
        commit_hl_word(out, f, op->dst);
        if (!op->mem.volatile_ && op->dst >= 0 && L.rs.hl == op->dst
            && f->vregs[op->dst].width == 2 && hlm_enabled()) {
            L.hlm_on = 1;
            L.hlm_sym = op->mem.sym;
            L.hlm_off = op->mem.offset;
        }
        return 0;
    }
    if (op->mem.kind == IR_MEM_VREG) {
        /* Frame access at a known displacement (`&local + K`): read it through
           the frame register, exactly as a scalar local is read, instead of
           building the address in HL first. Out-of-range displacements return
           FRAME_IX_NONE and fall through to the address-materialising path. */
        if (op->dst >= 0 && op->mem.post_step == 0 && !mem_bank_fn(&op->mem)) {
            int _w = f->vregs[op->dst].width;
            int _ofs, _slot = frame_slot_of(f, op, &_ofs);
            if (_slot >= 0 && _w == 1) {
                int disp = frame_ix_disp(f, op, 1);
                if (disp != FRAME_IX_NONE) {
                    emit(out, "ld\ta,(%s%+d)%s", frame_reg(), disp,
                         mem_vol_stamp(op));
                    return finalize_byte_result(out, f, op, 1);
                }
            }
            if (_slot >= 0 && _w == 2 && frame_direct_ok(f, _slot, _ofs, 2)) {
                hl_about_to_change(-1);
                if (emit_frame_word_load(out, f, _slot, _ofs,
                                         mem_vol_stamp(op))) {
                    commit_hl_result(out, f, op->dst);
                    return 0;
                }
            }
            /* [idx-deref] The same access through an INDEX-HOMED base:
               the pointer is already in IX/IY, so the field is reachable at a
               displacement with no `push iy;pop hl` and no address in HL.
               Tried after the frame rung, which is equally cheap and more
               specific. A word goes through the PAIR form, exactly as
               emit_frame_word_load does for a frame slot: `ld hl,(iy+d)` is ONE
               3-byte instruction on ez80, kc160 and Rabbit, and elsewhere
               z80asm expands it to precisely the `ld l,(iy+d); ld h,(iy+d+1)`
               we would have written by hand — verified byte-identical on z80
               and r4k, for the load, the store and the DE form. So it needs no
               CPU test.
               Do not apply this to an index pair as a destination
               (`ld iy,(ix+d)`, see emit_idx_word_from_frame):
               there the z80 synthetic is 12 bytes against a 9-byte hand-written
               sequence, so THAT family must stay gated. The difference is which
               side the index register is on. */
            {
                const char *ixr = idx_deref_reg(f, op, _w);
                if (ixr && _w == 1) {
                    emit(out, "ld\ta,(%s%+d)%s", ixr, op->mem.offset,
                         mem_vol_stamp(op));
                    return finalize_byte_result(out, f, op, 1);
                }
                if (ixr && _w == 2) {
                    if (vreg_in_pr_de(f, op->dst)) {
                        emit(out, "ld\tde,(%s%+d)%s", ixr, op->mem.offset,
                             mem_vol_stamp(op));
                        cache_de(op->dst);
                        return 0;
                    }
                    hl_about_to_change(-1);
                    emit(out, "ld\thl,(%s%+d)%s", ixr, op->mem.offset,
                         mem_vol_stamp(op));
                    commit_hl_result(out, f, op->dst);
                    return 0;
                }
                /* A long through an index-homed base: the two halves at their
                   displacements, DE = high, HL = low, with no address in HL.
                   The via-HL form is `push iy;pop hl;ld bc,d;add hl,bc` and a
                   byte walk, 4 bytes longer. A byte-reversed read keeps its own
                   path. */
                if (ixr && _w == 4 && !opt_disabled("idx-long-load")
                    && op->mem.elem != KIND_CPTR && !bswap_of_load(f, op)) {
                    hl_about_to_change(-1);
                    emit(out, "ld\thl,(%s%+d)%s", ixr, op->mem.offset,
                         mem_vol_stamp(op));
                    emit(out, "ld\tde,(%s%+d)%s", ixr, op->mem.offset + 2,
                         mem_vol_stamp(op));
                    invalidate_hl_cache();
                    invalidate_de_cache();
                    invalidate_a_cache();
                    store_dehl_finalize(out, f, op->dst);
                    return 0;
                }
            }
        }
        /* Fused (long)*p++ fastpath. When the load is a byte-to-long
           zero-extend with a post-inc on the base pointer (set only
           by the OP_CAST char→long path in ir_build), increment p's
           slot in place via `inc (hl)` and read the byte directly —
           skips the byte spill + reload across IR_INC. Needs p
           addressable via sp+K, which excludes PR_BC. */
        int _dst_w = f->vregs[op->dst].width;
        if (_dst_w == 4
            && op->mem.post_step == 1
            && op->mem.base >= 0
            && !vreg_in_pr_bc(f, op->mem.base)) {
            int p_off = slot_sp_off(f, op->mem.base);
            ss_note_reload(f, op->mem.base);
            emit(out, "ld\thl,%d", p_off);
            emit(out, "add\thl,sp");          /* HL = &p */
            emit(out, "inc\t(hl)");            /* ++p.byte0 */
            emit(out, "ld\ta,(hl+)");            /* A = new byte0 */
            emit_skip(out, f, "nz", 1);        /* no carry → skip the inc */
            emit(out, "inc\t(hl)");            /* propagate carry */
            emit(out, "ld\th,(hl)");            /* H = new byte1 */
            emit(out, "ld\tl,a");               /* HL = new p */
            emit(out, "dec\thl");               /* HL = old p */
            emit(out, "ld\tl,(hl)");            /* L = *old_p */
            emit(out, "ld\th,0");
            emit(out, "ld\te,h");
            emit(out, "ld\td,e");               /* DEHL = (long)*old_p */
            /* p's value changed (now p+1); invalidate any cached
               claim on p_vreg. HL holds (0, byte), not a vreg. */
            invalidate_hl_bc();
            store_dehl_finalize(out, f, op->dst);
            return 0;
        }
        /* Byte `*p++` post-step (ir_match `derefpp`). Deref and bump p in
           one HL tenancy: load p, read the byte, inc/dec HL, write p back
           to its HOME. p may be PR_BC (a loop pointer often is) or spilled;
           both homes are written below. */
        if (_dst_w == 1 && op->mem.post_step != 0 && op->mem.base >= 0) {
            int base = op->mem.base;
            /* PR_BC byte pointer `*p++`/`*p--`: `ld a,(bc); inc/dec bc`
               steps the pointer in place with no HL copy-out/copy-back
               (the old `ld hl,bc; ld a,(hl); inc hl; ld c,l; ld b,h`).
               `ld a,(bc)` is the direct 16-bit indirect byte load; HL and DE
               are left alone. Byte-array stride is ±1. */
            if (vreg_in_pr_bc(f, base)
                && (op->mem.post_step == 1 || op->mem.post_step == -1)) {
                drop_copies_of(base, IR_PR_BC);
                emit(out, "ld\ta,(bc)");               /* A = *p */
                emit(out, op->mem.post_step > 0 ? "inc\tbc" : "dec\tbc");
                cache_bc(base);                        /* BC = p±1 (live base) */
                commit_a_byte(out, f, op->dst);
                return 0;
            }
            /* DE byte pointer `*p++`/`*p--` (loop-regalloc DE home): the direct
               `ld a,(de); inc/dec de` mirror of the BC path — steps p in DE
               with no HL round-trip. Keeps DE = the stepped pointer, so a
               DE-homed src pointer (strcpy `*s++`) stays resident and DE-clean.
               */
            if (vreg_in_pr_de(f, base)
                && (op->mem.post_step == 1 || op->mem.post_step == -1)) {
                drop_copies_of(base, IR_PR_DE);
                emit(out, "ld\ta,(de)");               /* A = *p */
                emit(out, op->mem.post_step > 0 ? "inc\tde" : "dec\tde");
                cache_de(base);                        /* DE = p±1 (live base) */
                commit_a_byte(out, f, op->dst);
                return 0;
            }
            /* TOS-parked base + byte `*p++`/`*p--`: consume the base off TOS
               (pop), deref, step, push the stepped pointer back — instead of the
               peek (pop;push) + deref + step + store_hl discard(inc sp;inc sp)+
               push. The store overwrites the same TOS slot, so the base needn't
               stay parked; it rides HL across the pop/push window (interrupt-safe
               as in the in-place TOS steps). fp deepest slot / sp TOS, HL not
               already holding it, step ±1. */
            if (!hl_has(base)
                && (op->mem.post_step == 1 || op->mem.post_step == -1)
                && !vreg_in_pr_bc(f, base) && !vreg_in_pr_de(f, base)
                && ((fp_active(f) && fp_tos_slot(f, base))
                    || (!fp_active(f) && tos_pushpop_ok(f)
                        && L.cur_sp_adjust == 0 && slot_off(f, base) == 0))) {
                ss_note_reload(f, base);
                ss_note_store(f, base);
                emit_pop_hl(out);                  /* consume base off TOS */
                emit(out, "ld\ta,(hl)");               /* A = *p */
                emit(out, op->mem.post_step > 0 ? "inc\thl" : "dec\thl");
                emit(out, "push\thl");                 /* re-park p±1 (HL = p±1) */
                invalidate_de_cache();
                cache_hl(base);
                commit_a_byte(out, f, op->dst);
                return 0;
            }
            if (!hl_has(base))
                load_to_hl(out, f, base);              /* HL = p */
            else
                ss_note_cache_read(f, base);
            emit(out, "ld\ta,(hl)");                   /* A = *p */
            emit(out, op->mem.post_step > 0 ? "inc\thl" : "dec\thl");
            if (vreg_in_pr_bc(f, base)) {
                /* p lives in BC — write the bumped pointer back there so
                   the next iteration sees it (a slot store alone would
                   leave BC stale → infinite loop). */
                emit_hl_to_bc(out);
                invalidate_hl_cache();
                cache_bc(base);
            } else {
                /* The stepped pointer is dead in HL and DE afterwards (both
                   beliefs are dropped), so use the store that does not swap
                   the value into DE: store_hl's trailing `ex de,hl` has no
                   partner here to cancel it. */
                if (!opt_disabled("postpp-keep-hl")) {
                    g_keep_hl_no_ssd = 1;       /* the pointer is loop-carried: always store it */
                    (void)store_hl_keep_hl(out, f, base);
                    g_keep_hl_no_ssd = 0;
                } else
                    store_hl(out, f, base);            /* p slot = p±1 */
                invalidate_hl_cache();
                invalidate_de_cache();
                /* store_hl never touches BC — do NOT drop a live PR_BC
                   resident's belief here. It is slotless, so a spurious
                   invalidate forces emit_bc_reload to read a bogus
                   below-frame offset. */
            }
            commit_a_byte(out, f, op->dst);
            return 0;
        }
        /* Word `*p++` post-step (int* idiom; step = ±elemsize). Read the
           word through p into DE, bump HL to p+step, write the bumped
           pointer back to p's HOME (BC if PR_BC — else the slot), then
           move the value into place. DE is the value scratch so BC stays
           free for the PR_BC pointer home (`ld l,e; ld h,d` not `ex de,hl`
           — works on gbz80, which only emulates ex). */
        if (_dst_w == 2 && op->mem.post_step != 0 && op->mem.base >= 0) {
            int base = op->mem.base;
            if (!hl_has(base))
                load_to_hl(out, f, base);              /* HL = p */
            else
                ss_note_cache_read(f, base);
            emit(out, "ld\te,(hl)");
            emit(out, "inc\thl");
            emit(out, "ld\td,(hl)");                   /* DE = *p, HL = p+1 */
            emit_hl_add_offset(out, op->mem.post_step - 1, 0, 0);  /* HL = p+step */
            if (vreg_in_pr_bc(f, base)) {
                emit_hl_to_bc(out);                    /* BC home = p+step */
                invalidate_hl_cache();
                cache_bc(base);
            } else {
                /* Store p+step (HL) to the slot WITHOUT disturbing DE (the
                   loaded value). store_hl's `ex de,hl` would relocate DE
                   (8085/generic-sp destroy it), so emit the DE-clean store
                   inline where one exists; else stage the value on the stack
                   across store_hl. store_hl is BC-clean either way. */
                int stored = 0;
                if (fp_active(f)) {
                    int d = slot_ix_off(f, base);
                    if (fp_offset_fits(d) && fp_offset_fits(d + 1)) {
                        emit(out, "ld\t(%s%+d),hl", frame_reg(), d);
                        stored = 1;
                    }
                } else {
                    int off = slot_sp_off(f, base);
                    if (off >= 0 && off <= sp_rel_max(f)) {
                        emit(out, "ld\t(sp+%d),hl", off);
                        stored = 1;
                    }
                }
                if (!stored) {
                    emit_sp(out, 2, "push\tde");                 /* save value */
                    store_hl(out, f, base);                /* p slot = p+step */
                    emit_sp(out, -2, "pop\tde");                  /* restore value */
                }
                invalidate_hl_cache();
            }
            if (vreg_in_pr_de(f, op->dst)) {
                cache_de(op->dst);                     /* value preserved in DE */
                return 0;
            }
            emit_de_to_hl(out);                        /* HL = value */
            invalidate_de_cache();
            commit_hl_word(out, f, op->dst);
            return 0;
        }
        /* Byte deref through a BC/DE-resident pointer, no offset: the z80
           loads A directly via (bc)/(de), so a walking char* homed in
           BC/DE need not be copied into HL just to `ld a,(hl)`. Only when
           HL doesn't already hold the base (then `ld a,(hl)` is already
           free) and the value is a byte. Leaves HL/DE caches intact — the
           (bc)/(de) load touches neither.
           Gate on bc_has/de_has (live tenancy), not vreg_in_pr_bc/de
           (allocator home): a global char* can be assigned BC without
           ever being loaded there (`return *p_local` → ld a,(bc) with
           BC=0). */
        if (op->dst >= 0 && f->vregs[op->dst].width == 1
            && op->mem.offset == 0 && !hl_has(op->mem.base)) {
            if (bc_has(op->mem.base)) {
                emit(out, "ld\ta,(bc)");
                commit_a_byte(out, f, op->dst);
                return 0;
            }
            if (de_has(op->mem.base)
                || (g_hc.home_is_word && g_hc.de_home >= 0 && f->de_home_is_ptr
                    && op->mem.base == g_hc.func_whome
                    && byte_home_holds(op->mem.base)
                    && !opt_disabled("de-ptr-deref"))) {
                emit(out, "ld\ta,(de)");
                commit_a_byte(out, f, op->dst);
                return 0;
            }
        }
        int dst_w = f->vregs[op->dst].width;
        /* 8085 word deref: LHLX reads the word in one instruction, through DE,
           and `ld de,hl+n` (LDHI) folds the field offset in for free. It also
           leaves A alone, where the walk clobbers it. Evidence: adr/0054.
           DE is the price. A small-offset word deref is one of the shapes
           op_de_clean promises is DE-clean, which is how a DE home survives
           across it — so this is gated on the function keeping no DE home
           (func_has_de_home). Offsets are LDHI's unsigned byte; a post-step
           (`*p++`) steps the base through its own path and wants HL, and a
           banked/far pointer needs its page-in, so both stay on the walk. */
        /* The DE question is asked PER SITE, not per function. The veto used
           to be `no DE home anywhere in this function`, which in an
           interpreter — where one hot vreg is DE-homed and every address is
           COMPUTED into HL — refused the fold for the whole of it and left
           each word deref as a 3-instruction byte walk (24T against LHLX's
           14T). A function that homes something in DE can still take the fold
           at an op where that value is not live. */
        int lhlx_deref = CPU_HAS_LD_HL_IND_DE() && dst_w == 2
            && !de_home_live_here(f)
            && op->mem.kind == IR_MEM_VREG && op->mem.post_step == 0
            && op->mem.elem != KIND_CPTR && mem_bank_fn(&op->mem) == NULL
            && op->mem.offset >= 0
            /* A nonzero offset is reached with LDHI, which the 8085 has and
               the KR580VM1 does not - there the fold is the offset-0 form. */
            && op->mem.offset <= (IS_8085() ? 255 : 0);
        /* At offset 0 the address only has to REACH DE, so take it from
           wherever it already is rather than routing it through HL first:
           a DE-resident base needs no move at all (and its belief survives —
           LHLX leaves DE alone), and a BC-resident one is `ld de,bc` (3B/18c)
           where going through HL would be `ld hl,bc; ex de,hl; ld hl,(de)`
           (4B/22c). Only when HL does not already hold the base, which is the
           cheapest case of all. */
        /* Each LHLX exit commits through commit_hl_result: a DE-homed dst takes
           the word with one `ex de,hl` where its readers look for it. */
        if (lhlx_deref && op->mem.offset == 0 && !hl_has(op->mem.base)) {
            if (de_has(op->mem.base)) {
                emit(out, "ld\thl,(de)");           /* DE already the address */
                commit_hl_result(out, f, op->dst);
                return 0;
            }
            if (bc_has(op->mem.base)) {
                emit(out, "ld\tde,bc");             /* address straight to DE */
                emit(out, "ld\thl,(de)");
                /* LHLX does not touch DE, so DE still holds the BASE — keep the
                   belief so a second field read off the same pointer inside this
                   block is a bare `ld hl,(de)`. */
                cache_de(op->mem.base);
                commit_hl_result(out, f, op->dst);
                return 0;
            }
        }
        /* Indirect: base vreg holds the address; load through it.
           Cache-aware: if HL already holds the base, skip the load.
           Common after a post-inc save (`old = data`, then deref). */
        /* [SYMADDR_DEREF] A rematerialisable `&symbol` base folds the field
           offset into the address (`ld hl,_sym+K`) instead of materialising the
           base and adding — 3 bytes for what was 7. Returns the offset still
           owed; 0 means it folded and the add below is skipped. Not on the LHLX
           path, which reaches the field with its own `ld de,hl+n`. */
        int mem_off = op->mem.offset;
        if (!hl_has(op->mem.base)) {
            if (lhlx_deref)
                load_to_hl(out, f, op->mem.base);
            else
                mem_off = load_to_hl_fold_off(out, f, op->mem.base, mem_off);
        } else {
            ss_note_cache_read(f, op->mem.base);
        }
        if (lhlx_deref) {
            if (op->mem.offset == 0) {
                emit_ex_de_hl(out);             /* DE = the address */
                emit(out, "ld\thl,(de)");           /* HL = the word */
                cache_de(op->mem.base);             /* DE still holds the base */
            } else {
                emit(out, "ld\tde,hl+%d", op->mem.offset);
                emit(out, "ld\thl,(de)");           /* HL = the word */
                invalidate_de_cache();              /* DE = base+n, not a vreg */
            }
            commit_hl_result(out, f, op->dst);
            return 0;
        }
        /* Rabbit reads a word at HL+d into HL in one instruction, leaving A and
           DE alone. d is a signed byte. */
        int rab_ind = IS_RABBIT() && dst_w == 2 && !lhlx_deref
            && !opt_disabled("rabbit-hl-ind")
            && mem_off >= -128 && mem_off <= 127
            && (!vreg_in_pr_de(f, op->dst) || mem_off != 0)
            && !rab_rmw_walk(op, mem_off);
        if (rab_ind) {
            /* the load below needs no address adjustment */
        } else
        /* Word DE-home active: reach the field offset DE-clean (DE = home
           accumulator, BC = stepped base, neither free as scratch). A is
           free (the load below clobbers it). Any offset (A-add is
           constant-size), so no struct-size cap. */
        if (g_hc.home_is_word && dst_w == 2 && op->dst != g_hc.func_whome
            && mem_off > 3) {
            emit_pair_add_de_clean(out, "hl", "l", "h", mem_off,
                                   L.rs.a < 0);
        } else {
            /* Width 4 can't clobber DE (needed for the high half) —
               scratch through BC; widths 1/2 use DE. Small offsets
               become inc/dec hl chains. */
            emit_hl_add_offset(out, mem_off, dst_w == 4, 0);
        }
        if (dst_w == 1) {
            /* Byte load into A. If dst is dead-after-next (the
               common `b = *p; foo((int)b)` shape via CONV), keep
               the byte in A and let the CONV's load_byte_to_a
               become a cache hit. cache_a is set; invalidate
               HL/DE since the address load clobbered them. */
            emit(out, "ld\ta,(hl)");
            /* offset==0: HL still holds the base pointer. Keep that belief so a
               deref-STORE to the same base (a byte RMW `*p op= k`) reuses HL
               instead of reloading it (`ld hl,(ix+d)` / `pop hl;push hl` re-peek).
               commit_a_byte below invalidates rs.hl if it clobbers HL (sp-mode
               byte store), and a later step of the base (p++) invalidates it via
               the gpderef/poststep paths — so the stale-base hazard is covered.
               offset!=0 leaves HL=base+off, not the base, so drop the belief. */
            if (op->mem.offset == 0 && op->mem.base >= 0)
                cache_hl(op->mem.base);
            else
                invalidate_hl_cache();
            commit_a_byte(out, f, op->dst);
        } else if (dst_w == 4) {
            /* Long load: 4 bytes from (hl) into DEHL (DE=high, HL=low). */
            const Op *sw = bswap_of_load(f, op);
            if (sw) {
                /* The next op is this load's byte reverse and nothing else reads
                   the load: read the bytes straight into D, E, H, L in address
                   order. The reverse is done and the load never exists. */
                emit(out, "ld\td,(hl)");
                emit(out, "inc\thl");
                emit(out, "ld\te,(hl)");
                emit(out, "inc\thl");
                emit(out, "ld\ta,(hl+)");
                emit(out, "ld\tl,(hl)");
                emit(out, "ld\th,a");
                invalidate_a_cache();
                invalidate_hl_bc();
                /* The load itself is never defined: say so, so its frame slot
                   counts as unused. */
                note_wide_def(op->dst);
                note_wide_noslot(op->dst);
                store_dehl_finalize(out, f, sw->dst);
                L.la.cur_skip_next_op = 1;      /* the BSWAP is done */
                return 0;
            }
            if (IS_GBZ80()) {
                /* gbz80 only emulates `ex de,hl` (808x has native XCHG).
                   Load the low word straight into BC, the high word into DE,
                   then mirror BC into HL — reaching DE=high/HL=low with
                   BC=low (the DEHL cache invariant) already set, no ex. */
                load_byte_adv(out, "c", 0);     /* C = byte 0 */
                load_byte_adv(out, "b", 0);     /* B = byte 1  (BC = LOW) */
                load_byte_adv(out, "e", 0);     /* E = byte 2 */
                load_byte_adv(out, "d", 1);     /* D = byte 3  (DE = HIGH) */
                emit_bc_to_hl(out);         /* HL = LOW */
            } else if (c_opt_code_size && !opt_disabled("size-glong")) {
                /* l_glong: DE = high, HL = low, A clobbered, BC untouched. */
                emit_c(out, CLOB_HL, "call\tl_glong");
            } else if (IS_EZ80() && !opt_disabled("ez80-long-ihl")) {
                /* ez80: both words straight from (hl); HL is read by the last
                   load, so DE takes the low word first. DE = high, HL = low. */
                emit(out, "ld\tde,(hl)");
                emit(out, "inc\thl");
                emit(out, "inc\thl");
                emit(out, "ld\thl,(hl)");
                emit_ex_de_hl(out);
                invalidate_a_cache();
            } else {
                emit(out, "ld\te,(hl)");        /* E = byte 0 */
                emit(out, "inc\thl");
                emit(out, "ld\td,(hl)");        /* D = byte 1 */
                emit(out, "inc\thl");
                emit(out, "ld\ta,(hl+)");        /* A = byte 2 */
                emit(out, "ld\th,(hl)");        /* H = byte 3 */
                emit(out, "ld\tl,a");           /* HL = bytes 2,3 = HIGH */
                emit_ex_de_hl(out);         /* DEHL: DE=HIGH, HL=LOW */
            }
            store_dehl_finalize(out, f, op->dst);
        } else {
            /* PR_DE dst: same byte sequence but writes E/D, no
               spill. HL becomes scratch (slot+1, untracked). */
            /* A DE-homed temp whose one reader is the very next swapped compare
               (`a > b` subtracts a from b: b must sit in HL) is loaded into HL and
               left there; the compare's swap loader takes it from HL. Landing it in
               DE costs an `ex de,hl` to get it back. */
            int hl_for_cmp = 0;
            if (vreg_in_pr_de(f, op->dst) && !opt_disabled("ld-mem-hl-cmp")
                && !(g_hc.home_is_word && op->dst == g_hc.func_whome)
                && !de_has(op->dst) && cur_bb && cur_op_idx >= 0
                && cur_op_idx + 1 < cur_bb->n_ops
                && vreg_use_count_fn(f, op->dst) == 1) {
                const Op *nx = &cur_bb->ops[cur_op_idx + 1];
                hl_for_cmp = (nx->kind == IR_CMP_GT || nx->kind == IR_CMP_LE
                              || nx->kind == IR_CMP_UGT || nx->kind == IR_CMP_ULE)
                          && nx->src[1] == op->dst && nx->src[0] != op->dst
                          && nx->src[0] >= 0 && f->vregs[op->dst].width == 2;
            }
            if (vreg_in_pr_de(f, op->dst) && !hl_for_cmp) {
                if (rab_ind) {
                    emit(out, "ld\thl,(hl%+d)", mem_off);
                    emit_ex_de_hl(out);          /* DE = the word */
                    invalidate_a_cache();
                } else if (IS_EZ80()) {
                    emit(out, "ld\tde,(hl)");   /* ez80: DE = *HL */
                } else {
                    emit(out, "ld\ta,(hl+)");
                    emit(out, "ld\td,(hl)");
                    emit(out, "ld\te,a");
                }
                invalidate_hl_cache();
                cache_de(op->dst);
                return 0;
            }
            if (rab_ind) {
                emit(out, "ld\thl,(hl%+d)", mem_off);
                /* A is untouched, but a copt rule may turn this into the byte
                   walk, which is not. */
                invalidate_a_cache();
            } else if (IS_EZ80()) {
                emit(out, "ld\thl,(hl)");        /* ez80: HL = *HL */
            } else {
                emit(out, "ld\ta,(hl+)");
                emit(out, "ld\th,(hl)");
                emit(out, "ld\tl,a");
            }
            /* HL holds loaded value. Use spill_and_swap_unless_dead
               to optionally skip the frame write. */
            if (hl_for_cmp) {
                cache_hl(op->dst);
                g_def_vreg = op->dst; g_def_epoch = g_de_epoch;
            } else {
                commit_hl_word(out, f, op->dst);
            }
        }
        return 0;
    }
    fprintf(stderr, "ir_lower: IR_LD_MEM kind %d not yet supported\n",
            (int)op->mem.kind);
    return -1;
}

/* Store a folded constant (const_fold set src[0]=-1) of `w` bytes little-endian
   at (HL), walking HL to base+w-1 (caller invalidates the HL cache). On gbz80 an
   all-equal-byte value (e.g. 0 / 0L) loads A once and stores via `ld (hl+),a`
   (cheaper than repeated `ld (hl),n`). Shared by the MEM_VREG and MEM_SYM folded
   paths; w is 1/2/4 (long) — never a float/double (const_fold gates elem). */
static void emit_folded_imm_store(FILE *out, int w, uint32_t v)
{
    if (IS_GBZ80() && w >= 2) {
        int same = 1;
        for (int i = 1; i < w; i++)
            if (((v >> (8 * i)) & 0xff) != (v & 0xff)) { same = 0; break; }
        if (same) {
            emit(out, "ld\ta,%d", (int)(v & 0xff));
            for (int i = 0; i < w - 1; i++) emit(out, "ld\t(hl+),a");
            emit(out, "ld\t(hl),a");
            invalidate_a_cache();
            return;
        }
    }
    for (int i = 0; i < w; i++) {
        emit(out, "ld\t(hl),%d", (int)((v >> (8 * i)) & 0xff));
        if (i < w - 1) emit(out, "inc\thl");
    }
}

/* May ir_opt_const_fold rewrite a constant store of `width` bytes into the
   immediate form? Byte (`ld (hl),n`) exists and wins on EVERY target (drops the
   value register — no A/E clobber, no DE-cache invalidation — and is compact),
   so it always fires. Word (`ld (hl),lo; inc hl; ld (hl),hi`, leaving PR_DE
   free) is only a win where the register path isn't already cheap: excludes
   ez80/kc160 (native ld (ix+d),rr + cheap slot reloads), Rabbit, and 8085 (SHLX
   `ld (de),hl` stores a word in one op). Consulted before the fold, so non-listed
   targets never see the word imm form (their word-store codegen is unchanged). */
int ir_cpu_const_store_ok(int width)
{
    if (width == 1) return 1;                       /* byte: everywhere */
    return !IS_RABBIT() && !IS_EZ80() && !IS_KC160() && !IS_8085();
}

/* DE-clean write-back store for an in-place array transform inside a word
   DE-home loop (`a[i] = f(s)`): the address goes to HL (BC-resident or
   rematerialised base + const offset, computed DE/BC-clean), and the value is
   written from the home (E/D) or its coherent spill slot (via A) — never staged
   through DE. Keeps the running sum resident across the write-back. Guarded by
   de_home_clean_store_ok (mirrors this exactly for op_de_clean). Returns 1 when
   emitted. */
static int try_de_home_clean_store(FILE *out, Func *f, const Op *op)
{
    if (!de_home_clean_store_ok(f, op)) return 0;
    int v = op->src[0];
    int base = op->mem.base;
    /* Address → HL, DE- and BC-clean. */
    if (vreg_in_pr_bc(f, base))
        emit(out, "ld\thl,bc");
    else if (!emit_remat_word(out, f, base, "hl"))
        return 0;                                  /* remat failed — leave to generic */
    emit_hl_add_offset(out, op->mem.offset, 0, 1);  /* avoid_bc → keeps DE and BC */
    /* Value bytes → (hl), (hl+1). */
    if (v == g_hc.func_whome) {
        emit(out, "ld\t(hl),e");
        emit(out, "inc\thl");
        emit(out, "ld\t(hl),d");
    } else {
        int ix = slot_ix_off(f, v);
        ss_note_reload(f, v);                       /* force the producer's slot store */
        emit(out, "ld\ta,(%s%+d)", frame_reg(), ix);
        emit(out, "ld\t(hl),a");
        emit(out, "inc\thl");
        emit(out, "ld\ta,(%s%+d)", frame_reg(), ix + 1);
        emit(out, "ld\t(hl),a");
        invalidate_a_cache();
    }
    invalidate_hl_cache();                          /* HL walked past the base */
    return 1;
}

/* Fused masked write-back: `v = home <op> K; a[i] = v` collapsed into a single
   DE-clean store that reads the home from E/D, applies the constant op byte-wise
   through A, and stores to a BC/remat base + const offset — the masked value
   never rides HL. The preceding mask op emitted nothing (gen_bitop's fused-mask
   guard). Guarded by fused_mask_store_mask. Returns 1 when emitted. */
static int try_de_home_mask_store(FILE *out, Func *f, const Op *op)
{
    const Op *m = fused_mask_store_mask(f, op);
    if (!m) return 0;
    int base = op->mem.base;
    if (vreg_in_pr_bc(f, base))
        emit(out, "ld\thl,bc");
    else if (!emit_remat_word(out, f, base, "hl"))
        return 0;
    emit_hl_add_offset(out, op->mem.offset, 0, 1);   /* avoid_bc → keeps DE and BC */
    const char *mn = (m->kind == IR_AND) ? "and" : (m->kind == IR_OR) ? "or" : "xor";
    uint16_t K = (uint16_t)m->imm;
    uint8_t lo = (uint8_t)(K & 0xff), hi = (uint8_t)(K >> 8);
    uint8_t ident = (m->kind == IR_AND) ? 0xff : 0x00;
    int used_a = 0;
    if (lo == ident) {                               /* op is a no-op on this byte */
        emit(out, "ld\t(hl),e");
    } else {
        emit(out, "ld\ta,e");
        emit(out, "%s\t%u", mn, (unsigned)lo);
        emit(out, "ld\t(hl),a");
        used_a = 1;
    }
    emit(out, "inc\thl");
    if (hi == ident) {
        emit(out, "ld\t(hl),d");
    } else {
        emit(out, "ld\ta,d");
        emit(out, "%s\t%u", mn, (unsigned)hi);
        emit(out, "ld\t(hl),a");
        used_a = 1;
    }
    if (used_a) invalidate_a_cache();
    invalidate_hl_cache();
    return 1;
}

/* Lower one member of an IR-marked aggregate-store chain.  The first member
   establishes HL from the base; later members retain the address while the
   value is loaded, then advance HL from the previous field.  This is the IR
   equivalent of the spill/fusion shape copt obtains for sccz80, but it keeps
   the operation widths and legal stores in the normal CPU-specific lowerer. */
static int try_store_chain(FILE *out, Func *f, const Op *op)
{
    int long_end = -1;   /* where HL ends after a long store (ez80 pair stores move it less) */
    if (op->mem.chain == 1) {
        if (!cur_bb || cur_op_idx + 1 >= cur_bb->n_ops
            || cur_bb->ops[cur_op_idx + 1].kind != IR_ST_MEM
            || cur_bb->ops[cur_op_idx + 1].mem.chain != 2)
            return 0;
        if (f->vregs[op->src[0]].width != 2
            || op->mem.kind != IR_MEM_VREG)
            return 0;
        if (IS_8085() && op->mem.offset == 0) {
            load_to_de(out, f, op->mem.base);
            emit_sp(out, 2, "push\tde");
            load_to_hl(out, f, op->src[0]);
            emit_sp(out, -2, "pop\tde");
            emit(out, "ld\t(de),hl");
            emit(out, "inc\tde");
            emit(out, "inc\tde");
            invalidate_hl_cache();
            invalidate_de_cache();
            store_chain_base = op->mem.base;
            store_chain_hl_off = op->mem.offset + 2;
            store_chain_in_de = 1;
            return 1;
        }
        load_to_hl(out, f, op->src[0]);
        emit_ex_de_hl(out);
        /* ex de,hl swapped the registers, so swap the beliefs too: a base that
           was resident in DE is now in HL, and DE holds the value. Without this
           load_to_hl(base) sees "base in DE" and copies the value over it. */
        { int t = L.rs.hl; L.rs.hl = L.rs.de; L.rs.de = t; L.rs.dehl = -1; }
        load_to_hl(out, f, op->mem.base);
        emit_hl_add_offset(out, op->mem.offset, 1, 1);
        emit(out, "ld\t(hl),e");
        emit(out, "inc\thl");
        emit(out, "ld\t(hl),d");
        invalidate_hl_cache();
        store_chain_base = op->mem.base;
        store_chain_hl_off = op->mem.offset + 1;
        store_chain_in_de = 0;
        return 1;
    }

    if (op->mem.chain != 2 || store_chain_base != op->mem.base
        || op->mem.kind != IR_MEM_VREG)
        return 0;

    if (!store_chain_in_de)
        emit_hl_add_offset(out, op->mem.offset - store_chain_hl_off, 0, 0);
    if (f->vregs[op->src[0]].width == 2) {
        /* A value parked at TOS must be popped before anything else is
           pushed, so take it straight into the register the pointer is not in. */
        int parked = vreg_is_pr_stack(f, op->src[0]) && stack_parked(op->src[0]);
        if (parked && !store_chain_in_de) {
            load_to_de(out, f, op->src[0]);
            emit(out, "ld\t(hl),e");
            emit(out, "inc\thl");
            emit(out, "ld\t(hl),d");
        } else if (store_chain_in_de) {
            if (!parked) emit_sp(out, 2, "push\tde");
            load_to_hl(out, f, op->src[0]);
            if (!parked) emit_sp(out, -2, "pop\tde");
            emit(out, "ld\t(de),hl");
            emit(out, "inc\tde");
            emit(out, "inc\tde");
        } else {
            emit_sp(out, 2, "push\thl");
            load_to_hl(out, f, op->src[0]);
            emit_ex_de_hl(out);
            emit_sp(out, -2, "pop\thl");
            emit(out, "ld\t(hl),e");
            emit(out, "inc\thl");
            emit(out, "ld\t(hl),d");
        }
    } else if (f->vregs[op->src[0]].width == 4) {
        if (store_chain_in_de) {
            emit_sp(out, 2, "push\tde");
            load_to_dehl(out, f, op->src[0]);
            emit_sp(out, 2, "push\tde");
            emit_sp(out, 2, "push\thl");
            emit_sp(out, -2, "pop\thl");
            emit_sp(out, -2, "pop\tbc");
            emit_sp(out, -2, "pop\tde");
            emit(out, "ld\t(de),hl");
            emit(out, "inc\tde"); emit(out, "inc\tde");
            emit(out, "ld\thl,bc");
            emit(out, "ld\t(de),hl");
            emit(out, "inc\tde"); emit(out, "inc\tde");
        } else {
            emit_sp(out, 2, "push\thl");
            load_to_dehl(out, f, op->src[0]);
            emit_sp(out, 2, "push\tde");
            emit_sp(out, 2, "push\thl");
            emit_sp(out, -2, "pop\tbc");
            emit_sp(out, -2, "pop\tde");
            emit_sp(out, -2, "pop\thl");
            long_end = store_long_hl(out);
        }
    } else {
        store_chain_base = -1;
        store_chain_hl_off = -1;
        return 0;
    }
    invalidate_hl_cache();
    if (store_chain_in_de)
        store_chain_hl_off = op->mem.offset + f->vregs[op->src[0]].width;
    else if (long_end >= 0)
        store_chain_hl_off = op->mem.offset + long_end;
    else
        store_chain_hl_off = op->mem.offset + f->vregs[op->src[0]].width - 1;
    if (cur_op_idx + 1 >= cur_bb->n_ops
        || cur_bb->ops[cur_op_idx + 1].mem.chain != 2) {
        store_chain_base = -1;
        store_chain_hl_off = -1;
        store_chain_in_de = 0;
    }
    return 1;
}

/* Word store with the bytes in reverse order (a fused 16-bit byte swap, set by
   ir_opt_fuse_bswap_store): DE = value, HL = address, high byte first. */
static int gen_st_bswap16(FILE *out, Func *f, const Op *op)
{
    load_to_hl(out, f, op->src[0]);
    emit_ex_de_hl(out);                 /* DE = value */
    { int t = L.rs.hl; L.rs.hl = L.rs.de; L.rs.de = t; L.rs.dehl = -1; }
    if (op->mem.kind == IR_MEM_SYM) {
        hl_about_to_change(-1);
        if (op->mem.offset)
            emit(out, "ld\thl,%s%s%+d", ir_sym_prefix(op->mem.sym),
                 ir_sym_name(op->mem.sym), op->mem.offset);
        else
            emit(out, "ld\thl,%s%s", ir_sym_prefix(op->mem.sym),
                 ir_sym_name(op->mem.sym));
    } else {
        load_to_hl(out, f, op->mem.base);
        emit_hl_add_offset(out, op->mem.offset, 1, 1);
    }
    emit(out, "ld\t(hl),d");
    emit(out, "inc\thl");
    emit(out, "ld\t(hl),e");
    invalidate_hl_cache();
    invalidate_de_cache();
    return 0;
}

static int gen_st_mem(FILE *out, Func *f, const Op *op)
{
    if (op->mem.bswap16)
        return gen_st_bswap16(out, f, op);
    if (op->mem.chain && try_store_chain(out, f, op))
        return 0;
    /* Port write. Must come before every fold below: those all assume the
       destination is memory, and a port is not addressable. */
    if (op->mem.kind == IR_MEM_PORT) {
        /* Every port carries one byte (a `__banked` port only has a 16-bit address), so the value goes in
           A: skip the word in HL and the copy back to A. */
        if (op->src[0] >= 0 && !opt_disabled("port-byte-store")) {
            const char *ps = ir_sym_name(op->mem.sym);
            if (f->vregs[op->src[0]].width == 1) load_byte_to_a(out, f, op->src[0]);
            else load_byte_half_to_a(out, f, op->src[0], 0);
            if (IS_RABBIT()) {
                emit(out, "%s\tld\t(_%s),a", rabbit_io_prefix(op), ps);
                if (c_cpu == CPU_R2KA) emit(out, "nop");
            } else if (IS_GBZ80()) {
                emit(out, "ldh\t(_%s),a", ps);
            } else if (op->mem.port->kind == IR_PORT_KIND_8) {
                if (c_cpu == CPU_Z180 || IS_EZ80()) emit(out, "out0\t(_%s),a", ps);
                else                                emit(out, "out\t(_%s),a", ps);
            } else {
                /* The address goes in BC: keep a value homed there. */
                int bcs = bc_any_home_live_across_here(f);
                if (bcs) emit(out, "push\tbc");
                emit(out, "ld\tbc,_%s", ps);
                emit(out, "out\t(c),a");
                if (bcs) emit(out, "pop\tbc");
                else     invalidate_bc_cache();
            }
            return 0;
        }
        if (op->src[0] < 0) {
            hl_about_to_change(-1);
            emit(out, "ld\thl,%d", (int)(op->imm & 0xffff));
        } else {
            load_to_hl(out, f, op->src[0]);
        }
        {
            int w16 = op->mem.port->kind == IR_PORT_KIND_16 && !IS_RABBIT() && !IS_GBZ80();
            int bcs = w16 && bc_any_home_live_across_here(f);
            if (bcs) emit(out, "push\tbc");
            gen_port_out(out, op);
            if (bcs) emit(out, "pop\tbc");
            else if (w16) invalidate_bc_cache();   /* the 16-bit form loaded BC */
        }
        return 0;
    }
    /* Store through a base that is a rematerialisable symbol-address constant
       (`t = &sym; *t = v`): fold to the DIRECT absolute store `ld (sym+off),hl`
       (the MEM_SYM path below), skipping the base-pointer load AND the HL→DE
       value shuffle (`ex de,hl; ld hl,dst; ld (hl),e; inc hl; ld (hl),d` → one
       `ld (sym),hl`). Excludes post-step (no pointer to step) and banked syms.

       ALSO excludes an IR_PR_STACK base. That home parks the address with a
       `push` at its def and consumes it with the `pop` inside load_to_hl at its
       single use; taking the absolute shortcut skips the load, so the pushed
       word is never popped and the frame is corrupted from there on. Falling
       through to the normal path costs the base load and stays balanced.
       Latent until ir_opt_sym_deref_fold started folding the LOAD half of a
       `sym.field++` RMW, which dropped the base from two uses to one — and one
       use is exactly the condition for PR_STACK. */
    if (op->mem.kind == IR_MEM_VREG && op->mem.base >= 0 && op->src[0] >= 0
        && !op->mem.post_step
        && !vreg_is_pr_stack(f, op->mem.base)
        && g_hc.remat_def && op->mem.base < f->n_vregs
        && g_hc.remat_def[op->mem.base]
        && g_hc.remat_def[op->mem.base]->kind == IR_LD_SYM
        && g_hc.remat_def[op->mem.base]->mem.sym
        && !ns_sym_bails(g_hc.remat_def[op->mem.base]->mem.sym)) {
        const Op *sd = g_hc.remat_def[op->mem.base];
        Op syn = *op;
        syn.mem.kind = IR_MEM_SYM;
        syn.mem.sym = sd->mem.sym;
        syn.mem.offset = sd->mem.offset + op->mem.offset;
        return gen_st_mem(out, f, &syn);
    }
    emit_ns_switch(out, mem_bank_fn(&op->mem));   /* __addressmod: page in */
    if (try_de_home_mask_store(out, f, op))
        return 0;
    if (try_de_home_clean_store(out, f, op))
        return 0;
    if (op->mem.kind == IR_MEM_VREG && op->mem.elem == KIND_CPTR
        && op->src[0] >= 0 && f->vregs[op->src[0]].width == 4
        && !op->mem.post_step && op->mem.base >= 0) {
        /* __far pointer VALUE through a pointer (`*pp = fp`, `a[i] = fp`):
           three bytes in memory. Writing the fourth DEHL byte would overwrite
           the next array element or struct member. The value is staged on the
           stack so DEHL is free for the address; BC carries each pair. */
        load_to_dehl(out, f, op->src[0]);
        if (vreg_is_pr_stack(f, op->mem.base)) {
            /* The base waits on TOS; staging the value there would bury it. */
            emit_hl_to_bc(out);                /* BC = offset */
            load_to_hl(out, f, op->mem.base);  /* pops the base */
            emit_hl_add_offset(out, op->mem.offset, 0, 1);
            emit(out, "ld\t(hl),c");
            emit(out, "inc\thl");
            emit(out, "ld\t(hl),b");
            emit(out, "inc\thl");
            emit(out, "ld\t(hl),e");
            invalidate_hl_bc();
            return 0;
        }
        emit(out, "push\tde");                /* bank (E) */
        emit(out, "push\thl");                /* offset */
        load_to_hl_adj(out, f, op->mem.base, 4);
        emit_hl_add_offset(out, op->mem.offset, 1, 1);
        emit(out, "pop\tbc");                 /* BC = offset */
        emit(out, "ld\t(hl),c");
        emit(out, "inc\thl");
        emit(out, "ld\t(hl),b");
        emit(out, "inc\thl");
        emit(out, "pop\tbc");                 /* C = bank */
        emit(out, "ld\t(hl),c");
        invalidate_hl_bc();
        return 0;
    }
    if (op->src[0] >= 0 && f->vregs[op->src[0]].width > 4) {
        /* Wide double store: dload(src)→FA, address into HL, dstore. */
        if (*wide_acc_cell(f, op->src[0]) != op->src[0]) {
            emit_acc_slot_addr(out, f, op->src[0], 0);
            /* HL no longer holds what it did: it may have held the store's
               address, which would then not be reloaded. */
            emit_c(out, CLOB_HL, "call\t%s", acc_prim(f, op->src[0], "load"));
        }
        if (op->mem.kind == IR_MEM_SYM) {
            if (op->mem.offset)
                emit(out, "ld\thl,_%s+%d", ir_sym_name(op->mem.sym), op->mem.offset);
            else
                emit(out, "ld\thl,_%s", ir_sym_name(op->mem.sym));
        } else {
            load_to_hl(out, f, op->mem.base);
            emit_hl_add_offset(out, op->mem.offset, 0, 0);  /* base+off (DE free) */
        }
        emit_acc_store_hl(out, f, op->src[0]);
        invalidate_hl_bc();          /* clears both wide-acc cells */
        return 0;
    }
    if (op->mem.kind == IR_MEM_SYM) {
        /* Constant value folded into op->imm (const_fold marks src[0]=-1 on a
           MEM_VREG store; a later pass may fold its &sym+const base into this
           MEM_SYM form, carrying the marker along). Store the immediate direct
           — width from mem.elem, NOT the (now absent) value vreg. */
        if (op->src[0] < 0) {
            int w = kind_scalar_width(op->mem.elem);
            const char *s = ir_sym_name(op->mem.sym);
            int off = op->mem.offset;
            int walked = 0;
            if (L.hla_on && L.hla_sym == op->mem.sym && !opt_disabled("sym-addr-walk")) {
                int d = off - L.hla_off;
                if (d >= -2 && d <= 2) {
                    for (int i = 0; i < d; i++) emit(out, "inc\thl");
                    for (int i = 0; i > d; i--) emit(out, "dec\thl");
                    walked = 1;
                }
            }
            if (!walked) {
                if (off) emit(out, "ld\thl,_%s+%d", s, off);
                else     emit(out, "ld\thl,_%s", s);
            }
            emit_folded_imm_store(out, w, (uint32_t)op->imm);
            invalidate_hl_cache();
            if (!IS_GBZ80() && !op->mem.volatile_) {
                L.hla_on = 1; L.hla_sym = op->mem.sym; L.hla_off = off + w - 1;
            }
            return 0;
        }
        int src_w = (op->src[0] >= 0)
                  ? f->vregs[op->src[0]].width : 2;
        if (src_w == 4) {
            /* Long store to a global. `ld (_sym),hl` writes the
               low half; `ld (_sym+2),de` writes the high half
               (else a long-typed global truncates to int). */
            load_to_dehl(out, f, op->src[0]);
            int off = op->mem.offset;
            const char *sym = ir_sym_name(op->mem.sym);
            if (IS_GBZ80()) {
                emit_gb_word_store_abs(out, sym, off, "l", "h");   /* low half */
                if (op->mem.elem == KIND_CPTR) {
                    /* __far ptr is 3 bytes: bank byte (E) only, never D. */
                    emit(out, "ld\ta,e");
                    emit(out, "ld\t(_%s+%d),a", sym, off + 2);
                    invalidate_a_cache();
                    return 0;
                }
                emit_gb_word_store_abs(out, sym, off + 2, "e", "d"); /* high */
                return 0;
            }
            if (off)
                emit(out, "ld\t(_%s+%d),hl", sym, off);
            else
                emit(out, "ld\t(_%s),hl", sym);
            if (op->mem.elem == KIND_CPTR) {
                /* __far pointer VALUE is 3 bytes in memory: write the
                   bank byte (E) only, never the 4th DEHL byte (D) — that
                   would clobber the adjacent global (sym+3). */
                emit(out, "ld\ta,e");
                emit(out, "ld\t(_%s+%d),a", sym, off + 2);
                invalidate_a_cache();
                return 0;
            }
            emit(out, "ld\t(_%s+%d),de", sym, off + 2);
            return 0;
        }
        if (src_w == 1 && kind_scalar_width(op->mem.elem) <= 1) {
            /* Byte store to a global. `ld a,r; ld (sym),a`. A width-1 vreg
               narrowed from a word def (`g = v & 255`) can still be stored to
               a WORD global; that must take the word path below, which
               zero-extends the byte (a store is a wide reader). */
            load_byte_to_a(out, f, op->src[0]);
            if (L.hla_on && L.hla_sym == op->mem.sym && L.hla_off == op->mem.offset
                && !op->mem.volatile_ && !opt_disabled("rmw-hl")) {
                emit(out, "ld\t(hl),a");    /* HL still holds the address */
                invalidate_hl_cache();
                return 0;
            }
            if (op->mem.offset)
                emit(out, "ld\t(_%s+%d),a",
                     ir_sym_name(op->mem.sym), op->mem.offset);
            else
                emit(out, "ld\t(_%s),a", ir_sym_name(op->mem.sym));
            return 0;
        }
        if (IS_GBZ80() && emit_gb_const_word_store(out, f, op->src[0],
                                                   ir_sym_name(op->mem.sym),
                                                   op->mem.offset))
            return 0;
        load_to_hl(out, f, op->src[0]);
        if (IS_GBZ80())
            emit_gb_word_store_abs(out, ir_sym_name(op->mem.sym),
                                   op->mem.offset, "l", "h");
        else if (op->mem.offset)
            emit(out, "ld\t(_%s+%d),hl",
                 ir_sym_name(op->mem.sym), op->mem.offset);
        else
            emit(out, "ld\t(_%s),hl", ir_sym_name(op->mem.sym));
        return 0;
    }
    if (op->mem.kind == IR_MEM_VREG) {
        /* Frame store at a known displacement — the mirror of the load above:
           write through the frame register instead of building the address. */
        if (op->src[0] >= 0 && op->mem.post_step == 0 && !mem_bank_fn(&op->mem)) {
            int _w = kind_scalar_width(op->mem.elem);
            int _ofs, _slot = frame_slot_of(f, op, &_ofs);
            if (_slot >= 0 && _w == 1) {
                int disp = frame_ix_disp(f, op, 1);
                if (disp != FRAME_IX_NONE) {
                    load_byte_to_a(out, f, op->src[0]);
                    emit(out, "ld\t(%s%+d),a%s", frame_reg(), disp,
                         mem_vol_stamp(op));
                    frame_store_drops_beliefs(_slot);
                    return 0;
                }
            }
            /* Test the addressing form BEFORE loading the value — falling
               through with it already in HL only makes the generic path
               reload it. */
            if (_slot >= 0 && _w == 2 && frame_direct_ok(f, _slot, _ofs, 2)) {
                load_to_hl(out, f, op->src[0]);
                if (emit_frame_word_store(out, f, _slot, _ofs,
                                          mem_vol_stamp(op))) {
                    frame_store_drops_beliefs(_slot);
                    return 0;
                }
            }
            /* [idx-deref] Mirror of the load rung: the base is already in
               IX/IY, so write the field at a displacement. Byte goes through
               A; a word writes both halves from HL. As above, the addressing
               form is tested BEFORE the value is loaded — falling through with
               it in hand only makes the generic path reload it. */
            {
                const char *ixr = idx_deref_reg(f, op, _w);
                if (ixr && _w == 1) {
                    load_byte_to_a(out, f, op->src[0]);
                    emit(out, "ld\t(%s%+d),a%s", ixr, op->mem.offset,
                         mem_vol_stamp(op));
                    return 0;
                }
                if (ixr && _w == 2) {
                    load_to_hl(out, f, op->src[0]);
                    emit(out, "ld\t(%s%+d),hl%s", ixr, op->mem.offset,
                         mem_vol_stamp(op));
                    return 0;
                }
            }
        }
        /* Constant value folded into op->imm by ir_opt_const_fold. Store the
           immediate straight to memory — no value register, no A/E clobber, no
           DE-cache drop (leaves PR_DE free). Width (1/2/4) from mem.elem. */
        if (op->src[0] < 0) {
            int w = kind_scalar_width(op->mem.elem);
            /* [frame-imm] A frame byte or word in IX range: `ld (ix+d),n`. */
            int _ofs, _slot = frame_slot_of(f, op, &_ofs);
            if (_slot >= 0 && (w == 1 || w == 2) && !op->mem.post_step
                && !mem_bank_fn(&op->mem) && !opt_disabled("frame-imm")) {
                int disp = frame_ix_disp(f, op, w);
                if (disp != FRAME_IX_NONE) {
                    for (int i = 0; i < w; i++)
                        emit(out, "ld\t(%s%+d),%d%s", frame_reg(), disp + i,
                             (int)((op->imm >> (8 * i)) & 0xff), mem_vol_stamp(op));
                    frame_store_drops_beliefs(_slot);
                    return 0;
                }
            }
            /* Base is `&global`: same address walk as the MEM_SYM store. */
            const Op *brd = (g_hc.remat_def && op->mem.base >= 0
                             && op->mem.base < f->n_vregs)
                          ? g_hc.remat_def[op->mem.base] : NULL;
            if (brd && brd->kind == IR_LD_SYM && brd->mem.sym && !brd->mem.bank_fn
                && !IS_GBZ80() && !op->mem.volatile_
                && !opt_disabled("sym-addr-walk")) {
                int off = brd->mem.offset + op->mem.offset;
                if (hl_has(op->mem.base)) {      /* HL already holds the base */
                    ss_note_cache_read(f, op->mem.base);
                    L.hla_on = 1; L.hla_sym = brd->mem.sym; L.hla_off = brd->mem.offset;
                }
                const char *pfx = ir_sym_prefix(brd->mem.sym);
                const char *sn = ir_sym_name(brd->mem.sym);
                int walked = 0;
                if (L.hla_on && L.hla_sym == brd->mem.sym) {
                    int d = off - L.hla_off;
                    if (d >= -2 && d <= 2) {
                        for (int i = 0; i < d; i++) emit(out, "inc\thl");
                        for (int i = 0; i > d; i--) emit(out, "dec\thl");
                        walked = 1;
                    }
                }
                if (!walked) {
                    hl_about_to_change(-1);
                    if (off) emit(out, "ld\thl,%s%s%+d", pfx, sn, off);
                    else     emit(out, "ld\thl,%s%s", pfx, sn);
                }
                emit_folded_imm_store(out, w, (uint32_t)op->imm);
                invalidate_hl_cache();
                L.hla_on = 1; L.hla_sym = brd->mem.sym; L.hla_off = off + w - 1;
                return 0;
            }
            /* [idx-deref] An index-homed base takes the immediate at a
               displacement: `ld (ix+d),n` per byte, no address in HL. */
            if (op->mem.kind == IR_MEM_VREG && (w == 1 || w == 2)) {
                const char *ixr = idx_deref_reg(f, op, w);
                if (ixr) {
                    uint32_t v = (uint32_t)op->imm;
                    for (int i = 0; i < w; i++)
                        emit(out, "ld\t(%s%+d),%d%s", ixr, op->mem.offset + i,
                             (int)((v >> (8 * i)) & 0xff), mem_vol_stamp(op));
                    return 0;
                }
            }
            /* A constant byte through a BC/DE-resident pointer: `ld a,K; ld (bc),a`
               (3 bytes) beats copying the pointer into HL for `ld (hl),K` (4). It
               leaves the pointer pair and HL alone. Not when HL already holds it. */
            if (w == 1 && op->mem.offset == 0 && !op->mem.post_step
                && !op->mem.volatile_ && !hl_has(op->mem.base) && !opt_disabled("st-imm-gp")
                && (vreg_in_pr_bc(f, op->mem.base) || vreg_in_pr_de(f, op->mem.base))) {
                int in_bc = vreg_in_pr_bc(f, op->mem.base);
                emit(out, "ld\ta,%d", (int)((uint32_t)op->imm & 0xff));
                invalidate_a_cache();
                emit(out, in_bc ? "ld\t(bc),a" : "ld\t(de),a");
                return 0;
            }
            load_to_hl(out, f, op->mem.base);
            emit_hl_add_offset(out, op->mem.offset, 1, 1);  /* use BC scratch → keep DE */
            emit_folded_imm_store(out, w, (uint32_t)op->imm);
            if (w > 1 || op->mem.offset != 0)
                invalidate_hl_cache();
            return 0;
        }
        /* Indirect store: load value (DE), load address (HL), store. */
        int src_w = f->vregs[op->src[0]].width;
        /* A width-1 vreg narrowed from a word def (`t[i] = (v & 255)`, the
           value still width 1 after ir_opt_narrow_byte) can be stored to a
           WORD element. Every wide reader zero-extends the byte, and a store
           is one: only a byte-sized destination may take a byte store. */
        int dst_byte = kind_scalar_width(op->mem.elem) <= 1;
        if (src_w == 1 && dst_byte && cur_bb && cur_op_idx > 0
            && trunc_fused == &cur_bb->ops[cur_op_idx - 1]) {
            if (vreg_in_pr_de(f, op->mem.base) && !hl_has(op->mem.base)) {
                emit(out, "ld\ta,c");               /* the DE pointer home: HL and DE stay */
                invalidate_a_cache();
                emit(out, "ld\t(de),a");
                return 0;
            }
            load_to_hl(out, f, op->mem.base);
            emit(out, "ld\t(hl),c");
            return 0;
        }
        if (src_w == 1 && dst_byte) {
            /* Byte store through a BC/DE-resident pointer, no offset: the z80
               stores A directly via (bc)/(de), so a walking char* dst homed in
               BC/DE need not be copied into HL. Value goes through A (no E-stash
               — for a DE base, E *is* the pointer low half). Leaves the pointer
               pair and A intact. Mirror of the (bc)/(de) load in gen_ld_mem.
               */
            /* Post-step store (`*p++ = v`, fused by ir_match `stpp`,
               store the byte through p,
               then step p by ±1. mem.post_step is ±1 (stpp is byte INC/DEC). */
            int st_step = op->mem.post_step;   /* 0 = no post-step */
            /* A post-step store through a BC/DE-resident pointer MUST take the
               gp path (`ld (rp),a`): the fallback below stashes the byte in E,
               clobbering DE — which would break a live DE home. So for st_step
               the `!hl_has` guard (an optimisation for the plain store) is
               dropped; the gp store is valid regardless of HL, and stepping the
               register keeps the pointer coherent. This is what makes the store
               DE-clean, so op_de_clean can admit the region. */
            if (op->mem.offset == 0 && (!hl_has(op->mem.base) || st_step)
                && (vreg_in_pr_bc(f, op->mem.base) || vreg_in_pr_de(f, op->mem.base))) {
                int in_bc = vreg_in_pr_bc(f, op->mem.base);
                int hl_had_base = hl_has(op->mem.base);
                load_byte_to_a(out, f, op->src[0]);
                emit(out, in_bc ? "ld\t(bc),a" : "ld\t(de),a");
                if (st_step) {
                    emit(out, "%s\t%s", st_step > 0 ? "inc" : "dec",
                         in_bc ? "bc" : "de");
                    /* Pointer stepped: a stale HL value-cache of base is now
                       wrong (points one short). */
                    if (hl_had_base) invalidate_hl_cache();
                }
                return 0;
            }
            if (!(hl_has(op->mem.base) && !st_step && op->mem.offset == 0
                  && !opt_disabled("st-byte-nostash"))
                && byte_to_reg_direct(out, f, op->src[0], "e")) {
                /* the frame byte went straight into E: the stash is done */
                invalidate_de_cache();
                load_to_hl(out, f, op->mem.base);
                emit_hl_add_offset(out, op->mem.offset, 1, 1);
                emit(out, "ld\t(hl),e");
                if (st_step) {
                    emit(out, st_step > 0 ? "inc\thl" : "dec\thl");
                    commit_hl_word(out, f, op->mem.base);
                } else if (op->mem.offset != 0) {
                    invalidate_hl_cache();
                }
                return 0;
            }
            load_byte_to_a(out, f, op->src[0]);
            /* HL already holds the base: the byte stays in A. */
            if (hl_has(op->mem.base) && !st_step && op->mem.offset == 0
                && !opt_disabled("st-byte-nostash")) {
                emit(out, "ld\t(hl),a%s", mem_vol_stamp(op));
                invalidate_de_cache();     /* as the E stash did */
                return 0;
            }
            emit(out, "ld\te,a");           /* stash byte across HL load */
            /* E (DE's low half) is now the store value, NOT whatever vreg
               the DE cache believed it held (e.g. `arr[i]=v` after `&arr+i`
               left i in DE). Drop the belief, else the next read of that
               vreg picks up the store value. */
            invalidate_de_cache();
            load_to_hl(out, f, op->mem.base);
            emit_hl_add_offset(out, op->mem.offset, 1, 1);
            emit(out, "ld\t(hl),e");
            if (st_step) {
                /* Slot-backed base: HL = &(*p); step it and write the
                   bumped pointer back to p's slot (HL then holds p). */
                emit(out, st_step > 0 ? "inc\thl" : "dec\thl");
                commit_hl_word(out, f, op->mem.base);
            } else if (op->mem.offset != 0) {
                /* HL walked to base+offset — the cache claim on base is
                   stale for offset != 0 (a following [base+k] store would
                   inc-walk from the wrong position). */
                invalidate_hl_cache();
            }
        } else if (src_w == 4) {
            int small_off = (op->mem.offset >= -3 && op->mem.offset <= 3);
            /* a value read in place (wide-mem) or with a dropped slot has
               no slot to copy from */
            int src_slotted = f->vreg_to_phys
                && !(f->vregs[op->src[0]].flags
                     & (IR_VREG_NO_SLOT | IR_VREG_SLOT_UNUSED))
                && (ir_home_at(f, op->src[0]) == IR_PR_SPILL
                    || (f->vregs[op->src[0]].flags & IR_VREG_PARAM));
            if (dehl_has(op->src[0]) && small_off
                && !vreg_in_pr_bc(f, op->mem.base)) {
                /* DEHL cache hit: DE = high half, BC = low half — HL
                   is free for the address. Zero stack traffic. (PR_BC
                   bases excluded: their reload would clobber the low
                   half in BC. Small offsets only — a scratch-pair add
                   would clobber DE or BC.) */
                if (!hl_has(op->mem.base))
                    load_to_hl(out, f, op->mem.base);
                else
                    ss_note_cache_read(f, op->mem.base);
                emit_hl_add_offset(out, op->mem.offset, 0, 0); /* inc/dec only */
                (void)store_long_hl(out);
                invalidate_hl_cache();
                /* DE/BC untouched — the DEHL cache stays valid. */
            } else if (src_slotted && small_off) {
                /* Value lives in its slot: address into DE, then walk
                   the value bytes through A. No DEHL round-trip, no
                   stack staging. */
                load_to_de(out, f, op->mem.base);
                for (int i = 0; i < op->mem.offset; i++)
                    emit(out, "inc\tde");
                for (int i = 0; i > op->mem.offset; i--)
                    emit(out, "dec\tde");
                if (fp_active(f)
                    && fp_offset_fits(slot_ix_off(f, op->src[0]))
                    && fp_offset_fits(slot_ix_off(f, op->src[0]) + 3)) {
                    int vx = slot_ix_off(f, op->src[0]);
                    for (int i = 0; i < 4; i++) {
                        emit(out, "ld\ta,(%s%+d)", frame_reg(), vx + i);
                        emit(out, "ld\t(de),a");
                        if (i < 3) emit(out, "inc\tde");
                    }
                } else {
                    int voff = slot_sp_off(f, op->src[0]);
                    emit(out, "ld\thl,%d", voff);
                    emit(out, "add\thl,sp");
                    if (!(IS_808x() || IS_GBZ80()) && !opt_disabled("slot-long-ldir")) {
                        emit_block_copy(out, f, 4);
                    } else
                    for (int i = 0; i < 4; i++) {
                        emit(out, "ld\ta,(hl)");
                        emit(out, "ld\t(de),a");
                        if (i < 3) {
                            emit(out, "inc\thl");
                            emit(out, "inc\tde");
                        }
                    }
                    invalidate_hl_cache();
                }
                invalidate_de_cache();
            } else {
                /* Fallback (large offset / cache-miss): stage the value on
                   the stack to free DEHL for the address. sp shifts by 4 —
                   load_to_hl_adj compensates the mem.base offset. */
                load_to_dehl(out, f, op->src[0]);
                emit(out, "push\tde");          /* save HIGH half */
                emit(out, "push\thl");          /* save LOW half */
                load_to_hl_adj(out, f, op->mem.base, 4);
                emit_hl_add_offset(out, op->mem.offset, 1, 1);
                emit(out, "pop\tbc");           /* BC = LOW */
                if (IS_EZ80()) {
                    emit(out, "ld\t(hl),bc");   /* ez80: *HL = BC (HL preserved) */
                    emit(out, "inc\thl");
                    emit(out, "inc\thl");
                    emit(out, "pop\tbc");       /* BC = HIGH */
                    emit(out, "ld\t(hl),bc");
                } else {
                    emit(out, "ld\t(hl),c");
                    emit(out, "inc\thl");
                    emit(out, "ld\t(hl),b");
                    emit(out, "inc\thl");
                    emit(out, "pop\tbc");       /* BC = HIGH */
                    emit(out, "ld\t(hl),c");
                    emit(out, "inc\thl");
                    emit(out, "ld\t(hl),b");
                }
                invalidate_hl_bc();
            }
        } else {
            /* SHLX: `ld (de),hl` writes the word in ONE byte and leaves both
               registers intact, where the generic path below spends three on
               `ld (hl),e / inc hl / ld (hl),d` and ends with HL past the base.
               It wants the mirror arrangement of that path - address in DE,
               value in HL - so it fires exactly where the two already sit
               that way and nothing has to be moved. That is the shape the
               `ld hl,(de)` deref leaves behind, i.e. read-modify-write through
               a pointer.
               Offset 0 only: a nonzero one needs LDHI, which the VM1 lacks.
               The 8085 has SHLX as well and wants the same fold, but that is a
               change to shared codegen with its own gauntlet, so it is not
               made from here. */
            if (getenv("IR_SHLX_PROBE"))
                fprintf(stderr, "SHLX-cand off=%d step=%d base_bc=%d base_de=%d "
                        "base_hl=%d remat=%d val_hl=%d\n",
                        op->mem.offset, op->mem.post_step,
                        vreg_in_pr_bc(f, op->mem.base) || bc_has(op->mem.base),
                        de_has(op->mem.base), hl_has(op->mem.base),
                        vreg_is_remat(f, op->mem.base), hl_has(op->src[0]));
            int shlx_bc = vreg_in_pr_bc(f, op->mem.base) || bc_has(op->mem.base);
            int shlx_remat = vreg_is_remat(f, op->mem.base)
                          && !remat_word_clobbers_hl(f, op->mem.base);
            if (CPU_HAS_LD_IND_DE_HL() && !IS_8085()
                && op->mem.offset == 0 && op->mem.post_step == 0
                && op->mem.elem != KIND_CPTR && mem_bank_fn(&op->mem) == NULL
                && (shlx_bc || shlx_remat)) {
                /* The value goes to HL FIRST, then the address into DE by a
                   route that cannot touch HL: `ld de,bc` off a BC-resident
                   base, or `ld de,K` / `ld de,_sym` off a rematerialisable one
                   (the LEA form recomputes through HL, hence
                   remat_word_clobbers_hl). Ordering the other way round would
                   need load_to_hl to promise it leaves DE alone, which it does
                   not. 3B/20T against the generic 5B/29T. */
                load_to_hl(out, f, op->src[0]);
                /* The value load may have left DE alone - a read-modify-write
                   through the same pointer arrives here with the address still
                   there from the `ld hl,(de)` that read it - so ask before
                   re-materialising it. */
                if (!de_has(op->mem.base)) {
                    if (shlx_bc) emit(out, "ld\tde,bc");
                    else         emit_remat_word(out, f, op->mem.base, "de");
                    cache_de(op->mem.base);
                } else {
                    ss_note_cache_read(f, op->mem.base);
                }
                emit(out, "ld\t(de),hl");     /* both beliefs survive it */
                return 0;
            }
            /* [hl-carry inc1] Base already resident in HL: load the value
               STRAIGHT to DE (load_to_de preserves HL on the common fp/native
               paths) instead of load_to_hl(value)+ex de,hl (which clobbers the
               base in HL, forcing a reload). The following load_to_hl(base) then
               cache-hits and the redundant base reload is elided AT SOURCE — what
               copt's `ld hl,(slot);ex de,hl`→`ld de,(slot)` fold + #R4 recover
               post-hoc (and beyond copt's 3-line window). Self-correcting: if
               load_to_de DID clobber HL, the inc0 vemit tracker drops rs.hl (base
               is slot-backed = hlde_belief_droppable) and load_to_hl reloads it.
               Gated: needs the tracker active, and base recoverable. */
            if (hl_has(op->mem.base)
                && hlde_belief_droppable(op->mem.base)
                /* The VALUE must also be recoverable to DE without HL: base owns HL
                   here, so load_to_de(value) can't lean on an HL belief. If the
                   value is only reachable via HL (NO_SLOT, non-remat, not in DE/BC),
                   fall to the original path (load value to HL first) — else
                   load_to_de strands it. */
                && (hlde_belief_droppable(op->src[0])
                    || de_has(op->src[0]) || bc_has(op->src[0])
                    || (!opt_disabled("st-pop-de")
                        && vreg_is_pr_stack(f, op->src[0])
                        && stack_parked(op->src[0])))) {
                load_to_de(out, f, op->src[0]);        /* DE = value; base kept in HL */
                load_to_hl(out, f, op->mem.base);      /* elided if HL still = base */
            } else if (!hl_has(op->mem.base) && !de_has(op->mem.base)
                       && !hl_has(op->src[0]) && !vreg_is_pr_stack(f, op->src[0])
                       && L.pending_spill_v < 0 && !opt_disabled("st-word-de")
                       && (hlde_belief_droppable(op->mem.base)
                           || vreg_in_pr_bc(f, op->mem.base) || bc_has(op->mem.base)
                           || vreg_is_remat(f, op->mem.base))) {
                /* The base needs nothing in DE to reach HL, so the value goes
                   straight to DE (a native `ld de,(sp+n)` where there is one)
                   and the base follows into HL: no load into HL and `ex de,hl`. */
                load_to_de(out, f, op->src[0]);
                load_to_hl(out, f, op->mem.base);
            } else {
                load_to_hl(out, f, op->src[0]);
                emit_ex_de_hl(out);         /* DE = value */
                /* ex de,hl physically swaps HL<->DE, so the regcache beliefs must
                   swap too. Without this the stale rs.de (e.g. the base pointer,
                   when it arrived in DE — a call result) misleads the load_to_hl
                   below into `ld l,e; ld h,d`, copying the VALUE now in DE into HL
                   instead of the base — storing to a wild address. */
                { int t = L.rs.hl; L.rs.hl = L.rs.de; L.rs.de = t; L.rs.dehl = -1; }
                load_to_hl(out, f, op->mem.base);
            }
            emit_hl_add_offset(out, op->mem.offset, 1, 1);
            if (IS_EZ80()) {
                emit(out, "ld\t(hl),de");   /* ez80: *HL = DE */
            } else {
                emit(out, "ld\t(hl),e");
                emit(out, "inc\thl");
                emit(out, "ld\t(hl),d");
            }
            /* HL = base+offset(+1) — always past the cached base. */
            invalidate_hl_cache();
        }
        return 0;
    }
    fprintf(stderr, "ir_lower: IR_ST_MEM kind %d not yet supported\n",
            (int)op->mem.kind);
    return -1;
}

/* Word DE-home accumulate: `home = home + t` with the running sum riding DE.
   Lowers to `add hl,de; ex de,hl` — the addend goes to HL, the sum stays in
   DE — eliminating the per-iter `ld hl,(slot); add hl,de; ld (slot),hl`. If a
   prior DE-clobber dropped residency, reload the home into DE first (HL is not
   yet loaded, so the reload is free to use it). Returns 1 when handled. */
static int try_word_accumulate(FILE *out, Func *f, const Op *op)
{
    if (!is_word_accumulate(f, op)) return 0;
    int home = op->dst;
    int t = (op->src[0] == home) ? op->src[1] : op->src[0];
    if (!byte_home_holds(home)) {
        /* DE = home from its (coherent, because non-resident ⇒ flushed) slot.
           rehome preserves HL; the offset-fail fallback may clobber HL, but
           the addend is not loaded until after, so that is harmless. */
        if (!rehome_word_home(out, f))
            load_to_de(out, f, home);
    }
    load_to_hl(out, f, t);             /* HL = addend (preserves DE = home) */
    emit(out, "add\thl,de");           /* HL = home + t */
    emit_ex_de_hl(out);            /* DE = new home; HL = old home (junk) */
    invalidate_hl_cache();             /* drops HL/DE/A beliefs */
    cache_de(home);                    /* DE now holds the new home */
    byte_home_note(home);              /* residency (re)established */
    L.cur_de_byte_home_dirty = 1;        /* slot stale → flush before clobber/exit */
    return 1;                          /* handled */
}

/* Publish the DEHL cache after a byte-direct long op wrote its 4 result bytes.
   When dst was dead the bytes went to BC (low) + E/D — no slot store — so claim
   DEHL=dst but with DE INVALID: only the low half is register-backed here, and a
   downstream load_to_dehl hit recovers HL itself. When dst was live the result
   is in its slot, so flush the HL/BC caches. */
static void publish_bytewise_long_dst(int dst, int dst_dead)
{
    if (dst_dead) {
        hl_about_to_change(-1);
        L.rs.de = -1;
        L.rs.dehl = dst;
        L.rs.dehl_stale = 1;   /* bytes went to BC/ED, not the slot */
    } else {
        invalidate_hl_bc();
    }
}

/* A four-byte value may have no frame slot (wide-mem, a dropped dead slot): the
   byte-wise slot forms cannot name it. */
static int wide_slotless(const Func *f, int v)
{
    return v >= 0 && (f->vregs[v].flags & (IR_VREG_NO_SLOT | IR_VREG_SLOT_UNUSED)) != 0;
}

/* FP-mode byte-direct long op for a COMMUTATIVE ALU (ADD / AND / OR / XOR):
   one src comes from the DEHL cache (BC=low, DE=high — or HL=low when the
   producer advertised rs.hl), the other from (ix+d); walk the 4 bytes through
   A. op0/opN are the byte-0 / remaining-byte mnemonics: "add"/"adc" for ADD
   (the carry chain), or mnem/mnem for the logicals (no carry-in). ld a,/ld r,a
   preserve flags so the ADD carry survives across bytes. Returns 1 if it
   emitted the fastpath, 0 if the operands didn't fit (caller falls through). */
static int try_fp_bytewise_commutative(FILE *out, const Func *f, const Op *op,
                                       const char *op0, const char *opN)
{
    int from_dehl = -1, from_slot = -1;
    if (dehl_has(op->src[0]) && !dehl_has(op->src[1])) {
        from_dehl = op->src[0]; from_slot = op->src[1];
    } else if (dehl_has(op->src[1]) && !dehl_has(op->src[0])) {
        from_dehl = op->src[1]; from_slot = op->src[0];
    } else if (!dehl_has(op->src[0]) && !dehl_has(op->src[1])) {
        from_slot = op->src[1];
    }
    if (from_slot < 0) return 0;
    if (wide_slotless(f, from_slot) || (from_dehl < 0 && wide_slotless(f, op->src[0]))
        || (!L.la.cur_dst_dead && wide_slotless(f, op->dst)))
        return 0;
    int s1 = slot_ix_off(f, from_slot);
    int s0 = (from_dehl < 0) ? slot_ix_off(f, op->src[0]) : 0;
    int dd = L.la.cur_dst_dead ? 0 : slot_ix_off(f, op->dst);
    int srcs_ok = fp_offset_fits(s1) && fp_offset_fits(s1 + 3)
               && (from_dehl >= 0
                   || (fp_offset_fits(s0) && fp_offset_fits(s0 + 3)));
    int dst_ok = L.la.cur_dst_dead ? 1
               : (fp_offset_fits(dd) && fp_offset_fits(dd + 3));
    if (!(srcs_ok && dst_ok)) return 0;
    /* Prefer H/L for the low half when HL is advertised as holding from_dehl
       (the producer's cache_dehl_no_spill set rs.hl and skipped the `ld bc,hl`
       stash via cur_dehl_dst_no_bc_stash). Fall back to B/C for mid-chain
       consumers where rs.hl got reset by the previous byte-direct emit. */
    int use_hl = (from_dehl >= 0 && L.rs.hl == from_dehl);
    static const char *bc_byte[4] = { "c", "b", "e", "d" };
    static const char *hl_byte[4] = { "l", "h", "e", "d" };
    const char **sb = use_hl ? hl_byte : bc_byte;
    for (int i = 0; i < 4; i++) {
        if (from_dehl >= 0)
            emit(out, "ld\ta,%s", sb[i]);
        else
            emit(out, "ld\ta,(%s%+d)", frame_reg(), s0 + i);
        emit(out, "%s\ta,(%s%+d)", i == 0 ? op0 : opN, frame_reg(), s1 + i);
        if (L.la.cur_dst_dead)
            emit(out, "ld\t%s,a", bc_byte[i]);
        else
            emit(out, "ld\t(%s%+d),a", frame_reg(), dd + i);
    }
    publish_bytewise_long_dst(op->dst, L.la.cur_dst_dead);
    return 1;
}

/* ---- folded long operands ------------------------------------------------
   A single-use long that is only a re-indexing of a frame word/long — a
   zero-extend, or a constant shift by 8/16/24 — is not built. Its one user, the
   very next AND/OR/XOR/ADD/SUB, reads each byte of it where it lives:
       zero-extend of w       byte i = w[i] below w's width, else 0
       x >> 8k (logical)      byte i = x[i+k] while i+k < 4, else 0
       x >> 8k (arithmetic)   the same, else the sign of x (x[3] bit 7)
       x << 8k                byte i = x[i-k] from k up, else 0
   so no register work is done for the shift and nothing is staged in DEHL.
   The producer and the user both ask fold_plan, which depends only on state
   neither of them changes, so they always agree. */
typedef struct {
    int kind[4];          /* 0 zero, 1 memory, 2 sign of memory byte */
    int v[4];             /* source vreg */
    int b[4];             /* byte index in that vreg's slot */
} FoldBytes;

static int fold_bytes(const Func *f, const Op *prod, FoldBytes *fb)
{
    memset(fb, 0, sizeof *fb);
    if (prod->kind == IR_CONV_ZX) {
        int w = prod->src[0], ww = f->vregs[w].width;
        for (int i = 0; i < 4; i++)
            if (i < ww) { fb->kind[i] = 1; fb->v[i] = w; fb->b[i] = i; }
        return 1;
    }
    if (prod->src[1] >= 0) return 0;
    int cnt = (int)(prod->imm & 0x1f), k = cnt / 8, s = prod->src[0];
    int arith = (prod->kind == IR_SHR && (prod->imm & IR_SHR_ARITH));
    if (cnt % 8 || k < 1 || k > 3) return 0;
    for (int i = 0; i < 4; i++) {
        if (prod->kind == IR_SHR) {
            if (i + k < 4) { fb->kind[i] = 1; fb->v[i] = s; fb->b[i] = i + k; }
            else if (arith) { fb->kind[i] = 2; fb->v[i] = s; fb->b[i] = 3; }
        } else if (prod->kind == IR_SHL) {
            if (i >= k) { fb->kind[i] = 1; fb->v[i] = s; fb->b[i] = i - k; }
        } else return 0;
    }
    return 1;
}

typedef struct {
    const Op *user;
    FoldBytes fb;
    int other, other_is_src0;
    int cached, dead, use_hl;
    int so, dd;
    int sp;               /* 1: addressed through sp (no usable (ix+d)) */
} FoldPlan;

static int def_dst_dead(const Func *f, const BB *bb, int j);

/* The part of a fold plan that does not depend on the frame mode: the user op
   (and/or/xor/add/sub with the producer as one operand), the producer's byte
   plan, and the cache state of the other operand. */
static int fold_plan_head(Func *f, const Op *prod, int uidx, FoldPlan *pl)
{
    const Op *u = &cur_bb->ops[uidx];
    int pd = prod->dst;
    if (u->kind != IR_AND && u->kind != IR_OR && u->kind != IR_XOR
        && u->kind != IR_ADD && u->kind != IR_SUB) return 0;
    if (u->src[0] < 0 || u->src[1] < 0 || (u->src[0] != pd && u->src[1] != pd))
        return 0;
    pl->user = u;
    pl->other_is_src0 = (u->src[1] == pd);
    pl->other = pl->other_is_src0 ? u->src[0] : u->src[1];
    if (!fold_bytes(f, prod, &pl->fb)) return 0;
    if (u->kind == IR_ADD || u->kind == IR_SUB) {
        if (pl->fb.kind[0] == 0) return 0;                /* needs CF=0 */
        for (int i = 0; i < 4; i++)
            if (pl->fb.kind[i] == 2) return 0;            /* sign: carry chain */
    }
    pl->cached = dehl_has(pl->other);
    pl->use_hl = (pl->cached && L.rs.hl == pl->other);
    return 1;
}

static int fold_plan_fp(Func *f, const Op *prod, int uidx, FoldPlan *pl)
{
    if (opt_disabled("long-zx-fold") || !cur_bb || uidx >= cur_bb->n_ops) return 0;
    if (!fp_active(f) || L.cur_frameless) return 0;
    pl->sp = 0;
    if (!fold_plan_head(f, prod, uidx, pl)) return 0;
    const Op *u = pl->user;
    for (int i = 0; i < 4; i++)
        if (pl->fb.kind[i]) {
            int o = slot_ix_off(f, pl->fb.v[i]) + pl->fb.b[i];
            if (!fp_offset_fits(o)) return 0;
        }
    pl->dead = def_dst_dead(f, cur_bb, uidx) || vreg_is_pr_dehl(f, u->dst);
    pl->so = pl->dd = 0;
    if (!pl->cached) {
        pl->so = slot_ix_off(f, pl->other);
        if (!fp_offset_fits(pl->so) || !fp_offset_fits(pl->so + 3)) return 0;
    }
    if (!pl->dead) {
        if (f->vregs[u->dst].flags & IR_VREG_NO_SLOT) return 0;
        pl->dd = slot_ix_off(f, u->dst);
        if (!fp_offset_fits(pl->dd) || !fp_offset_fits(pl->dd + 3)) return 0;
    }
    /* a shift left reads bytes the result overwrites if dst is its own source */
    if (prod->kind == IR_SHL && u->dst == prod->src[0]) return 0;
    return 1;
}

static int fold_plan_sp(Func *f, const Op *prod, int uidx, FoldPlan *pl)
{
    if (opt_disabled("long-zx-fold") || opt_disabled("long-fold-sp")
        || !cur_bb || uidx >= cur_bb->n_ops) return 0;
    if (!fold_plan_head(f, prod, uidx, pl)) return 0;
    const Op *u = pl->user;
    int first = -1;
    for (int i = 0; i < 4; i++)
        if (pl->fb.kind[i] == 1) {
            if (first < 0) first = i;
            else if (pl->fb.v[i] != pl->fb.v[first]
                     || pl->fb.b[i] != pl->fb.b[first] + (i - first)) return 0;
            if (slot_off(f, pl->fb.v[i]) < 0) return 0;
        }
    if (first < 0) return 0;
    /* sign bytes follow the memory bytes and read the last of them */
    for (int i = 0; i < 4; i++)
        if (pl->fb.kind[i] == 2 && pl->fb.b[first] > 3) return 0;
    if (!pl->cached && slot_off(f, pl->other) < 0) return 0;
    pl->dead = 0; pl->so = pl->dd = 0;
    pl->sp = 1;
    if (prod->kind == IR_SHL && u->dst == prod->src[0]) return 0;
    return 1;
}

static int fold_plan(Func *f, const Op *prod, int uidx, FoldPlan *pl)
{
    /* the other operand parked on the data stack (no slot write behind it) is
       read by the generic path only */
    if (cur_bb && uidx < cur_bb->n_ops) {
        const Op *u = &cur_bb->ops[uidx];
        for (int s = 0; s < 2; s++) {
            int v = u->src[s];
            if (v < 0 || v == prod->dst) continue;
            if (v == L.la.cur_stack_long_top || v == L.la.cur_dehl_inline_push
                || vreg_is_pr_stack(f, v))
                return 0;
        }
    }
    if (fold_plan_fp(f, prod, uidx, pl)) return 1;
    return fold_plan_sp(f, prod, uidx, pl);
}

/* Producer side: should this zero-extend / shift emit nothing? Whatever the
   answer, the result has no slot, so when it is built it is published as a
   dead-safe cache value for the next op. */
static int fold_producer_skip(Func *f, const Op *prod)
{
    FoldPlan pl;
    if (!cur_bb) return 0;
    if (fold_plan(f, prod, cur_op_idx + 1, &pl)) return 1;
    /* the result has no slot unless its user is an ADD/SUB (whose operand
       order is not ours to choose) */
    if (!(g_hc.long_zx_keep && g_hc.long_zx_keep[prod->dst]))
        L.la.cur_dehl_dst_dead_safe = 1;
    return 0;
}

static void fold_emit_sp(FILE *out, Func *f, const FoldPlan *pl)
{
    const Op *u = pl->user;
    static const char *rg[4] = { "c", "b", "e", "d" };
    int bitop = (u->kind == IR_AND || u->kind == IR_OR || u->kind == IR_XOR);
    const char *m0 = u->kind == IR_ADD ? "add" : u->kind == IR_SUB ? "sub"
                   : u->kind == IR_AND ? "and" : u->kind == IR_OR ? "or" : "xor";
    const char *mN = u->kind == IR_ADD ? "adc" : u->kind == IR_SUB ? "sbc" : m0;
    int first = -1;
    for (int i = 0; i < 4; i++) if (pl->fb.kind[i] == 1) { first = i; break; }
    pending_spill_resolve();
    /* the other operand in BC:DE (BC = low half, DE = high half) */
    if (!pl->cached) {
        L.la.cur_load_to_dehl_no_hl = 1;
        load_to_dehl(out, f, pl->other);
    } else {
        ss_note_cache_read(f, pl->other);
        /* the producer advertised HL as the low half and skipped the BC stash */
        if (pl->use_hl) emit(out, "ld\tbc,hl");
    }
    for (int i = 0; i < 4; i++)
        if (pl->fb.kind[i]) ss_note_reload(f, pl->fb.v[i]);
    /* HL -> the folded operand's first memory byte (flags are free to change:
       the carry chain only starts below) */
    emit_frame_addr_hl(out, f, slot_off(f, pl->fb.v[first]) + pl->fb.b[first]);
    int sign_in_h = 0;
    for (int i = 0; i < 4; i++) {
        const char *r = rg[i];
        int k = pl->fb.kind[i];
        const char *mn = (i == 0) ? m0 : mN;
        if (bitop) {
            if (k == 0) {
                if (u->kind == IR_AND) emit(out, "ld\t%s,0", r);
            } else if (k == 1) {
                emit(out, "ld\ta,%s", r);
                emit(out, "%s\t(hl)", mn);
                emit(out, "ld\t%s,a", r);
            } else {
                if (!sign_in_h) {
                    emit(out, "ld\ta,(hl)");
                    emit(out, "add\ta,a");
                    emit(out, "sbc\ta,a");
                    emit(out, "ld\th,a");
                    sign_in_h = 1;
                }
                emit(out, "ld\ta,h");
                emit(out, "%s\ta,%s", mn, r);
                emit(out, "ld\t%s,a", r);
            }
        } else if (u->kind == IR_ADD) {
            emit(out, "ld\ta,%s", r);
            if (k) emit(out, "%s\ta,(hl)", mn); else emit(out, "%s\ta,0", mn);
            emit(out, "ld\t%s,a", r);
        } else if (!pl->other_is_src0) {              /* folded - other */
            if (k) emit(out, "ld\ta,(hl)"); else emit(out, "ld\ta,0");
            emit(out, "%s\ta,%s", mn, r);
            emit(out, "ld\t%s,a", r);
        } else {                                       /* other - folded */
            emit(out, "ld\ta,%s", r);
            if (k) emit(out, "%s\ta,(hl)", mn); else emit(out, "%s\ta,0", mn);
            emit(out, "ld\t%s,a", r);
        }
        if (k == 1 && i + 1 < 4 && pl->fb.kind[i + 1] == 1)
            emit(out, "inc\thl");
    }
    invalidate_a_cache();
    invalidate_hl_cache();
    L.la.cur_dehl_bc_is_low = 1;               /* result is in BC (low) : DE (high) */
    store_dehl_finalize(out, f, u->dst);
}

static void fold_emit(FILE *out, Func *f, const FoldPlan *pl)
{
    const Op *u = pl->user;
    if (pl->sp) { fold_emit_sp(out, f, pl); return; }
    static const char *bc_byte[4] = { "c", "b", "e", "d" };
    static const char *hl_byte[4] = { "l", "h", "e", "d" };
    const char **rb = pl->use_hl ? hl_byte : bc_byte;
    int bitop = (u->kind == IR_AND || u->kind == IR_OR || u->kind == IR_XOR);
    const char *m0 = u->kind == IR_ADD ? "add" : u->kind == IR_SUB ? "sub"
                   : u->kind == IR_AND ? "and" : u->kind == IR_OR ? "or" : "xor";
    const char *mN = u->kind == IR_ADD ? "adc" : u->kind == IR_SUB ? "sbc" : m0;
    pending_spill_resolve();
    for (int i = 0; i < 4; i++)
        if (pl->fb.kind[i]) ss_note_reload(f, pl->fb.v[i]);
    if (pl->cached) ss_note_cache_read(f, pl->other); else ss_note_reload(f, pl->other);
    for (int i = 0; i < 4; i++) {
        char ob[40], fo[40];
        if (pl->cached) snprintf(ob, sizeof ob, "%s", rb[i]);
        else snprintf(ob, sizeof ob, "(%s%+d)", frame_reg(), pl->so + i);
        int k = pl->fb.kind[i];
        if (k) snprintf(fo, sizeof fo, "(%s%+d)", frame_reg(),
                        slot_ix_off(f, pl->fb.v[i]) + pl->fb.b[i]);
        if (bitop && k == 0) {
            if (u->kind == IR_AND) {
                if (pl->dead) emit(out, "ld\t%s,0", bc_byte[i]);
                else          emit(out, "ld\t(%s%+d),0", frame_reg(), pl->dd + i);
            } else if (!pl->dead && !pl->cached && pl->dd == pl->so) {
                /* x |= 0 / x ^= 0 in place: the byte is already there */
            } else if (pl->dead) {
                if (!pl->cached) emit(out, "ld\t%s,%s", bc_byte[i], ob);
                else if (strcmp(rb[i], bc_byte[i]))
                    emit(out, "ld\t%s,%s", bc_byte[i], rb[i]);
            } else if (pl->cached) {
                emit(out, "ld\t(%s%+d),%s", frame_reg(), pl->dd + i, rb[i]);
            } else {
                emit(out, "ld\ta,%s", ob);
                emit(out, "ld\t(%s%+d),a", frame_reg(), pl->dd + i);
            }
            continue;
        }
        const char *mn = (i == 0) ? m0 : mN;
        if (bitop) {
            emit(out, "ld\ta,%s", fo);
            if (k == 2) { emit(out, "add\ta,a"); emit(out, "sbc\ta,a"); }
            emit(out, "%s\ta,%s", mn, ob);
        } else if (u->kind == IR_ADD) {
            if (k) { emit(out, "ld\ta,%s", fo); emit(out, "%s\ta,%s", mn, ob); }
            else   { emit(out, "ld\ta,%s", ob); emit(out, "%s\ta,0", mn); }
        } else {                                   /* SUB: src0 - src1 */
            if (!pl->other_is_src0) {              /* folded operand is src0 */
                if (k) emit(out, "ld\ta,%s", fo); else emit(out, "ld\ta,0");
                emit(out, "%s\ta,%s", mn, ob);
            } else {                               /* other - folded */
                emit(out, "ld\ta,%s", ob);
                if (k) emit(out, "%s\ta,%s", mn, fo); else emit(out, "%s\ta,0", mn);
            }
        }
        if (pl->dead) emit(out, "ld\t%s,a", bc_byte[i]);
        else          emit(out, "ld\t(%s%+d),a", frame_reg(), pl->dd + i);
    }
    invalidate_a_cache();
    publish_bytewise_long_dst(u->dst, pl->dead);
}

/* User side: fold the producer of either operand into this op. Returns 1 if
   emitted, 0 when neither operand is a folded producer, -1 if the producer
   skipped itself but the plan no longer holds (an internal error). */
static int gen_long_fold(FILE *out, Func *f, const Op *op)
{
    for (int s = 0; s < 2; s++) {
        int v = op->src[s];
        const Op *prod = (v >= 0) ? long_zx_of(f, v) : NULL;
        if (!prod) continue;
        FoldPlan pl;
        if (!fold_plan(f, prod, cur_op_idx, &pl)) return 0;   /* built normally */
        fold_emit(out, f, &pl);
        return 1;
    }
    return 0;
}

/* Byte-wise ALU fold for a width-2 int op, used inside a DE-home region to keep
   DE (the resident home) clean: reads both operands where they live — register
   halves (c/b, l/h, e/d), (ix+d) slots, idx2 halves — and computes the result
   through A into HL, so no operand is staged into DE (the normal `ld de,src1;
   add hl,de` would clobber the home). The home itself, when an operand, is read
   from DE (e/d) in place; when it's the dst, commit_hl_result re-establishes it
   via ex de,hl. Result → HL → commit_hl_result. lo_op/hi_op are the low/high byte
   mnemonic prefixes incl. separator. Gated on g_hc.de_home (the orchestrator's
   residency decision); -1 ⇒ never fires ⇒ byte-identical. Returns 1 if emitted. */
/* Rabbit 6000 word ALU straight against a frame slot, fp mode:

       add hl,(ix+d)        in place of   ld de,(ix+d) / add hl,de

   Only the 6000 has it (dd 80/90/a0/b0 d); r3k/r4k/r5k reject the encoding, as
   does every z80. This belongs in the lowerer rather than copt: a peephole
   rewriting a finished sequence cannot see whether the DE it consumes is
   still wanted.

   src[1] only — `sub` is not commutative, and op_is_ixd_slot already encodes
   the hazards (address-taken, volatile, remat slot collision, unspilled, both
   halves of the word inside the displacement range). */
static int try_binop_r6k_ixd(FILE *out, Func *f, const Op *op, const char *mnem)
{
    if (!IS_R6K() || !fp_active(f)) return 0;
    if (op->dst < 0 || f->vregs[op->dst].width != 2) return 0;
    if (vreg_is_pr_de(f, op->dst)) return 0;   /* mirrors the hl,de path */
    int s0 = op->src[0], s1 = op->src[1];
    if (s0 < 0 || s1 < 0) return 0;
    if (s0 >= f->n_vregs || s1 >= f->n_vregs) return 0;
    if (f->vregs[s0].width != 2) return 0;
    if (L.pending_spill_v >= 0) return 0;
    /* Cheap, side-effect-free gate first: op_is_ixd_slot goes through
       slot_ix_off, which VOTES in the ds_ixaccess count below. Only when
       src[0] is already in HL — load_binop_operands is free to pick which
       operand lands in HL and can use whatever is resident, so forcing src[0]
       there costs more than the fold saves. */
    if (!hl_has(s0)) return 0;
    /* This fold must not keep a frame alive on its own. A framed function with
       no (ix+-d) access re-lowers frameless via sp (#13), and there this fold
       does not fire at all (it is fp-only), so the sp form is exactly the code
       we would have emitted anyway. Letting it vote instead pinned the frame
       and cost the ~11B IX apparatus per function: callbench +81B/6 frames,
       localbench +12B/1 frame, against -37B across every other bench. */
    int ixvote = ds_ixaccess;
    if (!op_is_ixd_slot(f, s1)) { ds_ixaccess = ixvote; return 0; }
    int d = slot_ix_off(f, s1);
    ds_ixaccess = ixvote;
    load_to_hl(out, f, s0);
    ss_note_reload(f, s1);
    emit(out, "%s\thl,(%s%+d)", mnem, frame_reg(), d);
    commit_hl_result(out, f, op->dst);
    return 1;
}

static int try_binop_ixd_fold(FILE *out, Func *f, const Op *op,
                              const char *lo_op, const char *hi_op)
{
    if (g_hc.de_home < 0) return 0;           /* only inside a DE-home region */
    if (!fp_active(f)) return 0;
    if (!((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N() || c_cpu == CPU_Z180)) return 0;
    if (op->dst < 0 || f->vregs[op->dst].width != 2) return 0;
    int s0 = op->src[0], s1 = op->src[1];
    if (s0 < 0 || s1 < 0) return 0;
    if (s0 >= f->n_vregs || s1 >= f->n_vregs) return 0;
    if (f->vregs[s0].width != 2 || f->vregs[s1].width != 2) return 0;
    if (L.pending_spill_v >= 0) return 0;      /* byte ops clobber HL; see cmp fold */
    int idxhalf_ok = ((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N());
    char s0lo[16], s0hi[16], s1lo[16], s1hi[16];
    int c0 = cmp_byte_src(f, s0, idxhalf_ok, s0lo, s0hi, sizeof s0lo);
    int c1 = cmp_byte_src(f, s1, idxhalf_ok, s1lo, s1hi, sizeof s1lo);
    if (c0 == 0 || c1 == 0) return 0;

    /* Lazy-spill bookkeeping keyed on how the operand was actually read (a real
       (ix+d) slot read = reload; register/idx = cacheread). */
    if (c0 == 2 && op_is_ixd_slot(f, s0)) ss_note_reload(f, s0); else ss_note_cache_read(f, s0);
    if (c1 == 2 && op_is_ixd_slot(f, s1)) ss_note_reload(f, s1); else ss_note_cache_read(f, s1);

    emit(out, "ld\ta,%s", s0lo);
    emit(out, "%s%s", lo_op, s1lo);
    emit(out, "ld\tl,a");
    emit(out, "ld\ta,%s", s0hi);
    emit(out, "%s%s", hi_op, s1hi);
    emit(out, "ld\th,a");
    invalidate_hl_cache();
    commit_hl_result(out, f, op->dst);
    return 1;
}

/* General DE-home: `dst = other + home` (dst != home) where the home rides DE.
   Load `other` into HL (DE-preserving) and `add hl,de` — the home in DE survives,
   so the region stays DE-clean. Cheaper than the byte-wise ALU fold (a single
   pair add, no result reassembly). Returns 1 if emitted. */
static int try_de_home_operand_add(FILE *out, Func *f, const Op *op)
{
    if (g_hc.de_home < 0 || !g_hc.home_is_word) return 0;
    if (op->dst < 0 || f->vregs[op->dst].width != 2) return 0;
    if (op->dst == g_hc.func_whome) return 0;    /* dst==home → try_word_accumulate */
    int home = g_hc.func_whome;
    if (op->src[0] != home && op->src[1] != home) return 0;
    if (op->src[0] < 0 || op->src[1] < 0) return 0;
    if (!byte_home_holds(home)) return 0;         /* home actually resident in DE */
    int other = (op->src[0] == home) ? op->src[1] : op->src[0];
    if (other == home) return 0;
    load_to_hl(out, f, other);                    /* HL = other; DE = home preserved */
    emit(out, "add\thl,de");                      /* HL = other + home */
    invalidate_hl_cache();
    commit_hl_result(out, f, op->dst);
    return 1;
}

/* General DE-home indexed word deref: `dst = base + (idx << k)` where idx rides
   BC and base is remat'd — `ld hl,base; add hl,bc` (2^k times). HL + BC only, so
   the home in DE survives (vs the default `add hl,hl; ex de,hl; ld hl,base; add
   hl,de`, which clobbers DE). Guarded by de_home_indexed_add_ok. Returns 1. */
static int try_de_home_indexed_add(FILE *out, Func *f, const Op *op)
{
    if (!de_home_indexed_add_ok(f, op)) return 0;
    for (int which = 0; which < 2; which++) {
        int sidx = op->src[which], sbase = op->src[which ^ 1];
        const Op *d = ir_sole_def(f, sidx);
        if (!d || d->kind != IR_SHL || d->src[1] >= 0) continue;
        if (d->imm < 1 || d->imm > 2) continue;
        int idx = d->src[0];
        if (!vreg_in_pr_bc(f, idx)) continue;
        if (!emit_remat_word(out, f, sbase, "hl")) continue;
        int n = 1 << (int)d->imm;
        for (int i = 0; i < n; i++) emit(out, "add\thl,bc");
        invalidate_hl_cache();
        commit_hl_result(out, f, op->dst);
        return 1;
    }
    return 0;
}

/* General DE-home home-def `home = src0 +/- imm` (small imm): compute the new
   home in HL (`ld hl,src0; inc/dec hl` chain — DE-clean since src0 loads from
   BC/slot, never DE) then `ex de,hl` to re-establish DE = home + reassert
   residency. The non-accumulate analog of try_word_accumulate (which handles
   `home = home OP w`). Returns 1 if emitted. */
static int try_de_home_def(FILE *out, Func *f, const Op *op)
{
    if (g_hc.de_home < 0 || !g_hc.home_is_word) return 0;
    if (op->dst != g_hc.func_whome) return 0;
    if (op->dst < 0 || f->vregs[op->dst].width != 2) return 0;
    if (op->kind != IR_ADD && op->kind != IR_SUB) return 0;
    if (op->src[0] < 0 || op->src[1] >= 0) return 0;   /* src0 vreg + const imm */
    if (op->imm < 0 || op->imm > 4) return 0;
    /* The home stepped in place while DE holds it: `inc de` / `dec de`. */
    if (op->src[0] == op->dst && op->imm >= 1 && byte_home_holds(op->dst)
        && !opt_disabled("de-home-step-in-place")) {
        for (long i = 0; i < op->imm; i++)
            emit(out, op->kind == IR_ADD ? "inc\tde" : "dec\tde");
        cache_de(op->dst);
        byte_home_note(op->dst);
        L.cur_de_byte_home_dirty = 1;
        return 1;
    }
    load_to_hl(out, f, op->src[0]);                    /* HL = src0 (DE-clean) */
    for (long i = 0; i < op->imm; i++)
        emit(out, op->kind == IR_ADD ? "inc\thl" : "dec\thl");
    emit_ex_de_hl(out);                            /* DE = new home; HL junk */
    invalidate_hl_cache();
    cache_de(op->dst);
    byte_home_note(op->dst);
    L.cur_de_byte_home_dirty = 1;
    return 1;
}

/* Index-half word ADD fold: `dst = a + b` where the operands are read IN PLACE
   through A (register halves / (ix+d) / idx2 halves) instead of materialising an
   index-resident operand with push/pop. `ld a,alo; add a,blo; ld l,a; ld a,ahi;
   adc a,bhi; ld h,a` → HL, then commit. Fires only when at least one operand is
   an index/mem half (else `add hl,de` is shorter) and neither is HL (the staging
   register). Chiefly `mid = lo + hi` with lo/hi in IX/IY (the exx co-design).
   z80/z80n (index halves). Returns 1 if emitted. */
static int try_index_half_word_add(FILE *out, Func *f, const Op *op)
{
    if (!((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N())) return 0;
    /* Co-design helper for the sp-mode idx3/exx layout (writable loop words in
       index regs). Off in fp mode and in default sp builds so codegen there is
       unchanged (fp's idx2=IY invariant must not be folded — broke word_resident-fp). */
    if (fp_active(f) || !(c_idx3_residency || c_exx_residency)) return 0;
    if (op->dst < 0 || f->vregs[op->dst].width != 2) return 0;
    if (op->src[0] < 0 || op->src[1] < 0) return 0;        /* two vreg operands */
    if (vreg_in_idx2(f, op->dst) || vreg_in_exx(f, op->dst)) return 0;
    if (g_hc.home_is_word && op->dst == g_hc.func_whome) return 0;
    if (hl_has(op->src[0]) || hl_has(op->src[1])) return 0; /* HL is the staging reg */
    char s0lo[16], s0hi[16], s1lo[16], s1hi[16];
    int c0 = cmp_byte_src(f, op->src[0], 1, s0lo, s0hi, sizeof s0lo);
    int c1 = cmp_byte_src(f, op->src[1], 1, s1lo, s1hi, sizeof s1lo);
    if (c0 == 0 || c1 == 0) return 0;
    if (c0 == 1 && c1 == 1) return 0;                       /* both gp → add hl,de shorter */
    ss_note_cache_read(f, op->src[0]);
    ss_note_cache_read(f, op->src[1]);
    emit(out, "ld\ta,%s", s0lo);
    emit(out, "add\ta,%s", s1lo);
    emit(out, "ld\tl,a");
    emit(out, "ld\ta,%s", s0hi);
    emit(out, "adc\ta,%s", s1hi);
    emit(out, "ld\th,a");
    invalidate_hl_cache();
    commit_hl_word(out, f, op->dst);
    return 1;
}


/* [add-bc] `add hl,bc` when ONE operand is BC-resident. */

/* [long-rmw-walk] `g op= h` on long globals: walk both a byte at a time through
   A and write the result straight back to g. The first load, the second load
   and the store are skipped; this op does all of it. */
static int gen_long_rmw_walk(FILE *out, Func *f, const Op *op)
{
    if (op->dst < 0 || !g_hc.long_rmw_st || !g_hc.long_rmw_st[op->dst]) return 0;
    int gv = long_rmw_ld_of(f, op->src[0]) ? op->src[0] : op->src[1];
    int hv = (gv == op->src[0]) ? op->src[1] : op->src[0];
    const Op *g = long_rmw_ld_of(f, gv), *h = long_mem_of(f, hv);
    if (!g || !h) return 0;
    char gs[SYMREF_BUFSZ], hs[SYMREF_BUFSZ];
    snprintf(gs, sizeof gs, "%s%s%+d", ir_sym_prefix(g->mem.sym), ir_sym_name(g->mem.sym), g->mem.offset);
    snprintf(hs, sizeof hs, "%s%s%+d", ir_sym_prefix(h->mem.sym), ir_sym_name(h->mem.sym), h->mem.offset);
    int sub = (op->kind == IR_SUB);
    const char *a0 = op->kind == IR_ADD ? "add\ta,(hl)" : sub ? "sub\t(hl)"
                   : op->kind == IR_AND ? "and\t(hl)" : op->kind == IR_OR ? "or\t(hl)" : "xor\t(hl)";
    const char *an = op->kind == IR_ADD ? "adc\ta,(hl)" : sub ? "sbc\ta,(hl)" : a0;
    pending_spill_resolve();
    invalidate_hl_cache();
    if (IS_GBZ80() && !sub) {
        /* HL walks g (read and written back), DE walks h */
        emit(out, "ld\thl,%s", gs);
        emit(out, "ld\tde,%s", hs);
        for (int i = 0; i < 4; i++) {
            emit(out, "ld\ta,(de)");
            emit(out, "%s", i == 0 ? a0 : an);
            emit(out, i < 3 ? "ld\t(hl+),a" : "ld\t(hl),a");
            if (i < 3) emit(out, "inc\tde");
        }
    } else {
        /* HL walks h, DE walks g */
        emit(out, "ld\thl,%s", hs);
        emit(out, "ld\tde,%s", gs);
        for (int i = 0; i < 4; i++) {
            emit(out, "ld\ta,(de)");
            emit(out, "%s", i == 0 ? a0 : an);
            emit(out, "ld\t(de),a");
            if (i < 3) { emit(out, "inc\tde"); emit(out, "inc\thl"); }
        }
    }
    L.la.cur_skip_next_op = 1;     /* the store back to g is done */
    return 1;
}

/* [long-mem-rhs] Long ADD/SUB/AND/OR/XOR whose right operand is the global the
   preceding (skipped) load named: the global is read in place. Returns 0 when
   the op does not have that shape. */
static int gen_long_mem_rhs(FILE *out, Func *f, const Op *op)
{
    if (gen_long_rmw_walk(out, f, op)) return 1;
    int lhs = op->src[0], rhs = op->src[1];
    const Op *m = long_mem_of(f, rhs);
    if (!m && op->kind != IR_SUB && (m = long_mem_of(f, lhs)) != NULL) {
        lhs = rhs; rhs = op->src[0];            /* commutative: operands swapped upstream */
    }
    if (!m) return 0;
    char s0[SYMREF_BUFSZ], s2[SYMREF_BUFSZ];
    const char *pfx = ir_sym_prefix(m->mem.sym), *nm = ir_sym_name(m->mem.sym);
    snprintf(s0, sizeof s0, "%s%s%+d", pfx, nm, m->mem.offset);
    snprintf(s2, sizeof s2, "%s%s%+d", pfx, nm, m->mem.offset + 2);
    int add = (op->kind == IR_ADD), sub = (op->kind == IR_SUB);
    load_to_dehl(out, f, lhs);
    if ((add || sub) && !IS_808x() && !IS_GBZ80()) {
        /* DEHL = LHS; the global's halves go through BC. */
        emit(out, "ld	bc,(%s)", s0);
        if (sub) emit(out, "and	a");
        emit(out, sub ? "sbc	hl,bc" : "add	hl,bc");
        emit_ex_de_hl(out);
        emit(out, "ld	bc,(%s)", s2);
        emit(out, sub ? "sbc	hl,bc" : "adc	hl,bc");
        emit_ex_de_hl(out);
        store_dehl_finalize(out, f, op->dst);
        return 1;
    }
    if (!add && !sub && !IS_GBZ80()) {
        /* Absolute byte reads through A: no pointer and no BC shuffle. */
        static const char *rr[4] = { "l", "h", "e", "d" };
        const char *mn = add ? "add\ta," : op->kind == IR_AND ? "and\t"
                       : op->kind == IR_OR ? "or\t" : "xor\t";
        const char *mc = add ? "adc\ta," : mn;
        for (int i = 0; i < 4; i++) {
            char sb[SYMREF_BUFSZ];
            snprintf(sb, sizeof sb, "%s%s%+d", pfx, nm, m->mem.offset + i);
            emit(out, "ld\ta,(%s)", sb);
            emit(out, "%s%s", i == 0 ? mn : mc, rr[i]);
            emit(out, "ld\t%s,a", rr[i]);
        }
        store_dehl_finalize(out, f, op->dst);
        return 1;
    }
    /* Byte-wise through A with HL walking the global; the LHS is in BC (low)
       and DE (high), which is where the sink expects the result. */
    static const char *r[4] = { "c", "b", "e", "d" };
    const char *a0 = add ? "add	a,(hl)" : sub ? "sub	(hl)"
                   : op->kind == IR_AND ? "and	(hl)"
                   : op->kind == IR_OR  ? "or	(hl)" : "xor	(hl)";
    const char *an = add ? "adc	a,(hl)" : sub ? "sbc	a,(hl)" : a0;
    emit(out, "ld	hl,%s", s0);
    for (int i = 0; i < 4; i++) {
        emit(out, "ld	a,%s", r[i]);
        emit(out, "%s", i == 0 ? a0 : an);
        emit(out, "ld	%s,a", r[i]);
        if (i < 3) emit(out, "inc	hl");
    }
    L.la.cur_dehl_bc_is_low = 1;
    store_dehl_finalize(out, f, op->dst);
    return 1;
}

/* [word-mem-rhs] Word ADD or SUB with an operand that is the global the
   preceding (skipped) load named: HL takes the other operand and the global is
   read with `ld de,(sym)`, which leaves HL alone. */
static int gen_word_mem_rhs(FILE *out, Func *f, const Op *op)
{
    if (op->dst < 0 || f->vregs[op->dst].width != 2) return 0;
    int lhs = op->src[0], rhs = op->src[1];
    const Op *m = word_mem_of(f, rhs);
    if (!m && op->kind == IR_ADD && (m = word_mem_of(f, lhs)) != NULL) {
        lhs = rhs;                                  /* commutative */
        rhs = op->src[0];
    }
    if (!m) return 0;
    int in_de = de_has(lhs) || vreg_in_pr_de(f, lhs);
    if (in_de && op->kind == IR_ADD) {
        /* The other operand is already in DE: the global goes to HL. */
        ss_note_cache_read(f, lhs);
        hl_about_to_change(-1);
        if (m->mem.offset)
            emit(out, "ld\thl,(%s%s%+d)", ir_sym_prefix(m->mem.sym),
                 ir_sym_name(m->mem.sym), m->mem.offset);
        else
            emit(out, "ld\thl,(%s%s)", ir_sym_prefix(m->mem.sym),
                 ir_sym_name(m->mem.sym));
        emit(out, "add\thl,de");
        commit_hl_result(out, f, op->dst);
        return 1;
    }
    if (in_de) {
        ss_note_cache_read(f, lhs);
        emit_ex_de_hl(out);
        swap_hl_de_caches();
    } else {
        load_to_hl(out, f, lhs);
    }
    invalidate_de_cache();
    if (m->mem.offset)
        emit(out, "ld\tde,(%s%s%+d)", ir_sym_prefix(m->mem.sym),
             ir_sym_name(m->mem.sym), m->mem.offset);
    else
        emit(out, "ld\tde,(%s%s)", ir_sym_prefix(m->mem.sym),
             ir_sym_name(m->mem.sym));
    if (op->kind == IR_SUB) emit(out, "and\ta");
    emit(out, op->kind == IR_SUB ? "sbc\thl,de" : "add\thl,de");
    invalidate_de_cache();
    commit_hl_result(out, f, op->dst);
    return 1;
}

static int gen_add(FILE *out, Func *f, const Op *op)
{
    if (gen_word_mem_rhs(out, f, op)) return 0;
    /* LRA Phase 2b: accumulate directly in an index home. When dst is IX/IY-homed
       (idx2/idx3) and one src shares that exact home — the running chain value is
       already resident in the index reg — load the OTHER operand into DE and
       `add <idx>,de` (or `add <idx>,<idx>` for x+x), keeping the result in the
       index reg. Avoids the push/pop round-trip (load acc, add hl,de, store acc)
       the generic path would emit. The FIRST add of a chain (no src in the home
       yet) falls through and commit_hl_result inits the reg via `push hl;pop iy`.
       Byte-identical by default (no index homes unless --idx3 / idx2). */
    if (op->dst >= 0 && op->dst < f->n_vregs && f->vregs[op->dst].width == 2
        && vreg_idx_home(f, op->dst) != IR_PR_NONE) {
        PhysReg home = ir_home_at(f, op->dst);
        const char *ir = idx_pr_name(home);
        int acc = -1, other = -1;
        if (op->src[0] >= 0 && ir_home_at(f, op->src[0]) == home)
            { acc = op->src[0]; other = op->src[1]; }
        else if (op->src[1] >= 0 && ir_home_at(f, op->src[1]) == home)
            { acc = op->src[1]; other = op->src[0]; }
        if (acc >= 0 && ir) {
            if (other >= 0 && ir_home_at(f, other) == home) {
                emit(out, "add\t%s,%s", ir, ir);      /* x + x (both in reg) */
            } else if (other < 0 && op->imm >= -2 && op->imm <= 2 && op->imm != 0
                       && (!strcmp(ir, "ix") || !strcmp(ir, "iy"))
                       && !opt_disabled("idx-step-inc")) {
                /* A step of one or two: `inc iy` is 2 bytes against 5 for
                   `ld de,k; add iy,de`, and leaves DE alone. */
                for (int k = 0; k < (op->imm < 0 ? -op->imm : op->imm); k++)
                    emit(out, "%s\t%s", op->imm < 0 ? "dec" : "inc", ir);
            } else if (other >= 0 && f->vregs[other].width == 2
                       && vreg_in_pr_bc(f, other) && !opt_disabled("idx-add-bc")
                       && (bc_has(other) || !(f->vregs[other].flags & IR_VREG_CALL_SPLIT))) {
                emit(out, "add\t%s,bc", ir);             /* the addend is already in BC */
            } else {
                if (other < 0) emit(out, "ld\tde,%lld", (long long)op->imm);
                else           load_to_de(out, f, other);  /* HL scratch; reg preserved */
                emit(out, "add\t%s,de", ir);
                if (other < 0 || opt_disabled("idx-add-keep-de"))
                    invalidate_de_cache();          /* DE holds the constant */
            }
            /* dst's value now lives ONLY in the index register — it just
               changed. Any register cache still naming dst is stale: reads of
               an idx-homed vreg go through the home (push iy;pop hl), but a
               lingering hl/de/bc/a belief would cache-hit the pre-add value.
               (E.g. a vreg homed in IY, left cached in HL, then updated via
               add iy,de — a later compare must not read the STALE HL.) There is
               no index-reg cache field, so just drop the stale scalar beliefs. */
            if (L.rs.hl == op->dst) invalidate_hl_cache();
            if (L.rs.de == op->dst) invalidate_de_cache();
            if (L.rs.bc == op->dst) invalidate_bc_cache();
            if (L.rs.a  == op->dst) invalidate_a_cache();
            return 0;                                  /* result stays in the index reg */
        }
    }
    /* In-place `p += K` (small K) on a TOS-parked word: step it on the stack via
       the XTHL wrapper instead of peek(pop;push)+inc*+discard(inc sp;inc sp)+push. */
    if (op->src[1] < 0 && op->imm >= 1 && op->imm <= 4
        && try_tos_step_inplace(out, f, op, (int)op->imm))
        return 0;
    /* In-place `p += q` (register q) on a TOS-parked word (B.2). */
    if (op->src[1] >= 0 && try_tos_rmw_reg(out, f, op, 0))
        return 0;
    if (try_word_accumulate(out, f, op))
        return 0;
    if (try_de_home_def(out, f, op))
        return 0;
    if (try_de_home_operand_add(out, f, op))
        return 0;
    if (try_de_home_indexed_add(out, f, op))
        return 0;
    if (try_index_half_word_add(out, f, op))
        return 0;
    if (try_word_step_imm(out, f, op, 0))   /* dst = src0 + small K via inc hl */
        return 0;
    if (op->dst >= 0 && f->vregs[op->dst].width == 1) {
        /* Byte add in A. Commutative — pick the A-resident operand as
           the accumulator when one is already cached. */
        if (op->src[1] == -1) {
            load_byte_to_a(out, f, op->src[0]);
            emit_byte_add_imm(out, (unsigned)(op->imm & 0xff), 0);
        } else {
            int s0 = op->src[0], s1 = op->src[1];
            if (!a_has(s0) && a_has(s1)) { int t = s0; s0 = s1; s1 = t; }
            load_byte_to_a(out, f, s0);
            cache_a(s0);
            byte_alu_operand(out, f, "add\ta,", s1);
        }
        return finalize_byte_result(out, f, op, 0);
    }
    if (op->dst >= 0 && f->vregs[op->dst].width == 4
        && vreg_kind_is_integer(f, op->dst)) {
        if (sap_pair == op) return sap_tail(out, f, op);
        if (gen_long_mem_rhs(out, f, op)) return 0;
        if (gen_long_fold(out, f, op)) return 0;
        /* Long add. Operand b pushed (HIGH then LOW), then DEHL = a.
           Inline the helper body directly — calling l_long_add would
           clobber IX (helper uses `pop ix` to stash retaddr), which
           breaks frame-pointer mode. */
        if (op->src[1] == -1) {
            /* In-place const ADD on a stack slot: add K's bytes
               directly through A. Skips the DEHL load+store round
               trip. Gated off when dst is dead. */
            uint32_t k = (uint32_t)op->imm;
            if (op->dst == op->src[0]
                && !L.la.cur_dst_dead
                && !dehl_has(op->src[0])
                && L.la.cur_stack_long_top != op->src[0]
                && !vreg_in_pr_bc(f, op->dst)
                && vreg_is_spilled(f, op->dst)) {
                /* dehl_has / stack-top exclusions: the producer may have
                   skipped the slot spill (cache_dehl_no_spill,
                   IR_PUSH_DEHL_LONG) — the slot is then STALE and this
                   in-place RMW would add K to garbage. The const-RHS DEHL
                   path below serves the cached case. */
                int off = slot_sp_off(f, op->dst);
                uint8_t k0 = (uint8_t)(k & 0xff);
                uint8_t k1 = (uint8_t)((k >> 8) & 0xff);
                uint8_t k2 = (uint8_t)((k >> 16) & 0xff);
                uint8_t k3 = (uint8_t)((k >> 24) & 0xff);
                emit(out, "ld\thl,%d", off);
                emit(out, "add\thl,sp");        /* HL = &slot */
                emit(out, "ld\ta,(hl)");
                emit(out, "add\ta,%u", (unsigned)k0);
                emit(out, "ld\t(hl),a");
                emit(out, "inc\thl");
                emit(out, "ld\ta,(hl)");
                emit(out, "adc\ta,%u", (unsigned)k1);
                emit(out, "ld\t(hl),a");
                emit(out, "inc\thl");
                emit(out, "ld\ta,(hl)");
                emit(out, "adc\ta,%u", (unsigned)k2);
                emit(out, "ld\t(hl),a");
                emit(out, "inc\thl");
                emit(out, "ld\ta,(hl)");
                emit(out, "adc\ta,%u", (unsigned)k3);
                emit(out, "ld\t(hl),a");
                /* The slot is now current; DEHL/BC don't hold the
                   new value. Invalidate caches so the next op
                   reloads from slot if it needs the value. */
                invalidate_hl_bc();
                return 0;
            }
            /* Const-RHS: skip the push/pop dance. Load LHS into
               DEHL, then materialise each constant half directly
               into BC at the use site. Saves 4 inst + 42T per
               long const-ADD vs the push/pop form. */
            load_to_dehl(out, f, op->src[0]);
            /* DEHL = LHS (D=HI hi byte, E=HI lo byte, H=LO hi byte,
               L=LO lo byte). BC currently holds LHS low half (cache
               invariant) — about to be overwritten. */
            emit(out, "ld\tbc,%u", (unsigned)(k & 0xffff));
            emit(out, "add\thl,bc");                /* HL = LHS_LOW + K_LOW */
            if ((IS_808x() || IS_GBZ80())) {
                /* gbz80/808x: avoid emulated `adc hl,bc` + `ex de,hl`.
                   DE already holds LHS_HIGH; add K_HIGH byte-wise into
                   it, leaving DE=high/HL=low with no swaps. */
                emit(out, "ld\ta,e");
                emit(out, "adc\ta,%u", (unsigned)((k >> 16) & 0xff));
                emit(out, "ld\te,a");
                emit(out, "ld\ta,d");
                emit(out, "adc\ta,%u", (unsigned)((k >> 24) & 0xff));
                emit(out, "ld\td,a");
            } else if (((k >> 16) & 0xffff) == 0 && !opt_disabled("long-add-carry")) {
                /* K fits 16 bits: the high word only takes the carry. */
                emit_skip(out, f, "nc", 1);
                emit(out, "inc\tde");
            } else if (((k >> 16) & 0xffff) == 0xffff && !opt_disabled("long-add-carry")) {
                /* K is a small negative: the high word loses one unless the
                   low add carried. */
                emit_skip(out, f, "c", 1);
                emit(out, "dec\tde");
            } else {
                emit_ex_de_hl(out);             /* DE = result LOW, HL = LHS_HIGH */
                emit(out, "ld\tbc,%u",
                     (unsigned)((k >> 16) & 0xffff));
                emit(out, "adc\thl,bc");            /* HL = LHS_HIGH + K_HIGH + C */
                emit_ex_de_hl(out);             /* DEHL = result */
            }
            store_dehl_finalize(out, f, op->dst);
            return 0;
        }
        /* Stack-resident LHS: one src sits on the data stack from
           an earlier IR_PUSH_DEHL_LONG. Read its bytes via (hl)
           while adding the other src from our local save. ADD is
           commutative; carry chains naturally because pop / inc hl
           / ld don't touch flags.
           Valid in FP mode too — the reads are sp-relative and sp
           is live alongside IX. MUST come before the fp byte-direct
           path: that path reads the operand's (ix+d) slot, whose
           write the PUSH elided. */
        {
        int optb_dehl_src = -1;
        if (L.la.cur_stack_long_top >= 0) {
            if (L.la.cur_stack_long_top == op->src[0]
                && op->src[1] != L.la.cur_stack_long_top)
                optb_dehl_src = op->src[1];
            else if (L.la.cur_stack_long_top == op->src[1]
                && op->src[0] != L.la.cur_stack_long_top)
                optb_dehl_src = op->src[0];
        }
        if (optb_dehl_src >= 0) {
            /* Pop the stacked operand into BC a half at a time and add it to
               DEHL with the 16-bit ALU, instead of pushing the OTHER operand
               as well and byte-walking one of them through (hl). The carry
               chain survives because neither `pop` nor `ex de,hl` touches
               flags — the same idiom the constant-add path above uses. 7 bytes
               against the byte-walk's ~30, and the pops retire the data-stack
               frame so no separate teardown is needed. */
            load_to_dehl_adj(out, f, optb_dehl_src, 0);  /* DEHL = other src */
            emit_sp(out, -2, "pop\tbc");      /* BC = stacked LOW  */
            emit(out, "add\thl,bc");          /* HL = result LOW, sets carry */
            emit_sp(out, -2, "pop\tbc");      /* BC = stacked HIGH (flags kept) */
            emit_ex_de_hl(out);           /* HL = other HIGH */
            emit(out, "adc\thl,bc");          /* HL = result HIGH + carry */
            emit_ex_de_hl(out);           /* DEHL = result */
            L.la.cur_stack_long_top = -1;
            store_dehl_finalize(out, f, op->dst);
            return 0;
        }
        }
        /* FP-mode byte-direct long ADD (commutative): one src from the DEHL
           cache, the other from (ix+d); add/adc through A (ld a,/ld r,a
           preserve flags so the carry chain survives across bytes). */
        if (fp_active(f)
            && op->src[0] >= 0 && op->src[1] >= 0
            && op->dst >= 0) {
            if (try_fp_bytewise_commutative(out, f, op, "add", "adc"))
                return 0;
        }
        /* Fused load+add: point HL at the RHS slot, do `add (hl)` /
           `adc (hl)` byte-wise with LHS bytes read from D/E (HIGH)
           and B/C (LOW, the DEHL-cache mirror). Only fires when RHS
           is sp-rel and not in the DEHL cache. */
        /* Commutative swap: the operand in registers stays there and the other
           is read from its slot. The register read must be noted, or the lazy
           spill counts it as a slot read and keeps its store. Not where a word
           loads straight from (sp+d): the pair form is cheaper. adr/0072. */
        int asrc0 = op->src[0], asrc1 = op->src[1];
        if (!fp_active(f) && sp_rel_max(f) < 0
            && dehl_has(asrc1) && !dehl_has(asrc0)
            && !wide_slotless(f, asrc0) && !vreg_is_remat(f, asrc0)
            && slot_off(f, asrc0) >= 0 && L.la.cur_dehl_inline_push != asrc0
            && L.la.cur_stack_long_top != asrc0
            && !opt_disabled("long-add-swap")) {
            int t = asrc0; asrc0 = asrc1; asrc1 = t;
        }
        if (!fp_active(f) && !dehl_has(asrc1)) {
            if (!dehl_has(asrc0))
                load_to_dehl(out, f, asrc0);
            else if (!opt_disabled("long-add-swap"))
                ss_note_cache_read(f, asrc0);
            ss_note_reload(f, asrc1);
            /* DEHL = LHS, BC mirrors HL = LHS_LOW (B=b1, C=b0). */
            int off = slot_sp_off(f, asrc1);
            emit(out, "ld\thl,%d", off);
            emit(out, "add\thl,sp");        /* HL = &RHS, BC keeps LHS_LOW */
            emit(out, "ld\ta,c");           /* A = LHS_b0 */
            emit(out, "add\ta,(hl)");       /* A = result_b0, sets C */
            emit(out, "ld\tc,a");            /* C = result_b0 */
            emit(out, "inc\thl");
            emit(out, "ld\ta,b");           /* A = LHS_b1 */
            emit(out, "adc\ta,(hl)");       /* A = result_b1 */
            emit(out, "ld\tb,a");            /* B = result_b1 */
            emit(out, "inc\thl");
            emit(out, "ld\ta,e");           /* A = LHS_b2 */
            emit(out, "adc\ta,(hl)");       /* A = result_b2 */
            emit(out, "ld\te,a");            /* E = result_b2 */
            emit(out, "inc\thl");
            emit(out, "ld\ta,d");           /* A = LHS_b3 */
            emit(out, "adc\ta,(hl)");       /* A = result_b3 */
            emit(out, "ld\td,a");            /* D = result_b3 */
            /* Result is BC=low / DE=high already. Every sink opens by
               establishing exactly that, so tell it rather than spending
               `ld hl,bc` here for it to undo with `ld bc,hl`. */
            L.la.cur_dehl_bc_is_low = 1;
            store_dehl_finalize(out, f, op->dst);
            return 0;
        }
        /* Non-fused long ADD: stage both srcs through DEHL with a
           stack save in between. src[0]'s load skips its trailing
           `ld l,c; ld h,b` — we pop HL from b.LSW next anyway. */
        load_to_dehl(out, f, op->src[1]);
        emit(out, "push\tde");                  /* HIGH */
        emit(out, "push\thl");                  /* LOW */
        L.la.cur_load_to_dehl_no_hl = 1;
        load_to_dehl_adj(out, f, op->src[0], 4);  /* BC = a.LSW */
        emit_pop_hl(out);                       /* HL = b.LSW */
        emit(out, "add\thl,bc");                    /* HL = LOW result; DE = a.MSW */
        if ((IS_808x() || IS_GBZ80())) {
            /* gbz80/808x: `adc hl,bc` and `ex de,hl` are emulated. DE
               already holds a.MSW and HL the LOW result, so add the high
               word byte-wise into DE — lands DEHL with no swaps. */
            emit(out, "pop\tbc");                   /* BC = b.MSW */
            emit(out, "ld\ta,e");
            emit(out, "adc\ta,c");
            emit(out, "ld\te,a");
            emit(out, "ld\ta,d");
            emit(out, "adc\ta,b");
            emit(out, "ld\td,a");
            store_dehl_finalize(out, f, op->dst);
        } else {
            emit_ex_de_hl(out);                 /* DE = LOW result */
            emit(out, "pop\tbc");                   /* BC = b.MSW */
            emit(out, "adc\thl,bc");                /* HL = a.MSW + b.MSW + C */
            emit_ex_de_hl(out);                 /* DEHL = result */
            store_dehl_finalize(out, f, op->dst);
        }
        return 0;
    }
    /* PR_BC stepped pointer (IVSR induction var) `bc += k`, small k: an
       `inc bc` chain steps it in place — no HL staging, no `ld bc,hl`
       writeback. The value stays advertised in BC for the next
       iteration's deref. HL is left stale (it may have mirrored the
       pre-step pointer), so drop its cache.
       EXCLUDE a call-split value: it is BC-resident only inside its span and
       its frame slot must stay coherent (write-both) — a bare step updates
       BC but NOT the slot, so a later out-of-span (or next-iteration) read
       can see a stale value. Same reasoning as gen_step's CALL_SPLIT guard;
       this is the `i += k` compound-assignment shape, which gen_step never
       sees. Falling through reaches load_to_hl + commit_hl_result, which
       writes both. */
    if (op->src[1] < 0 && op->dst == op->src[0]
        && vreg_in_pr_bc(f, op->dst) && bc_has(op->dst)
        && !(f->vregs[op->dst].flags & IR_VREG_CALL_SPLIT)
        && op->imm >= 1
        && (g_hc.home_is_word || op->imm <= 4)) {
        /* Normally an inc-bc chain only up to 4 (past that `ld de,k; add hl,de`
           is fewer T). With a word DE-home active DE isn't free, so step the
           pointer DE-clean for ANY stride: A-add (constant 6 bytes) when A is
           free, else the inc chain — the resident region it unlocks outweighs
           the step cost. */
        emit_pair_add_de_clean(out, "bc", "c", "b", (int)op->imm,
                               g_hc.home_is_word && L.rs.a < 0);
        invalidate_hl_cache();
        cache_bc(op->dst);
        return 0;
    }
    /* Constant added to a value already in BC or DE: `ld hl,K; add hl,bc` is 4
       bytes and 21 T against `ld hl,bc; ld de,K; add hl,de`, 6 bytes and 29 T,
       and leaves DE (or BC) alone. A step of 1..3 stays an inc chain, and z80n
       `add hl,nn` needs the value in HL first, so it loses here too. */
    if (op->src[1] < 0 && op->imm_sym == NULL && L.pending_spill_v < 0
        && !(op->imm >= 1 && op->imm <= 3)
        && op->src[0] >= 0 && f->vregs[op->src[0]].width == 2
        && (op->imm >= -32768 && op->imm <= 65535)
        && !opt_disabled("add-k-reg")
        && (bc_has(op->src[0]) || de_has(op->src[0]))
        && !hl_has(op->src[0])) {
        const char *r = bc_has(op->src[0]) ? "bc" : "de";
        ss_note_cache_read(f, op->src[0]);
        hl_about_to_change(-1);
        emit(out, "ld\thl,%lld", (long long)(op->imm & 0xffff));
        emit(out, "add\thl,%s", r);
        commit_hl_result(out, f, op->dst);
        return 0;
    }
    /* z80n const RHS: `add hl,nn` instead of `ld de,nn; add hl,de`.
       Same size, 5T cheaper, and — the real win — leaves DE intact so
       a value cached there survives. Standalone 16-bit add: this op
       sets NO flags, but a width-2 add's carry-out is never consumed
       (the multi-word carry chains live in the width-4 path above and
       must keep add/adc hl,bc). imm 1..3 falls through to the inc-hl
       chain below — `add hl,nn` is a 4-byte z80n op, so `inc hl`×(1..3)
       is smaller (and equally DE-clean / flag-inert). */
    if ((IS_Z80N()) && op->src[1] < 0 && !(op->imm >= 1 && op->imm <= 3)) {
        load_to_hl(out, f, op->src[0]);
        emit(out, "add\thl,%u", (unsigned)((uint32_t)op->imm & 0xffffu));
        commit_hl_result(out, f, op->dst);
        return 0;
    }
    /* Small positive const add `dst = src0 + k` (k<=3): an `inc hl` chain
       instead of `ld de,k; add hl,de`. Fewer bytes/T for k<=3, and — the
       lever — DE-clean, so a word DE-home (a loop accumulator) rides
       through a stepped element/pointer walk (`sum += *p; p += 2`) instead
       of the step's `add hl,de` reverting the resident region. Matched in
       op_de_clean (fp only: the sp-mode commit clobbers DE). Excludes the
       PR_BC stepped-pointer form (handled above) and z80n (add hl,nn). */
    if (op->src[1] < 0 && op->imm >= 1 && op->imm <= 3) {
        load_to_hl(out, f, op->src[0]);
        for (long i = 0; i < (long)op->imm; i++) emit(out, "inc\thl");
        commit_hl_result(out, f, op->dst);
        return 0;
    }
    /* Commutative chain (a+b+c+d, field sums): src0 already in HL, src1 in
       a frame slot. load_binop_operands would push/pop HL to free it for
       slot addressing; instead move src0 to DE (`ex de,hl`) and load src1
       into the freed HL — `add hl,de` still gives src0+src1. Saves the
       push/pop per term. Gated to where load_to_de_preserve_hl would push:
       needs ex de,hl (not gbz80), src1 not already cheap-to-DE, not inside
       a word DE-home region (DE is the home), no pending HL spill. */
    if (op->src[1] >= 0 && hl_has(op->src[0]) && L.pending_spill_v < 0
        && !g_hc.home_is_word && !IS_GBZ80() && !IS_RABBIT() && !IS_KC160()
        && !de_has(op->src[1]) && !bc_has(op->src[1])
        && !a_has(op->src[1])
        && !(vreg_in_pr_bc(f, op->src[1]) && fp_active(f))) {
        ss_note_cache_read(f, op->src[0]);
        emit_ex_de_hl(out);            /* DE = src0 (running value) */
        swap_hl_de_caches();
        load_to_hl(out, f, op->src[1]);    /* HL = src1 (preserves DE) */
        emit(out, "add\thl,de");
        commit_hl_result(out, f, op->dst);
        return 0;
    }
    /* One operand in HL and the other in DE: `add hl,de` and nothing else, even
       when one of them also has a copy in BC. */
    if (op->src[1] >= 0 && op->src[0] != op->src[1] && L.pending_spill_v < 0
        && ((hl_has(op->src[0]) && de_has(op->src[1]))
            || (hl_has(op->src[1]) && de_has(op->src[0])))
        && !opt_disabled("add-hl-de")) {
        ss_note_cache_read(f, op->src[0]);
        ss_note_cache_read(f, op->src[1]);
        emit(out, "add\thl,de");
        commit_hl_result(out, f, op->dst);
        return 0;
    }
    /* One operand HL-resident, the OTHER already in BC: `add hl,bc` directly.
       add is commutative, so this skips staging src1 into DE (the generic
       `ex de,hl; ld hl,bc; add hl,de`) — 1 byte, and crucially leaves DE
       untouched, so a DE-resident accumulator across the add isn't spilled to a
       slot (the IVSR walking-pointer bound `base(BC) + idx(HL)` shape). BC holds
       the value on entry AND after (add hl,bc doesn't write BC), so its cache
       stays valid. */
    /* A word DE-home region admits this ADD on the strength of that path
       (op_de_clean's BC-operand rule); a lazy spill would skip it and fall
       through to the DE-staging generic path, so resolve the spill first and
       keep the proof and the emitter agreeing. */
    if (g_hc.home_is_word && !opt_disabled("declean-bcadd")
        && L.lazy_spill_on && L.pending_spill_v >= 0)
        pending_spill_resolve();
    if (op->src[1] >= 0 && L.pending_spill_v < 0
        && (bc_has(op->src[0]) || bc_has(op->src[1]))) {
        /* Only ONE operand need be resident: load the other into HL (load_to_hl
           preserves BC, as gen_sub's BC path relies on). Requiring BOTH cached
           missed the commonest shape by far — `sym + index` with the index in BC
           and the symbol still to materialise (`flags[k]`), which fell through to
           the DE path and cost `ld e,c; ld d,b` plus DE itself. */
        int bcv   = bc_has(op->src[1]) ? op->src[1] : op->src[0];
        int other = (bcv == op->src[1]) ? op->src[0] : op->src[1];
        ss_note_cache_read(f, bcv);
        load_to_hl(out, f, other);
        emit(out, "add\thl,bc");
        commit_hl_result(out, f, op->dst);
        return 0;
    }
    if (try_binop_ixd_fold(out, f, op, "add\ta,", "adc\ta,")) return 0;
    if (try_binop_r6k_ixd(out, f, op, "add")) return 0;
    load_binop_operands(out, f, op);
    emit(out, "add\thl,de");
    /* PR_DE dst: commit moves HL→DE via ex de,hl (+4 T), saving the ~28-T
       spill (dst is next op's src[1], so cur_dst_dead can't help). */
    commit_hl_result(out, f, op->dst);
    return 0;
}

/* 8085 DSUB — `sub hl,bc`, HL = HL - BC in 1 byte / 10 cycles, CF = borrow out.
   It replaces the six-instruction byte-wise form the 808x/gbz80 path uses
   (`ld a,l / sub c / ld l,a / ld a,h / sbc a,b / ld h,a` — 6 bytes / 24
   cycles), so each 16-bit subtract drops 5 bytes and 14 cycles. DSUB has no
   borrow IN, which is exactly the LOW half of a wider subtract: the carry it
   leaves feeds the `sbc a,` chain that finishes the upper bytes (`pop bc` and
   `ld a,c` in between touch no flags).
   Only the 8085 has it — 8080 and gbz80 keep the byte-wise form, and the z80
   family has `sbc hl,bc`. */
static int dsub_ok(void)
{
    return CPU_HAS_SUB_HL_BC();
}

/* True iff no vreg in this function is homed in BC or a BC half. Staging a
   subtrahend into BC for DSUB needs that: IR_SUB does not declare BC
   clobbered (see op_clobbers — declaring it costs more in evicted BC homes
   than the staging saves), so the only sound licence to write BC is a
   function that keeps nothing there. Paired with an rs.bc check at the site,
   which covers the lowerer's own transient parks.
   ir_home_at() reports a call-split value's CANONICAL home, which is the
   spill slot, not its ranged BC occupancy — so the ir_home_at scan below
   misses it. A call-split value spends part of its live range genuinely
   resident in BC (IR_VREG_CALL_SPLIT), and this SUB's declared clobber set
   (not including BC) is exactly what licenses the allocator to plan that
   residency across a SUB op. The DSUB stage-and-clobber trick would silently
   break that plan. Confirmed via IR_VERIFY ("SUB writes ... not in clobbers")
   on fannkuch's `count[r]-1` / `k-i` subtracts on 8085. */
static int func_has_bc_home(const Func *f)
{
    if (!f || !f->vreg_to_phys) return 1;          /* unknown: assume it does */
    for (int v = 0; v < f->n_vregs; v++) {
        int p = ir_home_at(f, v);
        if (p == IR_PR_BC || p == IR_PR_B || p == IR_PR_C) return 1;
        if (f->vregs[v].flags & IR_VREG_CALL_SPLIT) return 1;
    }
    return 0;
}

static int gen_sub(FILE *out, Func *f, const Op *op)
{
    /* SUB half of a fused `home = home & (home - 1)`: the AND emits it. */
    if (op_is_fused_dec_and_sub(f, op)) return 0;
    if (try_pair_sub_home(out, f, op)) return 0;
    if (gen_word_mem_rhs(out, f, op)) return 0;
    if (try_de_home_def(out, f, op))
        return 0;
    /* In-place `p -= K` (small K) on a TOS-parked word: step it in place. */
    if (op->src[1] < 0 && op->imm >= 1 && op->imm <= 4
        && try_tos_step_inplace(out, f, op, -(int)op->imm))
        return 0;
    /* In-place `p -= q` (register q) on a TOS-parked word (B.2). */
    if (op->src[1] >= 0 && try_tos_rmw_reg(out, f, op, 1))
        return 0;
    if (try_word_step_imm(out, f, op, 1))   /* dst = src0 - small K via dec hl */
        return 0;
    /* A word minus a constant is the word plus the negated constant: the add
       form needs no `and a`, and the 808x/gbz80 byte-wise subtract goes away. */
    if (op->src[1] == -1 && op->dst >= 0 && f->vregs[op->dst].width == 2
        && !opt_disabled("sub-as-add")) {
        Op t = *op;
        t.kind = IR_ADD;
        t.imm = (int64_t)(int16_t)(-op->imm);
        return gen_add(out, f, &t);
    }
    if (op->dst >= 0 && f->vregs[op->dst].width == 1) {
        /* Byte sub in A. Not commutative: A = src[0] - src[1]. If only
           src[1] is A-resident, spill it to its slot first so loading
           src[0] into A can't strand it (no slot otherwise). */
        if (op->src[1] == -1) {
            load_byte_to_a(out, f, op->src[0]);
            emit_byte_add_imm(out, (unsigned)(op->imm & 0xff), 1);
        } else {
            /* The subtrahend is in A and dies here: a - b = (-b) + a. Negate A
               in place (cpl; inc a is neg's size and time on every CPU) and add
               the minuend where it lives, so neither operand takes a slot.
               sub-neg opts out. */
            if (a_has(op->src[1]) && !a_has(op->src[0])
                && !opt_disabled("sub-neg")
                && !tos_store_vreg_live_after(f, op->src[1])) {
                emit(out, "cpl");
                emit(out, "inc\ta");
                invalidate_a_cache();
                byte_alu_operand(out, f, "add\ta,", op->src[0]);
                return finalize_byte_result(out, f, op, 0);
            }
            if (a_has(op->src[1]) && !a_has(op->src[0]))
                store_a_byte(out, f, op->src[1]);
            load_byte_to_a(out, f, op->src[0]);
            cache_a(op->src[0]);
            byte_alu_operand(out, f, "sub\t", op->src[1]);
        }
        return finalize_byte_result(out, f, op, 0);
    }
    if (op->dst >= 0 && f->vregs[op->dst].width == 4) {
        if (sap_pair == op) return sap_tail(out, f, op);
        if (gen_long_mem_rhs(out, f, op)) return 0;
        if (gen_long_fold(out, f, op)) return 0;
        if (op->src[1] == -1) {
            uint32_t k = (uint32_t)op->imm;
            /* In-place const SUB on a stack slot (mirror of the ADD
               form). `sub` clears carry on entry; later bytes sbc. */
            if (op->dst == op->src[0]
                && !L.la.cur_dst_dead
                && !dehl_has(op->src[0])
                && L.la.cur_stack_long_top != op->src[0]
                && !vreg_in_pr_bc(f, op->dst)
                && vreg_is_spilled(f, op->dst)) {
                /* As for the ADD: a producer that left the value in registers
                   without writing its slot makes the slot stale. */
                int off = slot_sp_off(f, op->dst);
                uint8_t k0 = (uint8_t)(k & 0xff);
                uint8_t k1 = (uint8_t)((k >> 8) & 0xff);
                uint8_t k2 = (uint8_t)((k >> 16) & 0xff);
                uint8_t k3 = (uint8_t)((k >> 24) & 0xff);
                emit(out, "ld\thl,%d", off);
                emit(out, "add\thl,sp");
                emit(out, "ld\ta,(hl)");
                emit(out, "sub\t%u", (unsigned)k0);
                emit(out, "ld\t(hl),a");
                emit(out, "inc\thl");
                emit(out, "ld\ta,(hl)");
                emit(out, "sbc\ta,%u", (unsigned)k1);
                emit(out, "ld\t(hl),a");
                emit(out, "inc\thl");
                emit(out, "ld\ta,(hl)");
                emit(out, "sbc\ta,%u", (unsigned)k2);
                emit(out, "ld\t(hl),a");
                emit(out, "inc\thl");
                emit(out, "ld\ta,(hl)");
                emit(out, "sbc\ta,%u", (unsigned)k3);
                emit(out, "ld\t(hl),a");
                invalidate_hl_bc();
                return 0;
            }
            /* Const-RHS: keep LHS in DEHL and load each K half
               into BC at the use site. No push/pop needed. */
            load_to_dehl(out, f, op->src[0]);
            /* DEHL = LHS (HL = LOW, DE = HIGH). */
            if ((IS_808x() || IS_GBZ80())) {
                /* gbz80/808x: no native 16-bit subtract (sbc hl,bc is
                   emulated) and ex de,hl is emulated. Subtract all 4
                   const bytes via sub/sbc a, landing HL=low/DE=high. */
                if (dsub_ok()) {
                    /* 8085: DSUB the low half. BC is free to stage the low
                       const in — a width-4 op already declares it clobbered
                       (op_clobbers `wide`), which is what lets the z80 branch
                       below use `ld bc,K` at this same site. */
                    emit(out, "ld\tbc,%u", (unsigned)(k & 0xffff));
                    emit(out, "sub\thl,bc");
                    invalidate_bc_cache();
                } else {
                emit(out, "ld\ta,l");
                emit(out, "sub\t%u", (unsigned)(k & 0xff));
                emit(out, "ld\tl,a");
                emit(out, "ld\ta,h");
                emit(out, "sbc\ta,%u", (unsigned)((k >> 8) & 0xff));
                emit(out, "ld\th,a");
                }
                emit(out, "ld\ta,e");
                emit(out, "sbc\ta,%u", (unsigned)((k >> 16) & 0xff));
                emit(out, "ld\te,a");
                emit(out, "ld\ta,d");
                emit(out, "sbc\ta,%u", (unsigned)((k >> 24) & 0xff));
                emit(out, "ld\td,a");
            } else if (((k >> 16) & 0xffff) == 0 && !opt_disabled("long-add-carry")) {
                /* K fits 16 bits: the high word only takes the borrow. */
                emit(out, "ld\tbc,%u", (unsigned)(k & 0xffff));
                emit(out, "or\ta");
                emit(out, "sbc\thl,bc");
                emit_skip(out, f, "nc", 1);
                emit(out, "dec\tde");
            } else {
                emit(out, "ld\tbc,%u", (unsigned)(k & 0xffff));
                emit(out, "or\ta");                     /* clear carry */
                emit(out, "sbc\thl,bc");                /* HL = LHS_LOW - K_LOW */
                emit_ex_de_hl(out);                 /* DE = result LOW, HL = LHS_HIGH */
                emit(out, "ld\tbc,%u",
                     (unsigned)((k >> 16) & 0xffff));
                emit(out, "sbc\thl,bc");                /* HL = LHS_HIGH - K_HIGH - borrow */
                emit_ex_de_hl(out);                 /* DEHL = result */
            }
            store_dehl_finalize(out, f, op->dst);
            return 0;
        }
        /* A parked long can be the operand of SUB without first popping it.
           Keep the parked four bytes in place, load the other operand into
           DEHL, and overwrite the parked bytes with the bytewise result.
           This handles both operand orders and avoids XTHL, which is not
           available on 8080/8085/VM1/GBZ80. */
        if (L.la.cur_stack_long_top >= 0
            && (L.la.cur_stack_long_top == op->src[0]
                || L.la.cur_stack_long_top == op->src[1])
            && op->src[0] >= 0 && op->src[1] >= 0
            && op->src[0] != op->src[1]) {
            int stacked = L.la.cur_stack_long_top;
            int other = (stacked == op->src[0]) ? op->src[1] : op->src[0];

            load_to_dehl_adj(out, f, other, 0);
            emit(out, "ld\tbc,hl");       /* preserve other low half */
            emit(out, "ld\thl,0");
            emit(out, "add\thl,sp");      /* HL = parked low half */
            if (stacked == op->src[0]) {
                emit(out, "ld\ta,(hl)");
                emit(out, "sub\tc");
                emit(out, "ld\t(hl),a");
                emit(out, "inc\thl");
                emit(out, "ld\ta,(hl)");
                emit(out, "sbc\ta,b");
                emit(out, "ld\t(hl),a");
                emit(out, "inc\thl");
                emit(out, "ld\ta,(hl)");
                emit(out, "sbc\ta,e");
                emit(out, "ld\t(hl),a");
                emit(out, "inc\thl");
                emit(out, "ld\ta,(hl)");
                emit(out, "sbc\ta,d");
                emit(out, "ld\t(hl),a");
            } else {
                emit(out, "ld\ta,c");
                emit(out, "sub\t(hl)");
                emit(out, "ld\t(hl),a");
                emit(out, "inc\thl");
                emit(out, "ld\ta,b");
                emit(out, "sbc\ta,(hl)");
                emit(out, "ld\t(hl),a");
                emit(out, "inc\thl");
                emit(out, "ld\ta,e");
                emit(out, "sbc\ta,(hl)");
                emit(out, "ld\t(hl),a");
                emit(out, "inc\thl");
                emit(out, "ld\ta,d");
                emit(out, "sbc\ta,(hl)");
                emit(out, "ld\t(hl),a");
            }
            emit_pop_hl(out);               /* result low */
            emit(out, "pop\tde");           /* result high */
            L.cur_sp_adjust -= 4;
            L.la.cur_stack_long_top = -1;
            invalidate_hl_cache();
            invalidate_de_cache();
            invalidate_bc_cache();
            store_dehl_finalize(out, f, op->dst);
            return 0;
        }
        /* FP-mode byte-direct long SUB fastpath. SUB is NOT
           commutative; we need src[0] - src[1]. Two sub-cases:
             a) src[0] in DEHL, src[1] in slot →
                ld a,<dehl byte>; sub/sbc a,(ix+s1+i); ld dst,a
             b) both in slots →
                ld a,(ix+s0+i); sub/sbc a,(ix+s1+i); ld dst,a
           src[1]-in-DEHL with src[0] in slot would need
           `ld a,(ix+s0+i); sub <dehl reg>` which works for the
           first byte but `sbc a,<reg>` for the carry chain —
           also works. So we can handle that too. */
        if (fp_active(f)
            && op->src[0] >= 0 && op->src[1] >= 0
            && op->dst >= 0) {
            int swap = 0;  /* if 1, src[1] is in dehl (rare) */
            int from_dehl = -1, from_slot = -1;
            if (dehl_has(op->src[0]) && !dehl_has(op->src[1])) {
                from_dehl = op->src[0]; from_slot = op->src[1];
            } else if (dehl_has(op->src[1])
                       && !dehl_has(op->src[0])) {
                /* DEHL has the subtrahend; A holds the minuend
                   from (ix+s0+i), and we subtract the DEHL reg
                   byte. Works the same opcode-wise. */
                from_dehl = op->src[1]; from_slot = op->src[0];
                swap = 1;
            } else if (!dehl_has(op->src[0])
                       && !dehl_has(op->src[1])) {
                from_slot = op->src[1];
            }
            if (from_slot >= 0 && !wide_slotless(f, from_slot)
                && !(from_dehl < 0 && wide_slotless(f, op->src[0]))
                && !(!L.la.cur_dst_dead && wide_slotless(f, op->dst))) {
                /* Walking offset of the (ix+d) operand: that's
                   always the slot src — subtrahend, or the minuend
                   when `swap`. */
                int slot_off_ix = slot_ix_off(f, from_slot);
                /* Minuend's slot; unused when it comes from DEHL. When
                   `swap`, the minuend is the slot operand. */
                int s0 = (from_dehl >= 0 && !swap)
                       ? -1                 /* minuend from DEHL */
                       : slot_ix_off(f, op->src[0]);
                int dd = L.la.cur_dst_dead
                       ? 0 : slot_ix_off(f, op->dst);
                int srcs_ok = fp_offset_fits(slot_off_ix)
                           && fp_offset_fits(slot_off_ix + 3)
                           && (from_dehl >= 0
                               || (fp_offset_fits(s0)
                                   && fp_offset_fits(s0 + 3)));
                int dst_ok = L.la.cur_dst_dead
                    ? 1
                    : (fp_offset_fits(dd)
                       && fp_offset_fits(dd + 3));
                if (srcs_ok && dst_ok) {
                    /* See ADD fastpath: prefer H/L for low half
                       when rs.hl matches from_dehl. Saves
                       the producer's ld bc,hl when paired with
                       the cur_dehl_dst_no_bc_stash lookahead. */
                    int use_hl = (from_dehl >= 0
                                  && L.rs.hl == from_dehl);
                    static const char *bc_byte[4] =
                        { "c", "b", "e", "d" };
                    static const char *hl_byte[4] =
                        { "l", "h", "e", "d" };
                    const char **sb = use_hl ? hl_byte : bc_byte;
                    for (int i = 0; i < 4; i++) {
                        /* Load minuend (src[0]) into A. */
                        if (from_dehl >= 0 && !swap)
                            emit(out, "ld\ta,%s", sb[i]);
                        else
                            emit(out, "ld\ta,(%s%+d)",
                                 frame_reg(), s0 + i);
                        /* Subtract subtrahend (src[1]). */
                        if (swap) {
                            /* src[1] in DEHL — use reg form. */
                            if (i == 0)
                                emit(out, "sub\t%s", sb[i]);
                            else
                                emit(out, "sbc\ta,%s", sb[i]);
                        } else {
                            int off = slot_off_ix + i;
                            if (i == 0)
                                emit(out, "sub\t(%s%+d)",
                                     frame_reg(), off);
                            else
                                emit(out, "sbc\ta,(%s%+d)",
                                     frame_reg(), off);
                        }
                        if (L.la.cur_dst_dead)
                            emit(out, "ld\t%s,a",
                                 bc_byte[i]);
                        else
                            emit(out, "ld\t(%s%+d),a",
                                 frame_reg(), dd + i);
                    }
                    publish_bytewise_long_dst(op->dst, L.la.cur_dst_dead);
                    return 0;
                }
            }
        }
        /* Fused load+sub: HL points at RHS slot, byte-wise sub/sbc
           through (hl) with LHS bytes from D/E/B/C. `sub` has no
           carry-in so the first byte sets borrow for the sbc chain. */
        if (!fp_active(f) && !dehl_has(op->src[1])) {
            if (!dehl_has(op->src[0]))
                load_to_dehl(out, f, op->src[0]);
            int off = slot_sp_off(f, op->src[1]);
            emit(out, "ld\thl,%d", off);
            emit(out, "add\thl,sp");        /* HL = &RHS */
            emit(out, "ld\ta,c");
            emit(out, "sub\t(hl)");         /* A = LHS_b0 - RHS_b0, sets C=borrow */
            emit(out, "ld\tc,a");
            emit(out, "inc\thl");
            emit(out, "ld\ta,b");
            emit(out, "sbc\ta,(hl)");
            emit(out, "ld\tb,a");
            emit(out, "inc\thl");
            emit(out, "ld\ta,e");
            emit(out, "sbc\ta,(hl)");
            emit(out, "ld\te,a");
            emit(out, "inc\thl");
            emit(out, "ld\ta,d");
            emit(out, "sbc\ta,(hl)");
            emit(out, "ld\td,a");
            /* BC=low / DE=high: the sinks' own opening move — signal it. */
            L.la.cur_dehl_bc_is_low = 1;
            store_dehl_finalize(out, f, op->dst);
            return 0;
        }
        /* Non-fused long SUB: push a (HIGH/LOW), load b into DEHL,
           inline the helper body. l_long_sub would clobber IX.
           b's load skips HL recovery — we pop HL from a.LSW next. */
        load_to_dehl(out, f, op->src[0]);
        emit(out, "push\tde");
        emit(out, "push\thl");
        L.la.cur_load_to_dehl_no_hl = 1;
        load_to_dehl_adj(out, f, op->src[1], 4);    /* BC = b.LSW */
        emit_pop_hl(out);                       /* HL = a.LSW */
        if ((IS_808x() || IS_GBZ80())) {
            /* gbz80/808x: sbc hl,bc and ex de,hl are emulated. Subtract
               byte-wise (a - b) — b is BC=low/DE=high, a's high half is
               the next stack word — landing HL=low/DE=high, no swaps. */
            if (dsub_ok()) {
                emit(out, "sub\thl,bc");            /* HL = a.LSW - b.LSW */
            } else {
            emit(out, "ld\ta,l");
            emit(out, "sub\tc");                    /* a_b0 - b_b0 */
            emit(out, "ld\tl,a");
            emit(out, "ld\ta,h");
            emit(out, "sbc\ta,b");                  /* a_b1 - b_b1 */
            emit(out, "ld\th,a");                   /* HL = LOW result */
            }
            emit(out, "pop\tbc");                   /* BC = a.MSW */
            emit(out, "ld\ta,c");
            emit(out, "sbc\ta,e");                  /* a_b2 - b_b2 */
            emit(out, "ld\te,a");
            emit(out, "ld\ta,b");
            emit(out, "sbc\ta,d");                  /* a_b3 - b_b3 */
            emit(out, "ld\td,a");                   /* DE = HIGH result */
            store_dehl_finalize(out, f, op->dst);
        } else {
            emit(out, "or\ta");                     /* clear carry */
            emit(out, "sbc\thl,bc");                /* HL = a-b LOW */
            emit_ex_de_hl(out);                 /* DE = LOW, HL = b.MSW */
            emit(out, "ld\tbc,hl");                 /* BC = b.MSW */
            emit_pop_hl(out);                   /* HL = a.MSW */
            emit(out, "sbc\thl,bc");                /* HL = a-b MSW */
            emit_ex_de_hl(out);                 /* DEHL = result */
            store_dehl_finalize(out, f, op->dst);
        }
        return 0;
    }
    /* Subtrahend already in BC, minuend in HL: subtract straight from BC, no
       staging of src1 into DE (DE preserved — a DE-resident accumulator across
       the sub survives). sub is NOT commutative, so ONLY this role mapping
       (HL=minuend, BC=subtrahend) works — no swap. z80-family: `and a; sbc hl,bc`.
       808x/gbz80 (sbc hl,de is emulated): the same byte-wise subtract off C/B
       instead of E/D — into DE when that's the dst (mirrors the load_binop path
       below). Rabbit 4000+ has native `sub hl,de` (a helper call on r2k/r3k)
       but no BC form → falls through. */
    if (op->src[1] >= 0 && bc_has(op->src[1]) && !IS_RABBIT4K()
        && L.pending_spill_v < 0) {
        ss_note_cache_read(f, op->src[1]);
        load_to_hl(out, f, op->src[0]);       /* minuend → HL (preserves BC) */
        if (IS_808x() || IS_GBZ80()) {
            if (dsub_ok()) {
                /* DSUB reads the subtrahend where it already sits, so this
                   path clobbers nothing the byte-wise form did not. A PR_DE
                   dst takes the result out of HL — HL held the minuend, which
                   the byte-wise form left alone, so its belief must go. */
                emit(out, "sub\thl,bc");
                if (vreg_is_pr_de(f, op->dst)) {
                    emit_hl_to_de(out);
                    invalidate_hl_cache();
                    cache_de(op->dst);
                    return 0;
                }
                invalidate_hl_keep_de();
                commit_hl_result(out, f, op->dst);
                return 0;
            }
            if (vreg_is_pr_de(f, op->dst)) {
                emit(out, "ld\ta,l"); emit(out, "sub\tc"); emit(out, "ld\te,a");
                emit(out, "ld\ta,h"); emit(out, "sbc\ta,b"); emit(out, "ld\td,a");
                cache_de(op->dst);
                return 0;
            }
            emit(out, "ld\ta,l"); emit(out, "sub\tc"); emit(out, "ld\tl,a");
            emit(out, "ld\ta,h"); emit(out, "sbc\ta,b"); emit(out, "ld\th,a");
        } else {
            emit(out, "and\ta");
            emit(out, "sbc\thl,bc");
        }
        commit_hl_result(out, f, op->dst);
        return 0;
    }
    if (try_binop_ixd_fold(out, f, op, "sub\t", "sbc\ta,")) return 0;
    load_binop_operands(out, f, op);
    if (IS_RABBIT4K()) {
        emit(out, "sub\thl,de");        /* Rabbit 4000+ native, DE preserved */
    } else if ((IS_808x() || IS_GBZ80())) {
        /* gbz80/808x: `sbc hl,de` is emulated (push/pop x4 + helper).
           Subtract byte-wise; write straight into DE when that's the dst
           (skips the ex de,hl that the sbc-path would need). */
        /* `sub hl,de` needs no staging when the subtrahend is already in DE (1 byte, 10 cycles on
           KR580VM1); the 8085 must first `ld bc,de`. Rabbit has its own branch. */
        if (CPU_HAS_SUB_HL_DE() && !IS_RABBIT()) {
            /* Subtract where the operands already are. Unlike the BC staging
               below this needs no free register, so it fires on every word
               subtract, and a PR_DE dst can afford the move out of HL because
               the subtract itself cost one byte. */
            emit(out, "sub\thl,de");
            invalidate_hl_keep_de();
            if (vreg_is_pr_de(f, op->dst)) {
                emit_hl_to_de(out);
                invalidate_hl_cache();
                cache_de(op->dst);
                return 0;
            }
            commit_hl_result(out, f, op->dst);
            return 0;
        }
        if (dsub_ok() && !vreg_is_pr_de(f, op->dst)
            && !func_has_bc_home(f) && L.rs.bc < 0) {
            /* Stage the subtrahend into BC and DSUB: 3B/18c against the
               byte-wise 6B/24c. Only where BC is ours to take — no BC home in
               the function and nothing parked there right now. A PR_DE dst is
               excluded: routing the result back out of HL spends the saving
               again (5B/26c). */
            emit(out, "ld\tbc,de");
            emit(out, "sub\thl,bc");
            invalidate_bc_cache();
            invalidate_hl_keep_de();
            commit_hl_result(out, f, op->dst);
            return 0;
        }
        if (vreg_is_pr_de(f, op->dst)) {
            emit(out, "ld\ta,l");
            emit(out, "sub\te");
            emit(out, "ld\te,a");
            emit(out, "ld\ta,h");
            emit(out, "sbc\ta,d");
            emit(out, "ld\td,a");
            cache_de(op->dst);
            return 0;
        }
        emit(out, "ld\ta,l");
        emit(out, "sub\te");
        emit(out, "ld\tl,a");
        emit(out, "ld\ta,h");
        emit(out, "sbc\ta,d");
        emit(out, "ld\th,a");
    } else {
        emit(out, "and\ta");
        emit(out, "sbc\thl,de");
    }
    /* PR_DE dst: same swap as IR_ADD. */
    commit_hl_result(out, f, op->dst);
    return 0;
}

/* Native hardware multiply (IR_MUL). Only emitted (by build_muldiv_integer)
   for CPUs with a hardware multiply and the corresponding operand widths:
     - kc160 word (src width 2): `mul de,hl` — DEHL = DE*HL, low 16 in HL.
       (Low 16 is sign-agnostic, so the unsigned form serves both.)
     - char (src width 1) 8x8 -> 16, result in HL:
         kc160  : mul hl / muls hl   (H*L, signed picks muls)
         z180/ez80: mlt hl           (unsigned 8x8)
         z80n   : mul de             (unsigned 8x8; round-trip via ex de,hl)
   The char path stages H=src0, L=src1 WITHOUT touching DE: src0 rides in A
   across the (HL-clobbering) load of src1, then flips into H. This keeps a
   DE-resident value (e.g. a reduction accumulator) intact. */
static int gen_mul(FILE *out, Func *f, const Op *op)
{
    int uns = (op->imm != 0);

    /* narrow-byte may have made one operand of a word multiply a byte: that is still
       a word multiply. */
    if (f->vregs[op->src[0]].width == 2
        || ((IS_KC160() || IS_R800()) && f->vregs[op->src[1]].width == 2)) {
        /* kc160/r800 16x16 -> low 16, or (r800 only) the full 32-bit widening
           product straight from the instruction - dst width tells them
           apart (emit_ir_mul's width-4 caller is the narrow-mul widening
           path in ir_build.c). */
        load_binop_operands(out, f, op);        /* HL = src0, DE = src1 */
        if (IS_R800()) {
            emit(out, "muluw\thl,de");
        } else {
            emit(out, "mul\tde,hl");
        }
        if (IS_R800() && f->vregs[op->dst].width == 4) {
            invalidate_hl_cache();
            invalidate_de_cache();
            store_dehl_finalize(out, f, op->dst);
            return 0;
        }
        invalidate_de_cache();                  /* DE now holds the high 16 */
        commit_hl_result(out, f, op->dst);
        return 0;
    }

    /* 8x8 -> 16. Stage H=src0, L=src1 (src0 rides in A over src1's load). */
    load_byte_to_a(out, f, op->src[0]);         /* A = src0 */
    load_to_hl(out, f, op->src[1]);             /* L = src1 (A preserved) */
    if (IS_R800()) {
        /* No 8x8 multiply: widen src0 into DE and take muluw's low 16. The
           byte sources are zero-extended, so the low half is the product. */
        emit(out, "ld\te,a");
        emit(out, "ld\td,0");
        invalidate_a_cache();
        invalidate_de_cache();
        emit(out, "muluw\thl,de");
        invalidate_hl_cache();
        commit_hl_result(out, f, op->dst);
        return 0;
    }
    emit(out, "ld\th,a");                       /* H = src0 -> HL = src0:src1 */
    invalidate_a_cache();

    if (IS_Z80N()) {
        /* z80n has only `mul de`. The paired ex de,hl restores any cached
           DE value (ex; mul de clobbers DE; ex puts the product in HL and
           the original DE back). */
        emit_ex_de_hl(out);
        emit(out, "mul\tde");                   /* DE = D*E */
        emit_ex_de_hl(out);                 /* HL = product, DE restored */
    } else if (IS_KC160()) {
        emit(out, uns ? "mul\thl" : "muls\thl");/* HL = H*L */
    } else {
        emit(out, "mlt\thl");                   /* z180/ez80: HL = H*L */
    }
    commit_hl_result(out, f, op->dst);
    return 0;
}

/* dst = imm - src[0]  (reverse subtract; `const - var`). Loads only the
   variable — the constant is the immediate, so no const-in-HL and no
   push/pop to preserve it across the var load. Width 2. */
static int gen_rsub(FILE *out, Func *f, const Op *op)
{
    uint16_t k = (uint16_t)op->imm;
    /* Byte result: K - x in A. Only x's low byte matters. rsub-byte opts out. */
    if (op->dst >= 0 && f->vregs[op->dst].width == 1
        && op->src[0] >= 0 && !opt_disabled("rsub-byte")) {
        int s = op->src[0];
        if (a_has(s)) {
            if (tos_store_vreg_live_after(f, s))
                store_a_byte(out, f, s);          /* x is needed again: keep a copy */
            emit(out, "cpl");
            emit(out, "inc\ta");                  /* A = -x */
            emit(out, "add\ta,%u", (unsigned)(k & 0xff));
            invalidate_a_cache();
        } else {
            emit(out, "ld\ta,%u", (unsigned)(k & 0xff));
            invalidate_a_cache();
            byte_alu_operand(out, f, "sub\t", s);
        }
        return finalize_byte_result(out, f, op, 0);
    }
    if (!(IS_808x() || IS_GBZ80())) {
        /* Native 16-bit subtract: DE = var, HL = imm, HL -= DE. */
        load_to_de(out, f, op->src[0]);
        emit(out, "ld\thl,%u", (unsigned)k);
        emit(out, "or\ta");
        emit(out, "sbc\thl,de");
    } else {
        /* gbz80/808x: byte-wise imm - var. Land straight in DE when
           that's the dst (skips the emulated ex de,hl). */
        load_to_hl(out, f, op->src[0]);
        if (vreg_is_pr_de(f, op->dst)) {
            emit(out, "ld\ta,%u", (unsigned)(k & 0xff));
            emit(out, "sub\tl");
            emit(out, "ld\te,a");
            emit(out, "ld\ta,%u", (unsigned)((k >> 8) & 0xff));
            emit(out, "sbc\ta,h");
            emit(out, "ld\td,a");
            cache_de(op->dst);
            return 0;
        }
        emit(out, "ld\ta,%u", (unsigned)(k & 0xff));
        emit(out, "sub\tl");
        emit(out, "ld\tl,a");
        emit(out, "ld\ta,%u", (unsigned)((k >> 8) & 0xff));
        emit(out, "sbc\ta,h");
        emit(out, "ld\th,a");
    }
    commit_hl_result(out, f, op->dst);
    return 0;
}

/* Byte shift+test fuse — the byte/E-home analog of the word `add hl,hl`
   peephole. The crc8/LFSR bit-step `crc = (crc & 0x80) ? (crc<<1)^P : crc<<1`
   lowers to AND-0x80 + branch with BOTH successors leading with `crc<<1`.
   `sla e` does the shift AND sets CF = old bit-7 (= the test), so emit it
   once here and skip the per-arm SHL — reaching sdcc's
   `sla e; jr nc,+; ld a,e; xor P; ld e,a; +:`. Requires the home resident
   in its register (so `sla` acts on the live value) and CB shifts; otherwise
   the caller falls back to the through-A `add a,a` bit test. Returns 1 if it
   fired (the AND op and its branch are then fully emitted). */
static int try_byte_shift_test_fuse(FILE *out, const Func *f, const Op *op)
{
    if (!byte_home_holds(op->src[0])) return 0;
    PhysReg pr = byte_home_phys(f, op->src[0]);
    if (pr == IR_PR_NONE) return 0;
    if (!cur_bb || cur_bb->succ[0] < 0 || cur_bb->succ[1] < 0) return 0;
    if (L.la.shl_skip_n + 2 > SHL_SKIP_CAP) return 0;
    /* The shift leaves the home unsaved, too late for an exit in mid block. */
    if (op < cur_bb->ops || op >= cur_bb->ops + cur_bb->n_ops
        || branch_is_mid_block(cur_bb, (int)(op - cur_bb->ops) + 1)) return 0;

    int skip_id = L.la.cur_branch_test_label;            /* bit7==0 → crc<<1 only */
    int poly_id = (cur_bb->succ[0] == skip_id)
                  ? cur_bb->succ[1] : cur_bb->succ[0];
    const BB *bb_skip = NULL, *bb_poly = NULL;
    for (int bi = 0; bi < f->n_bbs; bi++) {
        if (f->bbs[bi].id == skip_id) bb_skip = &f->bbs[bi];
        if (f->bbs[bi].id == poly_id) bb_poly = &f->bbs[bi];
    }
    if (!bb_skip || !bb_poly || bb_skip->n_ops == 0 || bb_poly->n_ops == 0)
        return 0;
    const Op *s = &bb_skip->ops[0], *p = &bb_poly->ops[0];
    /* skip arm: in-place `crc <<= 1`; poly arm: `t = crc << 1` (then `^P`). */
    if (!(s->kind == IR_SHL && s->src[0] == op->src[0] && s->src[1] == -1
          && s->imm == 1 && s->dst == op->src[0]))
        return 0;
    if (!(p->kind == IR_SHL && p->src[0] == op->src[0] && p->src[1] == -1
          && p->imm == 1))
        return 0;

    /* home <<= 1, CF = old bit7. z80-family: `sla home` shifts in place.
       808x has no CB shifts, so shift through A and commit back — still ONE
       shift, vs the generic path that computes crc<<1 only for the test then
       makes both arms recompute it. */
    if (IS_808x()) {
        const char *hr = byte_home_reg(pr);
        emit(out, "ld\ta,%s", hr);
        emit(out, "add\ta,a");
        emit(out, "ld\t%s,a", hr);
    } else {
        emit(out, "sla\t%s", byte_home_reg(pr));
    }
    byte_home_bc_written(pr);
    if (byte_home_slotbacked(pr)) L.cur_de_byte_home_dirty = 1;
    invalidate_a_cache();
    const char *cc = (g_hc.branch_test_kind == IR_BR_ZERO) ? "nc" : "c";
    emit(out, "jp\t%s,L_f%d_bb_%d", cc, L.func_emit_idx, skip_id);
    for (int k = 0; k < 2; k++) {
        const BB *b = k ? bb_poly : bb_skip;
        shl_skip[L.la.shl_skip_n].bb_id = b->id;
        shl_skip[L.la.shl_skip_n].op_idx = 0;
        shl_skip[L.la.shl_skip_n].cache_vreg = op->src[0];
        shl_skip[L.la.shl_skip_n].is_byte = 1;
        shl_skip[L.la.shl_skip_n].is_bc = 0;
        L.la.shl_skip_n++;
    }
    L.la.cur_skip_next_op = 1;   /* the BR_ZERO is now the emitted jp */
    return 1;
}

/* Fused Kernighan bit-clear `home = home & (home - 1)` (fused_dec_and_sub):
   HL = value - 1 from the DE home, then the byte-wise AND into E/D. HL and A
   are clobbered; DE ends as the updated home. The SUB half emitted nothing. */
static int try_de_home_dec_and(FILE *out, Func *f, const Op *op)
{
    if (!fused_dec_and_sub(f, op)) return 0;
    if (L.lazy_spill_on && L.pending_spill_v >= 0) pending_spill_resolve();
    emit(out, "ld\th,d");
    emit(out, "ld\tl,e");
    emit(out, "dec\thl");
    emit(out, "ld\ta,e");
    emit(out, "and\tl");
    emit(out, "ld\te,a");
    emit(out, "ld\ta,d");
    emit(out, "and\th");
    emit(out, "ld\td,a");
    invalidate_a_cache();
    invalidate_hl_cache();
    if (bc_has(op->dst)) invalidate_bc_cache();
    cache_de(op->dst);
    byte_home_note(op->dst);
    L.cur_de_byte_home_dirty = 1;
    return 1;
}

/* Bitwise ops — z80 only operates on A, so do it byte-by-byte. */
static int gen_bitop(FILE *out, Func *f, const Op *op)
{
    const char *mnem = (op->kind == IR_AND) ? "and"
                     : (op->kind == IR_OR)  ? "or"
                     :                        "xor";

    /* Mask half of a fused masked write-back (`v = s & K; a[i] = v`): emit
       nothing — the immediately-following store synthesises the masked value
       from the home (E/D) and stores it DE-cleanly. The mask result (single-use,
       HL-homed) is never materialised. */
    if (op_is_fused_mask(f, op))
        return 0;
    if (try_de_home_dec_and(out, f, op))
        return 0;
    if (dh_bitop(out, op)) return 0;
    /* The XOR/OR of a deferred high-byte merge (see hibyte_hl_ok): the byte is in A,
       the zero-extend and the shift emitted nothing. */
    if (L.la.cur_hibyte_shl && (op->kind == IR_XOR || op->kind == IR_OR)
        && op->src[1] >= 0 && op->src[1] + 1 == L.la.cur_hibyte_shl) {
        int byte_v = L.la.cur_hibyte_byte - 1;
        L.la.cur_hibyte_byte = L.la.cur_hibyte_shl = 0;
        hibyte_hl_emit(out, f, byte_v, op);
        return 0;
    }

    if (op->dst >= 0 && f->vregs[op->dst].width == 1) {
        /* Byte bitwise in A — no widening, no high-byte work.
           All three are commutative; prefer the A-resident operand. */
        char pfx[8];
        snprintf(pfx, sizeof pfx, "%s\t", mnem);
        if (op->src[1] == -1) {
            unsigned m = (unsigned)(op->imm & 0xff);
            /* crc8/LFSR bit-step: fuse the bit-7 test with the common
               `crc<<1` shift into `sla e; jp` (skips the per-arm SHL).
               Falls through to the through-A bit test when the home isn't
               resident, CB is absent, or the arms don't match. */
            if (op->kind == IR_AND && m == 0x80 && g_hc.branch_test_kind != 0
                && try_byte_shift_test_fuse(out, f, op))
                return 0;
            load_byte_to_a(out, f, op->src[0]);
            /* Single-bit test feeding a branch: bit 7 via `add a,a`, bit 0
               via `rrca` (bit→CF), branch on carry — 1B/4T vs `and mask` +
               Z-branch, CPU-portable. Safe: cur_branch_test_kind ⇒ the AND
               result is dead after the branch (only CF is read). */
            if (op->kind == IR_AND && g_hc.branch_test_kind != 0
                && (m == 0x80 || m == 0x01)) {
                emit(out, m == 0x80 ? "add\ta,a" : "rrca");
                const char *cc =
                    (g_hc.branch_test_kind == IR_BR_ZERO) ? "nc" : "c";
                emit(out, "jp\t%s,L_f%d_bb_%d", cc, L.func_emit_idx,
                     L.la.cur_branch_test_label);
                L.la.cur_skip_next_op = 1;
                invalidate_a_cache();
                return 0;
            }
            emit(out, "%s%u", pfx, m);
            /* and/or/xor set Z and S from the result now in A, so a following
               truth-test of this byte needs no `or a`. sub/add/cp do not
               qualify — what they leave in A is not what they flagged, or they
               also move carry. */
            if (op->kind == IR_AND || op->kind == IR_OR || op->kind == IR_XOR)
                L.rs.z_from_a = 1;
        } else {
            int s0 = op->src[0], s1 = op->src[1];
            if (!a_has(s0) && a_has(s1)) { int t = s0; s0 = s1; s1 = t; }
            load_byte_to_a(out, f, s0);
            cache_a(s0);
            byte_alu_operand(out, f, pfx, s1);
        }
        return finalize_byte_result(out, f, op, 0);
    }
    if (op->dst >= 0 && f->vregs[op->dst].width == 4) {
        if (gen_long_mem_rhs(out, f, op)) return 0;
        if (gen_long_fold(out, f, op)) return 0;
        /* Long AND-mask + immediately-following BR_ZERO/COND fastpath
           (`(crc & 1UL) ? ...` bit-test). When the mask hits exactly one
           of the 4 bytes, byte-AND that byte and branch on Z — vs the full
           DEHL load + 4-byte AND + spill + reload + or + jp. */
        if (op->kind == IR_AND
            && op->src[1] == -1
            && g_hc.branch_test_kind != 0) {
            uint32_t kk = (uint32_t)op->imm;
            uint8_t b4[4];
            b4[0] = (uint8_t)(kk & 0xff);
            b4[1] = (uint8_t)((kk >> 8) & 0xff);
            b4[2] = (uint8_t)((kk >> 16) & 0xff);
            b4[3] = (uint8_t)((kk >> 24) & 0xff);
            int nz_idx = -1, nz_count = 0;
            for (int i = 0; i < 4; i++) {
                if (b4[i] != 0) { nz_idx = i; nz_count++; }
            }
            if (nz_count == 1) {
                /* Single non-zero byte. Read it without disturbing
                   the rest of the long. When dehl_has(src), the
                   cache invariant is: BC = low half (B=byte1,
                   C=byte0), DE = high half (D=byte3, E=byte2).
                   HL may or may not be physically valid after a
                   store_dehl (it gets clobbered by slot stores),
                   so always pull byte0/byte1 from BC, not HL.
                   Slot layout: slot+i = byte i. */
                static const char *dehl_byte_regs[4] =
                    { "c", "b", "e", "d" };
                /* A single-bit mask is `bit n,<src>`: same Z, one byte and
                   several cycles cheaper than load-to-A + and, and it leaves
                   A and CF alone instead of clobbering A and clearing CF.
                   Sound ONLY here because this path fuses the test with the
                   branch below and returns — the AND's value is dead, nothing
                   reads the masked result. `bit` needs the CB prefix (absent
                   on 8080/8085) and the (ix+d) form needs DD as well (absent
                   on gbz80, which has no index register anyway). */
                int bidx = single_bit_index((unsigned)b4[nz_idx]);
                int can_bit = bidx >= 0 && !IS_808x();
                int emitted = 0, did_bit = 0;
                if (dehl_has(op->src[0])) {
                    if (can_bit) {
                        emit(out, "bit\t%d,%s", bidx,
                             dehl_byte_regs[nz_idx]);
                        did_bit = 1;
                    } else {
                        emit(out, "ld\ta,%s", dehl_byte_regs[nz_idx]);
                    }
                    emitted = 1;
                } else if (fp_active(f)) {
                    int ix_off = slot_ix_off(f, op->src[0])
                               + nz_idx;
                    if (fp_offset_fits(ix_off)) {
                        if (can_bit && !IS_GBZ80()) {
                            emit(out, "bit\t%d,(%s%+d)", bidx,
                                 frame_reg(), ix_off);
                            did_bit = 1;
                        } else {
                            emit(out, "ld\ta,(%s%+d)",
                                 frame_reg(), ix_off);
                        }
                        emitted = 1;
                    }
                } else {
                    int off = slot_off(f, op->src[0])
                            + L.cur_sp_adjust + nz_idx;
                    emit(out, "ld\thl,%d", off);
                    emit(out, "add\thl,sp");
                    if (can_bit) {
                        emit(out, "bit\t%d,(hl)", bidx);
                        did_bit = 1;
                    } else {
                        emit(out, "ld\ta,(hl)");
                    }
                    hl_about_to_change(-1);
                    emitted = 1;
                }
                if (emitted) {
                    if (!did_bit)
                        emit(out, "and\t%u",
                             (unsigned)b4[nz_idx]);
                    const char *cc =
                        (g_hc.branch_test_kind == IR_BR_ZERO)
                            ? "z" : "nz";
                    emit(out, "jp\t%s,L_f%d_bb_%d",
                         cc, L.func_emit_idx,
                         L.la.cur_branch_test_label);
                    L.la.cur_skip_next_op = 1;
                    return 0;
                }
            }
        }
        /* Long bitwise — byte-wise through A. Literal-RHS variant
           can skip identity bytes (0xff for AND, 0x00 for OR/XOR)
           and zero-store for AND-with-0. Variable-RHS variant
           saves src[0] DEHL on stack, loads src[1] DEHL, then
           combines byte by byte while popping the saved src[0]. */
        if (op->src[1] == -1) {
            uint32_t kk = (uint32_t)op->imm;
            uint8_t b[4];
            b[0] = (uint8_t)(kk & 0xff);
            b[1] = (uint8_t)((kk >> 8) & 0xff);
            b[2] = (uint8_t)((kk >> 16) & 0xff);
            b[3] = (uint8_t)((kk >> 24) & 0xff);
            uint8_t identity = (op->kind == IR_AND) ? 0xff : 0x00;
            static const char *regs[4] = { "l", "h", "e", "d" };
            /* Fuse the op straight into the store walk: read each value
               byte, apply the immediate, store via (hl+) — skipping the
               register write-back AND the separate store_dehl walk. The
               result lives only in its slot afterwards (caches
               invalidated), which is provably fine when no adjacent op
               wants it register-resident (!dst_dead_safe). Gated to the
               case where store_dehl would otherwise emit the generic sp
               byte walk: not fp (ix store is 2 ops), not the sp+0 TOS
               pop/push trick, not a Rabbit/kc160 native sp-rel store.
               In sp-mode load_to_dehl leaves BC=low (C=b0,B=b1), DE=high
               (E=b2,D=b3) — the no-bc-stash skip only fires under fp. */
            if (!fp_active(f) && !L.la.cur_dehl_dst_dead_safe
                && !L.la.cur_dehl_push_to_stack && op->dst >= 0
                && !vreg_is_pr_dehl(f, op->dst)
                && !vreg_is_pr_de(f, op->dst)
                && !vreg_in_pr_bc(f, op->dst)) {
                require_slot(f, op->dst);
                int doff = slot_sp_off(f, op->dst);
                /* The sp+0 TOS pop/push store beats the fused byte walk on
                   the z80 family, but on 808x its dearer push/pop loses to the
                   fused walk, so let 808x fuse even at sp+0. */
                int tos  = (doff == 0 && tos_pushpop_ok(f) && !IS_808x());
                int sprel = (doff >= 0 && doff + 2 <= sp_rel_max(f));
                if (doff >= 0 && !tos && !sprel) {
                    static const char *vb[4] = { "c", "b", "e", "d" };
                    load_to_dehl(out, f, op->src[0]);
                    emit(out, "ld\thl,%d", doff);
                    emit(out, "add\thl,sp");
                    for (int i = 0; i < 4; i++) {
                        emit(out, "ld\ta,%s", vb[i]);
                        if (b[i] != identity)
                            emit(out, "%s\t%u", mnem, (unsigned)b[i]);
                        emit(out, i < 3 ? "ld\t(hl+),a" : "ld\t(hl),a");
                    }
                    invalidate_hl_bc();
                    invalidate_de_cache();   /* clears rs.de AND rs.dehl */
                    return 0;
                }
            }
            load_to_dehl(out, f, op->src[0]);
            for (int i = 0; i < 4; i++) {
                if (b[i] == identity) continue;
                if (op->kind == IR_AND && b[i] == 0) {
                    emit(out, "ld\t%s,0", regs[i]);
                    continue;
                }
                /* Single-bit shortcut: OR one bit → `set n,r`, AND one bit
                   clear → `res n,r` (XOR has no toggle-bit op). set/res are
                   CB-prefix, absent on 808x; the fallback below is all-CPU. */
                uint8_t v = b[i];
                uint8_t bit_mask = (op->kind == IR_AND)
                                 ? (uint8_t)(~v & 0xff)
                                 : v;
                if ((!IS_808x()) &&
                    op->kind != IR_XOR &&
                    bit_mask != 0 &&
                    (bit_mask & (bit_mask - 1)) == 0) {
                    int bit = 0;
                    while ((bit_mask >> bit) != 1) bit++;
                    emit(out, "%s\t%d,%s",
                         (op->kind == IR_AND) ? "res" : "set",
                         bit, regs[i]);
                    continue;
                }
                emit(out, "ld\ta,%s", regs[i]);
                emit(out, "%s\t%u", mnem, (unsigned)b[i]);
                emit(out, "ld\t%s,a", regs[i]);
            }
            /* If the mask left the low word (bytes 0,1 = L,H) at identity, the
               low half is unchanged since load_to_dehl, which already parked
               BC=low — so the finalize re-park (`ld bc,hl`) is redundant. Tell
               cache_dehl_no_spill to skip it (only that path reads the flag, and
               it is the one store_dehl_finalize takes for a dead-safe dst). */
            if (b[0] == identity && b[1] == identity
                && (L.la.cur_dehl_dst_dead_safe || vreg_is_pr_dehl(f, op->dst)))
                L.la.cur_dehl_dst_no_bc_stash = 1;
            store_dehl_finalize(out, f, op->dst);
            return 0;
        }
        /* Stack-resident LHS variant: one src sits on the data
           stack from an earlier IR_PUSH_DEHL_LONG. Read its bytes
           via (hl) on the stack while the other src (from DEHL)
           goes through A. Skips the POP+reload+re-push the generic
           path would otherwise force.
           Valid in FP mode too (sp-relative reads) — and must come
           before the fp byte-direct path, which would read the
           stale (ix+d) slot the PUSH elided the write to. */
        int optb_dehl_src = -1;
        if (L.la.cur_stack_long_top >= 0) {
            if (L.la.cur_stack_long_top == op->src[0]
                && op->src[1] != L.la.cur_stack_long_top)
                optb_dehl_src = op->src[1];
            else if (L.la.cur_stack_long_top == op->src[1]
                && op->src[0] != L.la.cur_stack_long_top)
                optb_dehl_src = op->src[0];
        }
        if (optb_dehl_src >= 0) {
            load_to_dehl_adj(out, f, optb_dehl_src, 0);
            emit(out, "push\tde");           /* save src[1] high */
            emit(out, "push\thl");           /* save src[1] low */
            L.cur_sp_adjust += 4;
            /* Stack low→high: [s1.b0, s1.b1, s1.b2, s1.b3,
                                s0.b0, s0.b1, s0.b2, s0.b3]
               Address src[0].b0 at sp+4. */
            emit(out, "ld\thl,4");
            emit(out, "add\thl,sp");
            emit_sp(out, -2, "pop\tbc");            /* C=s1.b0, B=s1.b1 */
            emit(out, "ld\ta,c");
            emit(out, "%s\t(hl)", mnem);
            emit(out, "ld\te,a");
            emit(out, "inc\thl");
            emit(out, "ld\ta,b");
            emit(out, "%s\t(hl)", mnem);
            emit(out, "inc\thl");
            emit(out, "ld\td,a");
            emit_sp(out, -2, "pop\tbc");            /* C=s1.b2, B=s1.b3 */
            emit(out, "ld\ta,c");
            emit(out, "%s\t(hl)", mnem);
            emit(out, "inc\thl");
            emit(out, "ld\tc,a");
            emit(out, "ld\ta,b");
            emit(out, "%s\t(hl)", mnem);
            /* Normalise to canonical DEHL (HL=low, DE=high). On gbz80
               ex de,hl is a 56T push/pop emulation; build the layout
               directly instead (A=b3, C=b2, D=b1, E=b0 here). */
            if (IS_GBZ80()) {
                emit_de_to_hl(out);            /* HL = b1b0 = low half */
                emit(out, "ld\td,a");          /* D = b3 */
                emit(out, "ld\te,c");          /* E = b2  -> DE = high */
            } else {
                emit(out, "ld\th,a");
                emit(out, "ld\tl,c");
                emit_ex_de_hl(out);           /* DEHL = result */
            }
            /* Drop the data-stack frame. */
            emit(out, "pop\tbc");
            emit(out, "pop\tbc");
            L.cur_sp_adjust -= 4;
            L.la.cur_stack_long_top = -1;
            store_dehl_finalize(out, f, op->dst);
            return 0;
        }
        /* FP-mode byte-direct: walk bytes through A using either
           (ix+d) or DEHL registers:
             ld a,(ix+s0+i)   OR   ld a,<reg from dehl>
             <op> a,(ix+s1+i) OR   <op> a,<reg from dehl>
             ld <dest>,a      (dest = (ix+d+i) live / dehl reg dead)
           AND/OR/XOR are commutative — either src can occupy DEHL,
           the other walks via (ix+d). */
        if (fp_active(f)
            && (op->kind == IR_AND || op->kind == IR_OR
                || op->kind == IR_XOR)
            && op->src[0] >= 0 && op->src[1] >= 0
            && op->dst >= 0) {
            if (try_fp_bytewise_commutative(out, f, op, mnem, mnem))
                return 0;
        }
        /* Variable RHS. The cache-hit path (dehl_has(src[0]))
           can skip load_to_dehl's HL recovery if we stage the
           low-half push from BC (which the cache invariant
           guarantees holds src[0].low) — saves 2 bytes vs the
           recovered HL + push hl form.
           Commutative swap FIRST: if only src[1] is DEHL-cached,
           consume it as the staged operand — loading the uncached
           src[0] first clobbers the cache, and src[1]'s SLOT may be
           stale (an explicit IR_POP materialises registers only;
           the matching PUSH elided the spill). */
        int bsrc0 = op->src[0], bsrc1 = op->src[1];
        if (!dehl_has(bsrc0) && dehl_has(bsrc1)) {
            int t = bsrc0; bsrc0 = bsrc1; bsrc1 = t;
        }
        int src0_cached = dehl_has(bsrc0);
        if (!src0_cached)
            load_to_dehl(out, f, bsrc0);
        /* The LHS now sits in the canonical resting form: DE = high half and
           BC = low half (the DEHL cache invariant, so BC holds the low half),
           with HL a redundant copy of the low half. So HL is EXPENDABLE — the value survives its
           loss — which is what lets the fused path below address the RHS
           through HL and leave the LHS entirely in registers. */
        int src1_inline_pushed = (!fp_active(f)
                                  && L.la.cur_dehl_inline_push == bsrc1
                                  && L.cur_sp_adjust == L.la.cur_dehl_inline_push_base_sp);
        /* Fused load+op: point HL at the RHS slot and `<op> (hl)` byte-wise
           against the LHS bytes where they already live — C/B (low) and E/D
           (high) — writing each result byte back IN PLACE, so the pair ends in
           the resting form with no shuffle. This is gen_add's fused shape;
           the bitop version writes each result byte in place, so no push,
           pop or swap is needed for a long AND/OR/XOR. md5's MD5Transform
           alone carries 224 of these.
           Fires only when the RHS is sp-relative (not fp, where computing HL
           from IX costs more) and not DEHL-cached. Inline-push variant: src[1]
           was parked at TOS by store_dehl_finalize (chain-OR accumulate) and
           sits at sp+0 now that this path pushes nothing; it is dropped before
           store_dehl_finalize so a chained dst push lands at sp+0 too. */
        if (!fp_active(f) && (!dehl_has(bsrc1) || src1_inline_pushed)) {
            static const char *lhs[4] = { "c", "b", "e", "d" };  /* b0..b3 */
            int off = src1_inline_pushed ? 0
                    : slot_off(f, bsrc1) + L.cur_sp_adjust;
            emit(out, "ld\thl,%d", off);
            emit(out, "add\thl,sp");       /* HL = &RHS; LHS untouched in BC/DE */
            for (int i = 0; i < 4; i++) {
                emit(out, "ld\ta,%s", lhs[i]);
                emit(out, "%s\t(hl)", mnem);
                emit(out, "ld\t%s,a", lhs[i]);   /* result byte, in place */
                if (i < 3) emit(out, "inc\thl");
            }
            /* BC = low result, DE = high result — already canonical. Dropping
               the inline-pushed RHS must NOT go through BC any more: BC now
               holds the low result. Discard through AF instead — A is already
               clobbered by the byte chain and F is irrelevant, so this is the
               one place `pop af` is the right instruction — everywhere except
               the KR580VM1, where F is NOT irrelevant: PSW bit 3 is MF, the
               data-bank select, so popping an arbitrary word switches the bank
               under the program. (md5's Transform does this 64 times; on the
               VM1 it read the wrong 64K from the first one on.) There the
               discard goes through HL, which the byte chain above left holding
               a walked-past address and nothing reads again — same two bytes
               and same 20T as the AF form. */
            if (src1_inline_pushed) {
                if (CPU_POP_AF_IS_SAFE()) {
                    emit(out, "pop\taf");
                    emit(out, "pop\taf");
                } else {
                    emit_pop_hl(out);
                    emit_pop_hl(out);
                    invalidate_hl_cache();
                }
                L.cur_sp_adjust -= 4;
                L.la.cur_dehl_inline_push = -1;
                if (f32_stack_n > 0 && f32_stack_v[f32_stack_n - 1] == bsrc1)
                    f32_stack_n--;
                invalidate_a_cache();
            }
            /* BC=low / DE=high is what every sink wants — signal it instead of
               round-tripping through HL. */
            L.la.cur_dehl_bc_is_low = 1;
            store_dehl_finalize(out, f, op->dst);
            return 0;
        }
        /* A producer that expected the byte-direct path skipped the BC stash;
           HL then still advertises the low half, so take it from there. */
        emit(out, "push\tde");
        if (src0_cached && !hl_has(bsrc0))
            emit(out, "push\tbc");
        else
            emit(out, "push\thl");
        load_to_dehl_adj(out, f, bsrc1, 4);
        emit(out, "pop\tbc");          /* BC = src[0] LOW (C=b0, B=b1) */
        emit(out, "ld\ta,c");
        emit(out, "%s\tl", mnem);
        emit(out, "ld\tl,a");
        emit(out, "ld\ta,b");
        emit(out, "%s\th", mnem);
        emit(out, "ld\th,a");
        emit(out, "pop\tbc");          /* BC = src[0] HIGH */
        emit(out, "ld\ta,c");
        emit(out, "%s\te", mnem);
        emit(out, "ld\te,a");
        emit(out, "ld\ta,b");
        emit(out, "%s\td", mnem);
        emit(out, "ld\td,a");
        store_dehl_finalize(out, f, op->dst);
        return 0;
    }

    /* AND-mask + immediately-following BR_ZERO/COND fastpath (CRC inner
       loop archetype `crc & 0x8000U` then `if (cond)`). Byte-AND and
       branch on Z instead of computing the full AND result. cur_branch_test_kind
       being set implies dst is dead after the BR. */
    if (op->kind == IR_AND
        && op->src[1] == -1
        && g_hc.branch_test_kind != 0) {
        uint16_t k = (uint16_t)op->imm;
        uint8_t hi = (uint8_t)(k >> 8);
        uint8_t lo = (uint8_t)(k & 0xff);
        /* Shift-and-test fused fastpath (CRC inner loop archetype):
             if (v & 0x8000) v = (v << 1) ^ P; else v <<= 1;
           lowers to AND mask 0x8000 + BR_ZERO + (SHL by 1 in both succs).
           `add hl,hl` does the shift AND sets CF = old bit 15, so fold the
           test into it and elide the two SHL ops (saves 2-3 inst/fire in a
           hot unrolled loop). Fires only when the mask is exactly 0x8000,
           both BB succs' first op is `SHL src[0] by 1`, and the skip-arm
           SHL is in-place to op->src[0] (so HL-tracking lines up). */
        if (k == 0x8000 && cur_bb != NULL
            && cur_bb->succ[0] >= 0 && cur_bb->succ[1] >= 0
            && L.la.shl_skip_n + 2 <= SHL_SKIP_CAP) {
            /* skip_id = "skip" arm (in-place `v <<= 1`); poly_id = "poly"
               arm (`t = v << 1; v ^= P`). */
            int skip_id = L.la.cur_branch_test_label;
            int poly_id = (cur_bb->succ[0] == skip_id)
                          ? cur_bb->succ[1] : cur_bb->succ[0];
            const BB *bb_skip = NULL, *bb_poly = NULL;
            for (int bi = 0; bi < f->n_bbs; bi++) {
                if (f->bbs[bi].id == skip_id) bb_skip = &f->bbs[bi];
                if (f->bbs[bi].id == poly_id) bb_poly = &f->bbs[bi];
            }
            int ok = (bb_skip && bb_poly
                && bb_skip->n_ops > 0 && bb_poly->n_ops > 0
                && bb_skip->ops[0].kind == IR_SHL
                && bb_skip->ops[0].src[0] == op->src[0]
                && bb_skip->ops[0].src[1] == -1
                && bb_skip->ops[0].imm == 1
                && bb_skip->ops[0].dst == op->src[0]
                && bb_poly->ops[0].kind == IR_SHL
                && bb_poly->ops[0].src[0] == op->src[0]
                && bb_poly->ops[0].src[1] == -1
                && bb_poly->ops[0].imm == 1);
            /* A BC home shifts in place: `sla c; rl b` is 16 T against the
               27 T of `ld hl,bc; add hl,hl; ld bc,hl`, and the arms then work
               on BC directly. Both arms must lead with an in-place shift. */
            if (ok && CPU_HAS_CB_SHIFTS() && bc_word_home_ok(f, op->src[0])
                && bb_skip->ops[0].dst == op->src[0]
                && bb_poly->ops[0].dst == op->src[0]) {
                emit(out, "sla\tc");
                emit(out, "rl\tb");
                const char *ccb =
                    (g_hc.branch_test_kind == IR_BR_ZERO) ? "nc" : "c";
                emit(out, "jp\t%s,L_f%d_bb_%d",
                     ccb, L.func_emit_idx, skip_id);
                hl_about_to_change(-1);     /* HL may still hold the old value */
                invalidate_a_cache();
                cache_bc(op->src[0]);
                for (int k = 0; k < 2; k++) {
                    const BB *b = k ? bb_poly : bb_skip;
                    shl_skip[L.la.shl_skip_n].bb_id = b->id;
                    shl_skip[L.la.shl_skip_n].op_idx = 0;
                    shl_skip[L.la.shl_skip_n].cache_vreg = op->src[0];
                    shl_skip[L.la.shl_skip_n].is_byte = 0;
                    shl_skip[L.la.shl_skip_n].is_bc = 1;
                    L.la.shl_skip_n++;
                }
                L.la.cur_skip_next_op = 1;
                return 0;
            }
            if (ok) {
                if (!hl_has(op->src[0]))
                    load_to_hl(out, f, op->src[0]);
                else
                    ss_note_cache_read(f, op->src[0]);  /* served from HL */
                emit(out, "add\thl,hl");
                /* CF = old bit 15 of src[0]. BR_ZERO branches when
                   AND result was 0 → old bit 15 was 0 → CF clear. */
                const char *cc =
                    (g_hc.branch_test_kind == IR_BR_ZERO) ? "nc" : "c";
                emit(out, "jp\t%s,L_f%d_bb_%d",
                     cc, L.func_emit_idx, skip_id);
                /* HL now holds the shifted value. Record both succ SHLs to
                   skip; cache_vreg = op->src[0] so the SHL handler's
                   `hl_has(src[0])` hits and its shift loop is elided, and
                   its spill tail publishes the shifted HL to dst. */
                shl_skip[L.la.shl_skip_n].bb_id = bb_skip->id;
                shl_skip[L.la.shl_skip_n].op_idx = 0;
                shl_skip[L.la.shl_skip_n].cache_vreg = op->src[0];
                shl_skip[L.la.shl_skip_n].is_byte = 0;
                shl_skip[L.la.shl_skip_n].is_bc = 0;
                L.la.shl_skip_n++;
                shl_skip[L.la.shl_skip_n].bb_id = bb_poly->id;
                shl_skip[L.la.shl_skip_n].op_idx = 0;
                shl_skip[L.la.shl_skip_n].cache_vreg = op->src[0];
                shl_skip[L.la.shl_skip_n].is_byte = 0;
                shl_skip[L.la.shl_skip_n].is_bc = 0;
                L.la.shl_skip_n++;
                hl_about_to_change(op->src[0]);
                L.la.cur_skip_next_op = 1;
                return 0;
            }
        }
        if ((hi == 0) != (lo == 0)) {
            /* Single-byte mask. Load src[0] into HL if not cached. */
            if (!hl_has(op->src[0]))
                load_to_hl(out, f, op->src[0]);
            else
                ss_note_cache_read(f, op->src[0]);
            const char *reg = (hi != 0) ? "h" : "l";
            uint8_t mask  = (hi != 0) ? hi : lo;
            emit(out, "ld\ta,%s", reg);
            emit(out, "and\t%u", (unsigned)mask);
            const char *cc =
                (g_hc.branch_test_kind == IR_BR_ZERO) ? "z" : "nz";
            emit(out, "jp\t%s,L_f%d_bb_%d",
                 cc, L.func_emit_idx, L.la.cur_branch_test_label);
            /* HL still holds src[0] (`and` touched only A/F). Advertise it
               explicitly — load_to_hl doesn't update rs.hl, so a miss +
               non-cached load would otherwise leave the global stale. */
            cache_hl(op->src[0]);
            L.la.cur_skip_next_op = 1;   /* branch op now consumed */
            return 0;
        }
    }

    /* Literal-fold value context: immediate-form `and/or/xor K` per byte
       (no `ld de,K`). Skip identity bytes (0 for OR/XOR, 0xFF for AND);
       zero absorber bytes (0 for AND) without going through A. */
    if (op->src[1] == -1) {
        uint16_t k = (uint16_t)op->imm;
        uint8_t lo = (uint8_t)(k & 0xff);
        uint8_t hi = (uint8_t)(k >> 8);
        uint8_t identity = (op->kind == IR_AND) ? 0xff : 0x00;
        int lo_skip = (lo == identity);
        int hi_skip = (hi == identity);
        int lo_zero = (op->kind == IR_AND && lo == 0);
        int hi_zero = (op->kind == IR_AND && hi == 0);
        /* AND with a mask whose high byte is 0: the result's high byte is 0 and
           only src[0]'s LOW byte is consumed — load just that byte
           (`ld a,(slot)`) instead of the whole word + `ld a,l`. hi_zero is
           AND-only (OR/XOR with hi==0 keep the high byte, so they still need
           it). Skip when src[0] is already in HL — the word is there. */
        if (hi_zero && !hl_has(op->src[0])) {
            load_byte_to_a(out, f, op->src[0]);       /* A = low(src[0]) */
            if (lo_zero)          emit(out, "xor\ta");
            else if (lo != 0xff)  emit(out, "and\t%u", (unsigned)lo);
            if (vreg_is_pr_de(f, op->dst)) {
                emit(out, "ld\te,a");
                emit(out, "ld\td,0");
                cache_de(op->dst);
            } else {
                emit(out, "ld\tl,a");
                emit(out, "ld\th,0");
                commit_hl_word(out, f, op->dst);
            }
            invalidate_a_cache();
            return 0;
        }
        /* A BC home updated in place with a constant (`crc ^= P`): the two
           bytes go through A straight into C and B. No HL round trip, and
           nothing else is touched, so a shift fused ahead of this keeps BC
           the live copy. */
        if (op->dst == op->src[0] && bc_word_home_ok(f, op->dst)
            ) {
            if (lo_zero) emit(out, "ld\tc,0");
            else if (!lo_skip) {
                emit(out, "ld\ta,c");
                emit(out, "%s\t%u", mnem, (unsigned)lo);
                emit(out, "ld\tc,a");
            }
            if (hi_zero) emit(out, "ld\tb,0");
            else if (!hi_skip) {
                emit(out, "ld\ta,b");
                emit(out, "%s\t%u", mnem, (unsigned)hi);
                emit(out, "ld\tb,a");
            }
            invalidate_a_cache();
            hl_about_to_change(-1);
            cache_bc(op->dst);
            return 0;
        }
        if (!hl_has(op->src[0]))
            load_to_hl(out, f, op->src[0]);
        else
            ss_note_cache_read(f, op->src[0]);
        /* PR_DE dst: route the byte writes into E/D instead of
           L/H. HL preserves src[0] (we never touch it during the
           op-with-A dance), so rs.hl = src[0] stays valid. */
        if (vreg_is_pr_de(f, op->dst)) {
            const char *low_dst  = "e";
            const char *high_dst = "d";
            if (lo_zero) {
                emit(out, "ld\t%s,0", low_dst);
            } else if (lo_skip) {
                emit(out, "ld\t%s,l", low_dst);
            } else {
                emit(out, "ld\ta,l");
                emit(out, "%s\t%u", mnem, (unsigned)lo);
                emit(out, "ld\t%s,a", low_dst);
            }
            if (hi_zero) {
                emit(out, "ld\t%s,0", high_dst);
            } else if (hi_skip) {
                emit(out, "ld\t%s,h", high_dst);
            } else {
                emit(out, "ld\ta,h");
                emit(out, "%s\t%u", mnem, (unsigned)hi);
                emit(out, "ld\t%s,a", high_dst);
            }
            cache_de(op->dst);
            /* HL still holds src[0] — cache_hl(src[0]) preserved. */
            return 0;
        }
        /* Single-bit shortcut (int variant): set/res for AND/OR when K or
           ~K is one bit (XOR excluded). CB-prefix, absent on 808x; the
           fallback below is all-CPU. */
        int cb = (!IS_808x()) != 0;
        uint8_t lo_bm = (op->kind == IR_AND)
                      ? (uint8_t)(~lo & 0xff) : lo;
        uint8_t hi_bm = (op->kind == IR_AND)
                      ? (uint8_t)(~hi & 0xff) : hi;
        int lo_single = (cb && op->kind != IR_XOR && lo_bm != 0 &&
                         (lo_bm & (lo_bm - 1)) == 0);
        int hi_single = (cb && op->kind != IR_XOR && hi_bm != 0 &&
                         (hi_bm & (hi_bm - 1)) == 0);
        const char *setres = (op->kind == IR_AND) ? "res" : "set";
        if (lo_zero) {
            emit(out, "ld\tl,0");
        } else if (lo_single) {
            int bit = 0; while ((lo_bm >> bit) != 1) bit++;
            emit(out, "%s\t%d,l", setres, bit);
        } else if (!lo_skip) {
            emit(out, "ld\ta,l");
            emit(out, "%s\t%u", mnem, (unsigned)lo);
            emit(out, "ld\tl,a");
        }
        if (hi_zero) {
            emit(out, "ld\th,0");
        } else if (hi_single) {
            int bit = 0; while ((hi_bm >> bit) != 1) bit++;
            emit(out, "%s\t%d,h", setres, bit);
        } else if (!hi_skip) {
            emit(out, "ld\ta,h");
            emit(out, "%s\t%u", mnem, (unsigned)hi);
            emit(out, "ld\th,a");
        }
        commit_hl_word(out, f, op->dst);
        return 0;
    }

    if (try_pair_bitop(out, f, op, mnem)) return 0;
    {
        char m[8];
        snprintf(m, sizeof m, "%s\t", mnem);
        if (try_binop_ixd_fold(out, f, op, m, m)) return 0;
    }
    if (try_binop_r6k_ixd(out, f, op, mnem)) return 0;
    load_binop_operands(out, f, op);    /* HL=src[0], DE=src[1] */
    /* Rabbit native HL=HL<op>DE in 1 byte (and/or r2k+, xor r4k); DE
       preserved so the HL finalize below is unchanged. Off elsewhere:
       the assembler synthetic push-af-wraps. PR_DE dst falls through. */
    if ((op->kind == IR_AND || op->kind == IR_OR
         || (op->kind == IR_XOR && (IS_RABBIT4K())))
        && (IS_RABBIT())
        && !vreg_is_pr_de(f, op->dst)) {
        emit(out, "%s\thl,de", mnem);
        commit_hl_word(out, f, op->dst);
        if (de_has(op->dst)) invalidate_de_cache();   /* DE holds the old value */
        return 0;
    }
    /* PR_DE dst (variable RHS): write result bytes into E/D
       directly. HL = src[0] is preserved through the A-staged
       byte ops, so cache_hl(src[0]) survives. */
    if (vreg_is_pr_de(f, op->dst)) {
        emit(out, "ld\ta,l");
        emit(out, "%s\te", mnem);
        emit(out, "ld\te,a");
        emit(out, "ld\ta,h");
        emit(out, "%s\td", mnem);
        emit(out, "ld\td,a");
        cache_de(op->dst);
        /* rs.hl = src[0] unchanged. */
        return 0;
    }
    /* The loader may put the operands the other way round. */
    int swapped = op->src[0] != op->src[1] && (hl_has(op->src[1]) || de_has(op->src[0]));
    emit(out, "ld\ta,l");
    emit(out, "%s\te", mnem);
    emit(out, "ld\tl,a");
    if (op->imm & IR_BIT_HI0) {
        /* The second operand's high byte is zero. */
        if (op->kind == IR_AND) emit(out, "ld\th,0");
        else if (swapped)       emit(out, "ld\th,d");
    } else {
        emit(out, "ld\ta,h");
        emit(out, "%s\td", mnem);
        emit(out, "ld\th,a");
    }
    commit_hl_word(out, f, op->dst);
    if (de_has(op->dst)) invalidate_de_cache();       /* DE holds the old value */
    return 0;
}

/* ---- __sdcccall(1) register assignment (z80/z180/z80n, widths 1-2) ----
   Mirrors SDCC's aopArg / aopRet (src/sdcc-build/src/z80/gen.c) for the
   supported subset. 4-byte (HLDE) args/returns are handled/rejected
   elsewhere. */
typedef enum { SC1_STACK = 0, SC1_A, SC1_HL, SC1_L, SC1_DE, SC1_DEHL } Sc1Reg;

/* Register for argument `idx` (1-based, byte-width `w`), given the register
   the 1st argument got (`first`; SC1_STACK if it wasn't register-passed).
   SC1_STACK => the argument is pushed on the stack. */
static Sc1Reg sdcccall1_arg_reg(int idx, int w, Sc1Reg first)
{
    if (idx == 1) {
        if (w == 1) return SC1_A;
        if (w == 2) return SC1_HL;
        if (w == 4) return SC1_DEHL;   /* HLDE: DE=low, HL=high (a 4-byte 1st
                                          arg uses both pairs — no register 2nd) */
        return SC1_STACK;
    }
    if (idx == 2) {
        if (first == SC1_A && w == 1) return SC1_L;
        if (first == SC1_A && w == 2) return SC1_DE;
        if (first == SC1_HL && w == 2) return SC1_DE;
        return SC1_STACK;
    }
    return SC1_STACK;
}

/* Return register for a __sdcccall(1) function returning `w` bytes:
   1 byte -> A, 2 -> DE, 4 -> HLDE (DE=low, HL=high). SC1_STACK => out of subset. */
static Sc1Reg sdcccall1_ret_reg(int w)
{
    if (w == 1) return SC1_A;
    if (w == 2) return SC1_DE;
    if (w == 4) return SC1_DEHL;
    return SC1_STACK;
}

/* Read a stacked-arg byte into A during the push loop. fp mode: one
   `ld a,(ix+d)`, no sp adjustment or HL clobber. sp mode: the sp-relative
   dance (sp_adj = bytes pushed so far + the bc-save). */
static void push_arg_byte_to_a(FILE *out, const Func *f, int vreg, int sp_adj)
{
    /* A already holds the byte (e.g. just produced/stored, with the store's A
       cached and no A-clobber since — the default-on A tracker guarantees rs.a
       is dropped on any real A change): skip the reload. Mirrors load_byte_to_a's
       a_has fast path, which this helper otherwise reimplements without. */
    if (a_has(vreg)) return;
    /* The byte-remat table may map this to a global load or a constant
       immediate used only by SDCCDECL calls. Re-materialise it instead of
       reading the slot the table dropped. */
    {
        const Op *br = byte_remat_of(f, vreg);
        if (br) {
            emit_byte_remat_to_a(out, br);
            cache_a(vreg);
            return;
        }
    }
    if (fp_active(f)) {
        int ixoff = slot_ix_off(f, vreg);
        if (fp_offset_fits(ixoff)) {
            emit(out, "ld\ta,(%s%+d)", frame_reg(), ixoff);
            return;
        }
    }
    emit(out, "ld\thl,%d", slot_off(f, vreg) + sp_adj + L.cur_sp_adjust);
    emit(out, "add\thl,sp");
    emit(out, "ld\ta,(hl)");
}
