/* ir_lower_regcache.inc.c — part of ir_lower.c, #included (single TU). Do not compile standalone. */

/* Trailing comment marking a memory access to a volatile object. copt matches
   whole lines (copt.c: `return *pat == *ins`), so a stamped line never matches a
   store-then-reload peephole — a volatile load/store must not be optimised away.
   Empty for non-volatile so ordinary accesses stay copt-matchable. Covers
   volatile LOCALS (VREG_VOLATILE, slot-homed); volatile-pointee derefs are
   marked op->mem.volatile_ (handled by ir_match/ir_opt guards + mem_vol_stamp). */
static const char *vol_stamp(const Func *f, int vreg_id)
{
    return (vreg_id >= 0 && vreg_id < f->n_vregs
            && (f->vregs[vreg_id].flags & IR_VREG_VOLATILE))
           ? "\t;volatile" : "";
}

/* As vol_stamp but keyed on a memory op's own volatile flag (op->mem.volatile_)
   — for direct volatile-global (IR_MEM_SYM) and volatile-pointee-deref accesses,
   whose volatility lives on the access, not the dst vreg. Prevents copt from
   folding e.g. `ld a,(_g); ld l,a; ld h,0` → `ld hl,(_g)` (a 16-bit over-read
   of a 1-byte volatile). */
static const char *mem_vol_stamp(const Op *op)
{
    return op->mem.volatile_ ? "\t;volatile" : "";
}

static void emit_bc_reload(FILE *out, const Func *f, int vreg_id, int sp_adj)
{
    /* Rematerialisable constant (NO_SLOT, no slot to read): re-emit `ld bc,K` /
       `ld bc,_sym` instead of a slot reload. Must precede the slot path — a
       remat vreg has no slot, so require_slot would abort. */
    if (emit_remat_word(out, f, vreg_id, "bc")) {
        cache_bc(vreg_id);
        return;
    }
    /* [IR_BC_STEP_CALL] Past this point the reload reads v's SLOT — the
       exact staleness risk bc_step_note_reload watches for. */
    bc_step_note_reload(f, vreg_id);
    if (fp_active(f) && !L.cur_frameless) {
        int ix_off = slot_ix_off(f, vreg_id);
        if (fp_offset_fits(ix_off) && fp_offset_fits(ix_off + 1)) {
            emit(out, "ld\tbc,(%s%+d)", frame_reg(), ix_off);
            cache_bc(vreg_id);
            return;
        }
    }
    require_slot(f, vreg_id);
    int off = slot_off(f, vreg_id) + L.cur_sp_adjust + sp_adj;
    /* kc160 native ld bc,(sp+d): BC=value, HL untouched (no invalidate). */
    if (IS_KC160() && off >= 0 && off <= sp_rel_max(f)) {
        emit(out, "ld\tbc,(sp+%d)", off);
        cache_bc(vreg_id);
        return;
    }
    int bc_ez = IS_EZ80();
    if (sp_adj == 0) {
        emit_slot_addr_off(out, f, slot_off(f, vreg_id));
    } else {
        emit(out, "ld\thl,%d", off);
        emit(out, "add\thl,sp");
    }
    if (bc_ez) {
        emit(out, "ld\tbc,(hl)");   /* ez80: BC = *HL (HL preserved) */
    } else {
        load_byte_adv(out, "c", 0);
        load_byte_adv(out, "b", 1);
    }
    cache_bc(vreg_id);
    invalidate_hl_cache();
    /* As the DE path: HL is a live slot address, not junk. */
    if (sp_adj == 0)
        cache_hl_addr_off(slot_off(f, vreg_id) + (bc_ez ? 0 : 1));
}

/* True if vreg_id is homed in PR_BC at the current lowering point (I1 read path;
   ir_home_at). Guards the range, then defers to the accessor. */
static int vreg_in_pr_bc(const Func *f, int vreg_id)
{
    if (!f || !f->vreg_to_phys) return 0;
    if (vreg_id < 0 || vreg_id >= f->n_vregs) return 0;
    return ir_home_at(f, vreg_id) == IR_PR_BC;
}

/* True iff any vreg in this function is homed in DE or a DE half. The 8085
   LHLX deref below reads through DE, and a small-offset word deref is one of
   the shapes op_de_clean promises is DE-CLEAN — that promise is what lets a
   DE home stay resident across it. So the LHLX form is only available when
   nothing is homed there, and the promise has nothing to protect. */
/* True iff a DE-homed value is LIVE at the op being lowered — the question
   func_has_de_home only answers for the whole function. An LHLX deref off an
   address already in HL has to `ex de,hl`, which destroys DE, so it needs the
   narrower answer: a function that homes something in DE somewhere may still
   take the fold at an op where that value is not live.

   Conservative wherever the answer is not known: no liveness context, or a
   WORD DE-home (g_hc.func_whome), keeps the whole-function veto — the word
   home is the one op_de_clean makes promises about, and those promises span
   regions rather than single ops. */
static int de_home_live_here(const Func *f)
{
    if (!f || !f->vreg_to_phys) return 1;
    if (g_hc.func_whome >= 0) return 1;
    if (!cur_bb) return 1;
    const BitSet *li = ir_op_live_in(cur_bb, cur_op_idx);
    if (!li) return 1;
    for (int v = 0; v < f->n_vregs; v++) {
        int p = ir_home_at(f, v);
        if (p != IR_PR_DE && p != IR_PR_E && p != IR_PR_D) continue;
        if (ir_bitset_get(li, v)) return 1;
    }
    return 0;
}

static int func_has_de_home(const Func *f)
{
    if (!f || !f->vreg_to_phys) return 1;          /* unknown: assume it does */
    if (g_hc.func_whome >= 0) return 1;
    for (int v = 0; v < f->n_vregs; v++) {
        int p = ir_home_at(f, v);
        /* IR_PR_DEHL is deliberately NOT here: a DE:HL-resident long is a
           short-lived born-and-consumed value, and every user of this predicate
           clobbers HL as well (the base load), so such a long can never be live
           across one. Vetoing whole functions for owning one cost binary-trees
           7 bytes and 0.8% of its cycles by refusing the LHLX deref there. */
        if (p == IR_PR_DE || p == IR_PR_E || p == IR_PR_D) return 1;
    }
    return 0;
}

/* [IR_DEPARK_PROBE] INERT — size the dead-DE frame word load. The 8085
   LDSI/LHLX slot read below parks DE (push/pop) because load_to_hl must hand it
   back untouched; where DE is provably free that park is 22 cycles and 2 bytes
   of pure overhead (42c/5B against 20c/3B). This counts park sites and how many
   a "no DE home, no DE or DEHL belief, no pending spill" gate would accept, and
   which condition blocks the rest — so the acceptance rate is known before any
   codegen moves. Emits nothing: gate-on output is byte-identical. */
static long dp_total, dp_free, dp_blk_home, dp_blk_de, dp_blk_dehl, dp_blk_pend;
/* Second population: the park sites where DE is dead for a reason that needs no
   knowledge of what is IN it — the op being lowered is a PUSH_ARG and the next
   op is the CALL, so the only DE reader left is this op's own `push hl` and the
   call clobbers DE regardless. Sound even against a byte staged in E, which is
   what sank the belief-based gate. */
static long dp_precall;
static int depark_probe_on(void)
{
    static int v = -1;
    return v;
}

/* True if vreg_id is a stack-transient spill (IR_PR_STACK): pushed at its def,
   popped at its single use — no frame slot. See ir_stack_spill (ir_alloc). */
static int vreg_is_pr_stack(const Func *f, int vreg_id)
{
    if (!f || !f->vreg_to_phys) return 0;
    if (vreg_id < 0 || vreg_id >= f->n_vregs) return 0;
    return ir_home_at(f, vreg_id) == IR_PR_STACK;
}
/* True if vreg_id's value is currently push-parked AND still at TOS (the top
   park, nothing pushed on top since — cur_sp_adjust unchanged). */
static int stack_parked(int vreg_id)
{
    return vreg_id >= 0 && L.n_park > 0 && L.park_v[L.n_park - 1] == vreg_id
        && L.cur_sp_adjust == L.park_adj[L.n_park - 1];
}

/* Index of the last op in this BB that reads vreg v (-1 if none). */
static int park_last_use(int v, int *nreads)
{
    int last = -1;
    *nreads = 0;
    if (!cur_bb) return last;
    /* A parked word is local to the BB and defined before any read, so scan
       it all: the push may be emitted after its defining op (lazy spill). */
    for (int j = 0; j < cur_bb->n_ops; j++) {
        int u[16];
        int n = ir_op_uses(&cur_bb->ops[j], u, (int)(sizeof u / sizeof u[0]));
        for (int k = 0; k < n; k++)
            if (u[k] == v) { last = j; (*nreads)++; }
    }
    return last;
}

/* The top park is v and a later op still reads it. */
static int park_more_reads(int v)
{
    /* The 8085's `ld de,sp+n` slot access is cheaper than holding the word. */
    return !opt_disabled("stack-spill-reuse") && !opt_disabled("stack-spill-multi")
        && !IS_8085()
        && L.n_park > 0 && L.park_v[L.n_park - 1] == v
        && L.park_nreads[L.n_park - 1] > 1
        && cur_op_idx < L.park_last[L.n_park - 1];
}

/* Read the top park into register `reg`: the last reader takes the word, an
   earlier one puts it straight back so the next reader finds it at TOS. */
static void park_read(FILE *out, const Func *f, int v, const char *reg)
{
    int keep = !opt_disabled("stack-spill-multi") && L.n_park > 0
               && cur_op_idx < L.park_last[L.n_park - 1];
    L.pv_expect_pop = 1;          /* [IR_PARK_VERIFY] this pop is the park's */
    if (f->vregs[v].width == 1) bpk_pops++;
    ss_note_reload(f, v);
    emit_sp(out, -2, "pop\t%s", reg);
    if (keep) {
        L.pv_expect_push = 1; L.pv_next_vreg = v;
        emit_sp(out, 2, "push\t%s", reg);
    } else {
        L.n_park--;
    }
}

/* [byte-park] Pop a parked byte as a word into `pair` and leave the byte in the low
   register. Returns the half it was pushed in without moving it when `move` is 0. */
static const char *park_byte_pop(FILE *out, const Func *f, int v, const char *pair, int move)
{
    int lo = L.park_lo[L.n_park - 1];
    int de = pair[0] == 'd';
    park_read(out, f, v, pair);
    if (lo || !move) return lo ? (de ? "e" : "l") : (de ? "d" : "h");
    emit(out, de ? "ld\te,d" : "ld\tl,h");
    return de ? "e" : "l";
}

static int byte_is_parked(const Func *f, int v)
{
    return v >= 0 && f->vregs[v].width == 1 && vreg_is_pr_stack(f, v) && stack_parked(v);
}

/* A read fused into an earlier op's lowering leaves its park still resident
   when the op that owned the read comes up: drop the dead word before it. */
static void park_drop_dead(FILE *out, int op_idx)
{
    /* The op that reads a park for the last time must go through the loader,
       which takes the word: a register belief would let it skip the pop. */
    for (int k = 0; k < L.n_park; k++) {
        if (L.park_last[k] != op_idx) continue;
        /* Dropping a dead park only steps sp; A is untouched, so a byte the
           cache holds must survive to its reader (the reader needs it: an
           elided lazy-spill store left it only in A). */
        if (L.rs.hl == L.park_v[k]) invalidate_hl_keep_a();
        if (L.rs.de == L.park_v[k]) invalidate_de_cache();
    }
    while (L.n_park > 0 && L.park_last[L.n_park - 1] < op_idx
           && L.cur_sp_adjust == L.park_adj[L.n_park - 1]) {
        if (bpk_home && bpk_home[L.park_v[L.n_park - 1]]) {               /* never read */
            bpk_home[L.park_v[L.n_park - 1]] = 2;
            bpk_viol = 1;
        }
        emit_sp(out, -2, "inc\tsp");
        emit(out, "inc\tsp");
        if (L.pv_n > 0) { L.pv_n--; }
        if (L.pv_depth > 0) L.pv_depth--;
        L.n_park--;
    }
}

/* A park's `push` has just been emitted via emit_sp. */
static void park_note_push(int v)
{
    if (L.n_park < PARK_MAX) {
        L.park_v[L.n_park] = v;
        L.park_adj[L.n_park] = L.cur_sp_adjust;
        L.park_last[L.n_park] = park_last_use(v, &L.park_nreads[L.n_park]);
        L.park_lo[L.n_park] = 0;
        L.n_park++;
    }
}

static int vreg_in_pr_de(const Func *f, int vreg_id)
{
    if (!f || !f->vreg_to_phys) return 0;
    if (vreg_id < 0 || vreg_id >= f->n_vregs) return 0;
    return ir_home_at(f, vreg_id) == IR_PR_DE;
}

/* True if vreg_id is slot-only (IR_PR_SPILL) at the current point (I1 read path).
   Null/out-of-range → 0 (matches the `!f->vreg_to_phys` guards at call sites). */
static int vreg_is_spilled(const Func *f, int vreg_id)
{
    if (!f || !f->vreg_to_phys) return 0;
    if (vreg_id < 0 || vreg_id >= f->n_vregs) return 0;
    return ir_home_at(f, vreg_id) == IR_PR_SPILL;
}

/* Width-4 byte-arithmetic fastpath gate. True for integer kinds
   (ADD/SUB bit-identical to integer); false for float/double which
   need FP helpers. */
static int vreg_kind_is_integer(const Func *f, int vreg_id)
{
    if (!f || vreg_id < 0 || vreg_id >= f->n_vregs) return 0;
    Kind k = f->vregs[vreg_id].kind;
    return k == KIND_CHAR || k == KIND_SHORT || k == KIND_INT
        || k == KIND_LONG || k == KIND_PTR || k == KIND_CPTR
        || k == KIND_LONGLONG || k == KIND_ACCUM32;
}

/* Max positive sp displacement for `ld r,(sp+d)` on this target, or -1
   if the target has no sp-relative pair access. Rabbit's N is an
   unsigned byte (0..255); kc160's d is a signed byte (0..127). */
static int sp_rel_max(const Func *f)
{
    (void)f;
    if (!(IS_RABBIT() || IS_KC160())) return -1;
    return (IS_RABBIT()) ? 255 : 127;
}

/* Number of `add sp,d` ops (each d in [-128,127]) to move sp by delta. */
static int sp_add_chunks(int delta)
{
    int n = 0, rem = delta;
    while (rem) { int s = rem < 0 ? (rem < -128 ? -128 : rem)
                                  : (rem > 127 ? 127 : rem);
                  rem -= s; n++; }
    return n;
}

/* Emit a chain of `add sp,d` totalling delta (preserves all registers). */
static void emit_add_sp_chain(FILE *out, int delta)
{
    int rem = delta;
    while (rem) { int s = rem < 0 ? (rem < -128 ? -128 : rem)
                                  : (rem > 127 ? 127 : rem);
                  emit(out, "add\tsp,%d", s); rem -= s; }
    L.last_add_sp = delta != 0;
}

/* gbz80 frames of 1-2 bytes: `push af` / `dec sp` reserve and `pop bc` /
   `inc sp` free in 1 byte each, against 2 for `add sp,d`, and are no slower.
   BC is dead at the teardown (the return value is in HL / DEHL / memory). */
static int gb_small_frame(int n)
{
    return IS_GBZ80() && (n == 1 || n == 2)
        && !opt_disabled("gb-small-frame");
}

/* A 4-byte frame: two `push af` are the slowest form on z180, ez80, kc160 and
   r800. Returns 1 for `ld hl,-4; add hl,sp; ld sp,hl` (z180, and only with HL
   free), 2 for four `dec sp` (ez80, kc160, r800: no slower, 1 byte smaller
   than the ld form), 0 for `push af` x2. */
static int sff_off;    /* off for the DE re-arbitration's estimate renders */
static int sff_used;   /* a render took one of these forms */
static int small_frame_form(int alloc_size, int hl_live)
{
    if (alloc_size != 4 || sff_off || opt_disabled("small-frame-fast")) return 0;
    if (IS_EZ80() || IS_KC160() || IS_R800()) { sff_used = 1; return 2; }
    if (c_cpu == CPU_Z180 && !hl_live) { sff_used = 1; return 1; }
    return 0;
}

/* Small-frame teardown where the default is slower and larger:
     kc160, up to 5 bytes: `pop af` per word + `inc sp` (kc160 is not a
       tos_pushpop_ok CPU, so its default is the ld form with an HL stash);
     5 bytes with a value in HL/DEHL: `pop af` x2 + `inc sp` (`inc sp` x5 on
       ez80 and where `pop af` is unsafe) instead of the ld form and its stash.
   At 6 bytes copt's folds make the ld form as fast. Every form keeps HL, DE
   and BC. Returns 1 when it emitted. */
static int small_teardown(FILE *out, const Func *f, int n, int is_acc, int width)
{
    (void)f;
    (void)width;
    if (sff_off || opt_disabled("small-frame-fast") || n < 1 || n > 5) return 0;
    int incs = 0, pops = 0;
    if (IS_KC160()) { pops = n / 2; incs = n - 2 * pops; }
    else if (n == 5 && !is_acc && IS_EZ80()) incs = n;
    else if (n == 5 && !is_acc && tos_pushpop_ok(f)
             && !IS_RABBIT() && !IS_GBZ80()) {
        if (CPU_POP_AF_IS_SAFE()) pops = n / 2;
        incs = n - 2 * pops;
    } else return 0;
    sff_used = 1;
    for (int i = 0; i < pops; i++) emit(out, "pop\taf");
    for (int i = 0; i < incs; i++) emit(out, "inc\tsp");
    return 1;
}

/* True when a chained `add sp,delta` is available and no larger than the
   ld hl,delta / add hl,sp / ld sp,hl fallback (5 bytes) plus hl_extra
   bytes the caller spends preserving HL around that fallback. The chain
   also preserves all registers, so the caller can drop the preservation. */
static int use_add_sp(const Func *f, int delta, int hl_extra)
{
    (void)f;
    return (IS_RABBIT() || IS_GBZ80())
        && delta != 0
        && sp_add_chunks(delta) * 2 <= 5 + hl_extra;
}

/* Load a vreg's frame-slot value into HL with optional sp adjustment,
   zero-extending byte-width vregs to 16 bits. `sp_adj` compensates for
   pushes that shifted sp since the canonical slot offsets were set;
   pass 0 if sp is at its frame-entry position. */
/* The sp+0 push/pop slot trick wins only where a slot access otherwise
   needs the `ld hl,N; add hl,sp` byte-walk (z80/z180/ez80/808x — no cheap
   sp-relative addressing). CPUs that DO have it — gbz80/rabbit/kc160 —
   also have dearer push/pop, so the trick regresses speed there. */
int tos_pushpop_ok(const Func *f)
{
    (void)f;
    return !(IS_RABBIT() || IS_GBZ80() || IS_KC160());
}
/* --opt-code-size: a word slot at sp+N (N = 1..8) is read with the 3-byte
   `call l_gint<N>sp` instead of the 8-byte `ld hl,N; add hl,sp; ld a,(hl+);
   ld h,(hl); ld l,a`. The helper costs about 27 T-states more, so it is a
   size-only form. Needs the same CPUs as the sp+0 trick (cheap sp-relative
   access makes the walk short already), and not ez80 (native `ld hl,(hl)`),
   the VM1 (its helper set has other names) or the 8085 (LDSI + LHLX is
   already 5 bytes, so the call saves 2 and the reordering cost it more). */
int slot_size_helpers_ok(const Func *f)
{
    return c_opt_code_size && !opt_disabled("size-gintsp")
        && tos_pushpop_ok(f) && !IS_EZ80() && !IS_KR580VM1() && !IS_8085();
}

/* A GBZ80 word READ at sp+0 is cheaper with pop/push (28T/2B) than with
   `ld hl,sp+0` plus the two-byte (hl) walk (32T/5B). Require non-volatile
   values on every CPU using this shared load path: push writes the word back,
   so this is not a valid load for a volatile local. The shared TOS predicate
   also gates stores, in-place updates, slot ordering and epilogues, which need
   separate checks. */
static int tos_pushpop_load_ok(const Func *f)
{
    (void)f;
    return !(IS_RABBIT() || IS_KC160());
}

/* Same sp+0 trick for the LONG (32-bit) ex-free paths — additionally allowed on
   gbz80. gbz80's push/pop are dear (16T/12T), so for a 16-bit slot the pop/push
   load can lose in a hot loop, which is why the word
   paths keep tos_pushpop_ok. But a 32-bit slot's byte-walk is twice as long
   (`pop hl;pop de` vs an 8-instruction walk), the pop/push is a clear size win,
   and long slots rarely sit in the hottest int loops. rabbit/kc160 keep their
   native sp-relative access. */
int tos_pushpop_noex_ok(const Func *f)
{
    (void)f;
    return !(IS_RABBIT() || IS_KC160());
}

/* True when even in fp-mode the pop/push trick beats the IX access for
   the DEEPEST local (slot_off==0). With cur_sp_adjust==0, SP == that
   slot's address, so `pop hl;push hl` reads it. On z80/z180/z80n
   `ld rr,(ix+d)` is synthetic (6B/38t) so pop/push (2B/21t) wins;
   ez80/kc160 have cheaper native indexed word loads into any pair, so
   stay on the IX path. (Rabbit excluded by tos_pushpop_ok anyway.) */
static int fp_tos_slot(const Func *f, int vreg_id)
{
    return fp_active(f) && tos_pushpop_ok(f)
        && !(IS_EZ80() || IS_KC160())
        && L.cur_sp_adjust == 0
        && slot_off(f, vreg_id) == 0;
}

/* Word DE-home: a width-2 loop-carried accumulator homed in DE reuses the
   byte home-residency machinery (the B/C and D/E latches, bb_byte_out,
   cur_func_ehome, the region span, the BB-loop carry/flush) with
   cur_home_is_word=1 and cur_func_whome set to that vreg. A byte E/D-home and
   a word DE-home never coexist (the allocator gives up the word home when a
   byte E/D-home already claimed DE's low half), so state is shared, not
   duplicated. Width-specific leaf ops dispatch on cur_home_is_word. */

/* True when rematerialising vreg_id into a pair OTHER than HL would use HL as
   scratch. `ld rr,K` (IR_LD_IMM) and `ld rr,_sym` (IR_LD_SYM) leave HL alone,
   but the [remat-LEA] frame-address form recomputes `ld hl,off; add hl,sp` and
   copies out, so it destroys HL. A caller holding a live operand in HL must ask
   before rematerialising into DE or BC. */
static int remat_word_clobbers_hl(const Func *f, int vreg_id)
{
    if (!g_hc.remat_def || vreg_id < 0 || vreg_id >= f->n_vregs) return 0;
    const Op *o = g_hc.remat_def[vreg_id];
    return o && o->kind == IR_LEA;
}

/* Rematerialize a width-2 constant vreg (LD_IMM / LD_SYM / LEA) into register
   pair `rp` ("hl"/"de"/"bc"), re-emitting the constant instead of a slot reload.
   Returns 1 if emitted, 0 if vreg isn't rematerializable. Caller updates the
   cache belief for `rp`. The LEA form clobbers HL when `rp` is not "hl" —
   see remat_word_clobbers_hl. */
/* sp_adj: words the caller has pushed and not yet counted in cur_sp_adjust
   (load_to_hl_adj during argument marshalling). Only a frame address needs it. */
static int emit_remat_word_adj(FILE *out, const Func *f, int vreg_id,
                               const char *rp, int sp_adj);
static int emit_remat_word(FILE *out, const Func *f, int vreg_id, const char *rp)
{
    return emit_remat_word_adj(out, f, vreg_id, rp, 0);
}

static int emit_remat_word_adj(FILE *out, const Func *f, int vreg_id,
                               const char *rp, int sp_adj)
{
    if (!g_hc.remat_def || vreg_id < 0 || vreg_id >= f->n_vregs) return 0;
    const Op *o = g_hc.remat_def[vreg_id];
    if (!o) return 0;
    if (o->kind == IR_LD_IMM) {
        emit(out, "ld\t%s,%lld", rp, (long long)o->imm);
        return 1;
    }
    if (o->kind == IR_LD_STR) {
        emit(out, "ld\t%s,i_%d+%lld", rp, o->mem.offset, (long long)o->imm);
        return 1;
    }
    /* [remat-LEA] Frame-slot address (&local): recompute at the use instead of
       spilling+reloading, via `ld hl,slot_off+cur_sp_adjust; add hl,sp` then a move
       to de/bc (portable `ld d,h;ld e,l` — gbz80 has no `ex de,hl`). Clobbers ONLY
       the target pair; the address is sp-relative and cur_sp_adjust is tracked, so
       fp works the same as sp. (An ez80-fp `lea rr,ix+d` form existed but was a
       byte-for-tick loss — ez80-fp is excluded from remat marking; see ir_lower.c.) */
    if (o->kind == IR_LEA && o->src[0] >= 0 && o->src[0] < f->n_vregs) {
        int src = o->src[0];
        emit(out, "ld\thl,%d",
             slot_off(f, src) + L.cur_sp_adjust + sp_adj + (int)o->imm);
        emit(out, "add\thl,sp");
        if (!strcmp(rp, "hl"))
            return 1;                                /* HL = addr; caller cache_hl */
        if (!strcmp(rp, "de")) { emit_hl_to_de(out); }
        else                   { emit_hl_to_bc(out); }
        invalidate_hl_cache();                       /* HL overwritten by the recompute */
        return 1;
    }
    /* LD_SYM: &sym (+offset) — mirror gen_ld_sym's symbol formatting. */
    const char *pfx = ir_sym_prefix(o->mem.sym);
    if (o->mem.offset)
        emit(out, "ld\t%s,%s%s+%d", rp, pfx, ir_sym_name(o->mem.sym),
             o->mem.offset);
    else
        emit(out, "ld\t%s,%s%s", rp, pfx, ir_sym_name(o->mem.sym));
    return 1;
}

/* Read an index-register-homed word (idx2/idx3) into a gp pair `rr`, cheaply
   where the CPU allows:
     - ez80: `lea <rr>,<idx>` (offset-0 form: rr = idx) — one ED op (3 cyc), any
       gp pair, no stack traffic.
     - rabbit: `ld hl,<idx>` (4 cyc single op) — HL ONLY (there is no `ld de,xy`),
       vs the dear rabbit push/pop (~19 cyc). A DE read falls back to push/pop.
     - else: `push <idx>; pop <rr>`.
   Cheapens the READ side of every IX/IY residency home (reduction pack, idx3,
   Tier A temp-pack). */
static void emit_idx_word_to_reg(FILE *out, const Func *f, int vreg_id,
                                 const char *rr)
{
    if (IS_EZ80()) {
        emit(out, "lea\t%s,%s", rr, vreg_idx_name(f, vreg_id));
    } else if (IS_RABBIT() && !strcmp(rr, "hl")) {
        emit(out, "ld\thl,%s", vreg_idx_name(f, vreg_id));
    } else if (rr[0] != 'h' && !c_opt_code_size && (c_cpu == CPU_Z80 || IS_Z80N())
               && !opt_disabled("idx-copy-halves")) {
        /* DE/BC on z80 and z80n: z80asm spells `ld de,iy` as the two half-register loads
           (16 T against push/pop's 25, one byte longer). Only these CPUs emit it:
           elsewhere (z180, kc160, rabbit, vm1) z80asm would write the same push/pop and
           the changed text only perturbs later decisions. r800 has the halves too, but
           interpbench/r800 got 2.7% slower when the allocator dropped an IY home on the
           new text. HL stays push/pop. */
        emit(out, "ld\t%s,%s", rr, vreg_idx_name(f, vreg_id));
    } else {
        emit(out, "push\t%s", vreg_idx_name(f, vreg_id));
        emit(out, "pop\t%s", rr);
    }
}

/* HL = the word at (HL). ez80 has it native (`ld hl,(hl)`, 2 B, 4 cycles);
   elsewhere it is the byte pair through A. `--opt-disable=ez80-hl-ihl`. */
static void emit_word_via_hl(FILE *out)
{
    if (IS_EZ80() && !opt_disabled("ez80-hl-ihl")) {
        emit(out, "ld\thl,(hl)");
        return;
    }
    emit(out, "ld\ta,(hl+)");
    emit(out, "ld\th,(hl)");
    emit(out, "ld\tl,a");
}

/* Write HL into an index-register home (idx2/idx3). rabbit has `ld <idx>,hl`
   (4 cyc single op) vs its dear push/pop (~19); every other CPU — including ez80,
   which has no `lea` reverse — uses `push hl; pop <idx>`. Mirror of
   emit_idx_word_to_reg for the WRITE side. */
static void emit_hl_to_idx_word(FILE *out, const Func *f, int vreg_id)
{
    if (idx_home_dead(vreg_idx_home(f, vreg_id))) return;
    if (IS_RABBIT()) {
        emit(out, "ld\t%s,hl", vreg_idx_name(f, vreg_id));
    } else {
        emit(out, "push\thl");
        emit(out, "pop\t%s", vreg_idx_name(f, vreg_id));
    }
}

static void load_to_hl_adj(FILE *out, const Func *f, int vreg_id, int sp_adj)
{
    if (sp_adj == 0 && byte_is_parked(f, vreg_id)) {      /* [byte-park] */
        pending_spill_resolve();
        park_byte_pop(out, f, vreg_id, "hl", 1);
        emit(out, "ld\th,0");
        hl_about_to_change(vreg_id);
        return;
    }
    /* Stack-transient spill (IR_PR_STACK): the value was parked at TOS by a
       `push` at its def; pop it here (its single use). Checked FIRST — before the
       HL-cache hit — so a stale cache_hl(dst) left by a direct-store producer
       can't skip the balancing pop (which would leak the pushed word). Valid only
       when it is actually TOS: sp_adj==0 and it's the resident park (the allocator
       forbids calls / other stack ops between def and use). */
    if (vreg_is_pr_stack(f, vreg_id) && stack_parked(vreg_id) && sp_adj == 0
        && !(park_more_reads(vreg_id) && hl_has(vreg_id))) {
        park_read(out, f, vreg_id, "hl");
        hl_about_to_change(vreg_id);
        return;
    }
    /* HL cache hit: no-op. Some callers call us unconditionally, and for
       PR_HL vregs (no slot) the slot read at the bottom would land at sp-1
       and read garbage below the frame — so return early here.

       sp_adj is deliberately NOT tested. It only positions a SLOT read; a
       register cache is a value cache, so if HL holds the vreg the stack
       position is irrelevant. Requiring sp_adj==0 here (copied from the
       IR_PR_STACK check above, where it IS required because the pop is only
       valid at TOS) made a live HL cache fall through to a slot read. That was
       invisible while the slot existed, and aborted once the dead-store pass
       correctly elided it — libsrc fix16_atanh, a chain of fastcall results
       where the value never needs memory at all. */
    if (hl_has(vreg_id)) { ss_note_cache_read(f, vreg_id); return; }
    /* Every path below clobbers HL. If a width-2 spill is pending in HL,
       flush/discard it here while HL still holds it. */
    pending_spill_resolve();
    /* Word DE-home resident: copy the running sum DE→HL (`ld l,e; ld h,d`),
       leaving DE = home intact (a read never evicts the home). */
    if (g_hc.home_is_word && vreg_id == g_hc.func_whome && vreg_id >= 0
        && byte_home_holds(vreg_id) && f->vregs[vreg_id].width == 2
        && sp_adj == 0) {
        ss_note_cache_read(f, vreg_id);
        emit_de_to_hl(out);
        hl_about_to_change(vreg_id);   /* HL = home copy; DE still = home */
        return;
    }
    /* PR_BC hit: copy from BC. 2 instructions vs the 6 the slot-read
       path emits. Width guarded defensively (ir_alloc enforces width=2
       for PR_BC). */
    if (bc_has(vreg_id) && f->vregs[vreg_id].width == 2) {
        ss_note_cache_read(f, vreg_id);
        emit(out, "ld\thl,bc");
        hl_about_to_change(vreg_id);
        return;
    }
    /* DE hit: copy DE→HL non-destructively (`ld l,e; ld h,d`, DE preserved —
       mirrors the BC path). Without this a DE-resident value needed in HL fell
       through to a slot reload (e.g. a call result cached in DE by gen_call). */
    if (de_has(vreg_id) && f->vregs[vreg_id].width == 2) {
        ss_note_cache_read(f, vreg_id);
        emit_de_to_hl(out);
        hl_about_to_change(vreg_id);
        return;
    }
    /* idx2 resident in the spare index register: `push <idx>;pop hl`. */
    /* Alt-bank invariant materialize (rare — a non-branch-fused compare read):
       `exx; push <altpair>; exx; pop hl` brings it into HL without disturbing
       the alt home (push in the alt bank, pop in the main). */
    if (vreg_in_exx(f, vreg_id) && f->vregs[vreg_id].width == 2) {
        ss_note_cache_read(f, vreg_id);
        emit(out, "exx");
        emit(out, "push\t%s", exx_pair(f));
        emit(out, "exx");
        emit_pop_hl(out);
        hl_about_to_change(vreg_id);
        return;
    }
    if (vreg_in_idx2(f, vreg_id) && f->vregs[vreg_id].width == 2) {
        ss_note_cache_read(f, vreg_id);
        emit_idx_word_to_reg(out, f, vreg_id, "hl");
        hl_about_to_change(vreg_id);
        return;
    }
    /* PR_BC miss (another PR_BC tenant occupies BC): reload from slot,
       then `ld hl,bc`. Cost ≤ the regular slot read. */
    if (vreg_in_pr_bc(f, vreg_id) && f->vregs[vreg_id].width == 2) {
        emit_bc_reload(out, f, vreg_id, sp_adj);
        emit(out, "ld\thl,bc");
        hl_about_to_change(vreg_id);
        return;
    }
    int width = f->vregs[vreg_id].width;
    /* Index-half home widened to HL: read the half via A (ld l,iyl is illegal —
       DD reinterprets both operands), zero-extend. Always valid; no slot. */
    if (width == 1) {
        PhysReg ih = idxhalf_phys(f, vreg_id);
        if (ih != IR_PR_NONE) {
            emit(out, "ld\ta,%s", idxhalf_reg(ih));
            emit(out, "ld\tl,a");
            emit(out, "ld\th,0");
            hl_about_to_change(vreg_id);
            return;
        }
        /* A byte home is slotless for C/B and may be resident in E/D for
           the current lowerer window.  Do not fall through to the frame
           slot: B/C homes deliberately have no slot, and the D/E slot is
           stale while its lazy home is dirty. */
        PhysReg bh = byte_home_phys(f, vreg_id);
        if (bh != IR_PR_NONE && byte_home_holds(vreg_id)) {
            ss_note_cache_read(f, vreg_id);
            /* Keep A intact: IR_MUL stages its first byte in A while the
               second byte is widened into HL. */
            emit(out, "ld\tl,%s", byte_home_reg(bh));
            emit(out, "ld\th,0");
            hl_about_to_change(vreg_id);
            return;
        }
    }
    /* A-cache hit for byte vregs: a dead-skipped byte producer left the
       value ONLY in A (no slot store), so the slot read below would return
       garbage. */
    if (width == 1 && a_has(vreg_id)) {
        emit(out, "ld\tl,a");
        emit(out, "ld\th,0");
        hl_about_to_change(vreg_id);
        return;
    }
    /* [IR_BYTE_REMAT] Re-issue the global load rather than read the slot the
       remat table dropped (an sc1 register byte arg arrives here). sp_adj is
       irrelevant — an absolute load is position-independent. */
    if (width == 1) {
        const Op *br = byte_remat_of(f, vreg_id);
        if (br) {
            emit_byte_remat_to_a(out, br);
            cache_a(vreg_id);
            emit(out, "ld\tl,a");
            emit(out, "ld\th,0");
            hl_about_to_change(vreg_id);
            return;
        }
    }
    /* Rematerialize a constant/address instead of reloading its slot: a
       loop-invariant `ld hl,<const>` (10T) beats `ld hl,(ix+d)` (19T) and
       spills nothing. Cache-miss only (every register hit was checked above).
       A constant ignores sp_adj; a frame address (&local) is sp-relative and
       must count the words pushed so far. */
    if (width == 2 && emit_remat_word_adj(out, f, vreg_id, "hl", sp_adj)) {
        rec_note(REC_REMAT, vreg_id);   /* B4: recovered by rematerialisation */
        hl_about_to_change(vreg_id);
        return;
    }
    /* Past every register-cache hit: a real slot read follows → record
       it for the dead-store analysis. */
    ss_note_reload(f, vreg_id);
    require_slot(f, vreg_id);
    int off = slot_off(f, vreg_id) + sp_adj + L.cur_sp_adjust;
    /* FP-relative fast path. IX captures sp at function entry, so its
       offset to any slot is invariant under push/pop — sp_adj is
       irrelevant for IX addressing. */
    if (fp_active(f)) {
        /* Deepest slot, no pushes outstanding: pop/push reads it from SP
           cheaper than synthetic ld hl,(ix+d). By-coincidence only. Gated on
           sp_adj==0: an outstanding caller push (sp_adj>0) moves the slot to
           sp+sp_adj — use IX addressing instead. */
        if (sp_adj == 0 && width == 2 && fp_tos_slot(f, vreg_id)) {
            emit_pop_hl(out);
            emit(out, "push\thl");
            hl_about_to_change(vreg_id);
            return;
        }
        int ix_off = slot_ix_off(f, vreg_id);
        if (width == 1 && fp_offset_fits(ix_off)) {
            emit(out, "ld\tl,(%s%+d)", frame_reg(), ix_off);
            emit(out, "ld\th,0");
            hl_about_to_change(vreg_id);
            return;
        }
        if (width == 2 && fp_offset_fits(ix_off)
            && fp_offset_fits(ix_off + 1)) {
            emit(out, "ld\thl,(%s%+d)", frame_reg(), ix_off);
            hl_about_to_change(vreg_id);
            return;
        }
    }
    /* Top-of-stack fast path: a slot at sp+0 read whole with `pop hl;
       push hl` — 2 ops vs ~6, no address compute. sp-mode only. */
    if (width == 2 && off == 0 && !fp_active(f)
        && !(f->vregs[vreg_id].flags & IR_VREG_VOLATILE)
        && tos_pushpop_load_ok(f)) {
        emit_pop_hl(out);
        emit(out, "push\thl");
        hl_about_to_change(vreg_id);
        return;
    }
    if (width == 1) {
        /* Reuse a cached slot address instead of recomputing; sp_adj must be
           0 — the byte helpers cache at the canonical sp. */
        if (sp_adj == 0) {
            emit_byte_slot_addr(out, f, vreg_id);
        } else {
            emit(out, "ld\thl,%d", off);
            emit(out, "add\thl,sp");
        }
        emit(out, "ld\tl,(hl)");       /* read the byte straight into L … */
        emit(out, "ld\th,0");          /* … zero-extend; no detour through A */
        hl_about_to_change(vreg_id);   /* HL now holds the value, not the addr */
        return;
    }
    /* Rabbit/kc160 native sp-relative load: one ld hl,(sp+N) vs the
       add-hl-sp + byte ops below. Range-limited per target; also avoids
       the A-clobber the byte path has. */
    if (off >= 0 && off <= sp_rel_max(f)) {
        emit(out, "ld\thl,(sp+%d)", off);
        hl_about_to_change(vreg_id);
        return;
    }
    /* --opt-code-size: the library reads the word at sp+N in one call. It
       clobbers HL, A and the flags, exactly what the inline walk does, and
       leaves DE and BC alone. N counts the pushes outstanding (off already
       includes them); the return address is the helper's own business. */
    if (width == 2 && off >= 1 && off <= 8 && !fp_active(f)
        && slot_size_helpers_ok(f)) {
        emit(out, "call\tl_gint%dsp", off);
        hl_about_to_change(vreg_id);
        return;
    }
    /* 8085: LDSI + LHLX. `ld de,sp+N` points DE at the slot, LHLX loads
       the word. LHLX needs the address in DE, but load_to_hl MUST
       preserve DE (load_binop_operands caches src1 there; clobbering it
       miscompiles, and no cache-based dead-DE test is sound). Park DE on
       the stack across the load: 5B/42c vs the 8B/44c add-hl-sp byte walk,
       no A-clobber — a strict win even with the push/pop. The balanced
       push/pop leaves cur_sp_adjust untouched; just shift the slot offset
       +2 for the in-flight push. */
    if ((IS_8085()) && off >= 0 && off + 2 <= 255) {
        if (depark_probe_on()) {
            const char *why = "FREE";
            dp_total++;
            if      (func_has_de_home(f))  { dp_blk_home++; why = "de_home"; }
            else if (L.rs.de >= 0)         { dp_blk_de++;   why = "de_belief"; }
            else if (L.rs.dehl >= 0)       { dp_blk_dehl++; why = "dehl"; }
            else if (L.pending_spill_v >= 0) { dp_blk_pend++; why = "pending"; }
            else                             dp_free++;
            if (lower_cur_op && lower_cur_op->kind == IR_PUSH_ARG
                && cur_bb && cur_op_idx + 1 < cur_bb->n_ops
                && (cur_bb->ops[cur_op_idx + 1].kind == IR_CALL
                    || cur_bb->ops[cur_op_idx + 1].kind == IR_HCALL))
                dp_precall++;
            if (depark_probe_on() == 2)
                fprintf(stderr, "DEPARKSITE %s v%d off=%d %s\n",
                        f && f->fn ? ir_sym_name(f->fn) : "?", vreg_id, off, why);
        }
        /* Skip the park where DE is dead for a reason that does NOT depend on
           knowing what is in it: the op being lowered is a width-2 PUSH_ARG whose
           next op is the CALL. All that remains of this op is `push hl`
           (gen_push_arg), and the call clobbers DE/E outright — so even a byte
           staged in E with nothing in the cache to say so cannot be read before
           it dies. That is what sank the belief-only version of this test
           (rle/bitfieldbench: `ld a,(hl); ld e,a` then a store through E): the
           evidence has to come from the control flow, not from the cache.
           the park decision itself is adr/0048.

           NB there is deliberately no general "DE looks unused" shortcut here:
           the register cache tracks only whole pairs (rs.a/bc/de/hl), so a value
           living in E or D alone is invisible to it and any belief-only test is
           unsound. Widening this needs real liveness, not a bigger gate. */
        if (!func_has_de_home(f) && L.pending_spill_v < 0
            && lower_cur_op && lower_cur_op->kind == IR_PUSH_ARG
            && cur_bb && cur_op_idx + 1 < cur_bb->n_ops
            && (cur_bb->ops[cur_op_idx + 1].kind == IR_CALL
                || cur_bb->ops[cur_op_idx + 1].kind == IR_HCALL)
            /* ...and the call takes its arguments on the STACK. A believed DE or
               DEHL tenant needs no check otherwise: one that is not recoverable
               (no slot, not remat) cannot survive a call that clobbers DE/HL, so
               it is already dead, and a recoverable one just reloads. The
               exception is __sdcccall(1), which passes args in A/HL/DE — there
               the cache hit can be the ONLY way the call reaches a slotless
               value, so leave those parked. */
            && !(cur_bb->ops[cur_op_idx + 1].kind == IR_CALL
                 && cur_bb->ops[cur_op_idx + 1].call
                 && (cur_bb->ops[cur_op_idx + 1].call->flags & SDCCCALL1))) {
            emit(out, "ld\tde,sp+%d", off);
            emit(out, "ld\thl,(de)");
            invalidate_de_cache();
            hl_about_to_change(vreg_id);
            return;
        }
        emit(out, "push\tde");
        emit(out, "ld\tde,sp+%d", off + 2);
        emit(out, "ld\thl,(de)");
        emit(out, "pop\tde");
        hl_about_to_change(vreg_id);
        return;
    }
    /* Reuse a cached slot address rather than recomputing it, exactly as the
       width==1 rung above does — an `inc hl`/`dec hl` walk beats the 4B
       `ld hl,nn;add hl,sp`. sp_adj must be 0: the cache is kept at the
       canonical sp (emit_slot_addr_off adds cur_sp_adjust itself). */
    if (sp_adj == 0) {
        emit_slot_addr_off(out, f, slot_off(f, vreg_id));
    } else {
        emit(out, "ld\thl,%d", off);
        emit(out, "add\thl,sp");
    }
    emit_word_via_hl(out);
    hl_about_to_change(vreg_id);
}

static void load_to_hl(FILE *out, const Func *f, int vreg_id)
{
    /* sp_adj here is the caller's LOCAL adjustment;
       cur_sp_adjust (outstanding stack-saved longs) is added inside
       load_to_hl_adj's slot-read path. */
    load_to_hl_adj(out, f, vreg_id, 0);
}

/* [SYMADDR_DEREF] Would `load_to_hl(v)` reach the REMATERIALISE rung?

   A mirror of every rung load_to_hl_adj tries BEFORE emit_remat_word: a park to
   pop, a register that already holds the value, or a register home to copy from.
   If any of those hold, the base is already cheap to reach (2-3 bytes) and there
   is nothing to fold. Conservative in the safe direction — a false 0 only loses
   the fold, never correctness. The PR_STACK rung is the one that MUST be
   mirrored: its load is a `pop` that balances a `push` at the def, and
   rematerialising the address instead would leak the parked word.

   Width is 2 because that is the only width emit_remat_word handles, and the
   byte rungs (idxhalf, a_has) sit above it. */
static int hl_load_takes_remat(const Func *f, int v)
{
    if (v < 0 || v >= f->n_vregs || f->vregs[v].width != 2) return 0;
    if (vreg_is_pr_stack(f, v)) return 0;
    if (hl_has(v) || bc_has(v) || de_has(v)) return 0;
    if (g_hc.home_is_word && v == g_hc.func_whome && byte_home_holds(v)) return 0;
    if (vreg_in_exx(f, v) || vreg_in_idx2(f, v) || vreg_in_pr_bc(f, v)) return 0;
    return 1;
}

/* [frame-byte-trunc] One byte of a width-2 frame-resident vreg, read
   directly instead of materialising the whole word into HL. fp-mode only:
   `ld a,(sp+N)` is not a real instruction (unlike the word form, a
   kc160/rabbit native op) — sp-mode falls back to the normal word load.
   `hi` selects the high half (+1; little-endian storage). Caller must have
   already confirmed via hl_load_takes_remat + a remat_def miss that
   load_to_hl would otherwise do a real slot read. */
static int emit_frame_byte_half_for_vreg(FILE *out, const Func *f, int v,
                                         int hi)
{
    if (fp_active(f)) {
        int ix_off = slot_ix_off(f, v) + (hi ? 1 : 0);
        if (fp_offset_fits(ix_off)) {
            emit(out, "ld\ta,(%s%+d)", frame_reg(), ix_off);
            return 1;
        }
    }
    return 0;
}

static void load_byte_to_a(FILE *out, const Func *f, int vreg_id);

/* [frame-byte-trunc] Drop-in for `load_to_hl(v); ld a,h|l` where v's other
   half is not read again: the frame byte read above when it applies, else the
   original idiom. Not for a branch-fused compare: the loop body there usually
   reads v again, and the HL belief load_to_hl leaves is worth keeping. */
static void load_byte_half_to_a(FILE *out, const Func *f, int v, int hi)
{
    if (!opt_disabled("frame-byte-trunc")
        && hl_load_takes_remat(f, v)
        && !(g_hc.remat_def && v >= 0 && v < f->n_vregs && g_hc.remat_def[v])
        && emit_frame_byte_half_for_vreg(out, f, v, hi))
        return;
    /* sp mode, low byte of a word that lives in the frame: read just that byte
       through the slot address, as the byte path of an and/or does, instead of
       loading the whole word and copying L. */
    if (!hi && !fp_active(f) && !opt_disabled("frame-byte-trunc-sp")
        && f->vregs[v].width == 2 && hl_load_takes_remat(f, v)
        && !(g_hc.remat_def && v >= 0 && v < f->n_vregs && g_hc.remat_def[v])) {
        load_byte_to_a(out, f, v);
        return;
    }
    /* A word resident in BC or DE: read the byte straight from its half, so HL
       (often a live pointer) is not clobbered by a copy of the whole word. */
    if (!opt_disabled("byte-half-direct") && f->vregs[v].width == 2
        && !hl_has(v)) {
        if (bc_has(v)) {
            ss_note_cache_read(f, v);
            emit(out, hi ? "ld\ta,b" : "ld\ta,c");
            return;
        }
        if (de_has(v)) {
            ss_note_cache_read(f, v);
            emit(out, hi ? "ld\ta,d" : "ld\ta,e");
            return;
        }
    }
    load_to_hl(out, f, v);
    emit(out, hi ? "ld\ta,h" : "ld\ta,l");
}

/* [SYMADDR_DEREF] Load `base` into HL for a deref at constant offset `off`,
   folding the offset into the symbol where the base is a rematerialisable
   `&symbol`. Returns the offset the CALLER still has to add: 0 when it folded,
   `off` unchanged otherwise. The address is a link-time constant, so folding a
   constant into it is free (`ld hl,_suite+206` for the add chain).

   Only fires where the base would otherwise be rematerialised
   (hl_load_takes_remat) — a base already in a register is cheaper to copy.
   LD_IMM bases are deliberately NOT folded: a NO_SLOT immediate had its own
   miscompile (see the remat marking in ir_lower.c). Negative and zero totals
   fall through to the plain load. Rationale: adr/0052. */
static int load_to_hl_fold_off(FILE *out, const Func *f, int base, int off)
{
    if (off <= 0 || !g_hc.remat_def) goto plain;
    if (!hl_load_takes_remat(f, base)) goto plain;
    {
        const Op *o = g_hc.remat_def[base];
        if (!o || o->kind != IR_LD_SYM || !o->mem.sym) goto plain;
        if (o->mem.offset + off <= 0) goto plain;
        emit(out, "ld\thl,%s%s+%d", ir_sym_prefix(o->mem.sym),
             ir_sym_name(o->mem.sym), o->mem.offset + off);
        rec_note(REC_REMAT, base);
        /* HL is base+off, NOT the base vreg — no belief to advertise. Every
           consumer below commits its own (commit_hl_word / commit_a_byte). */
        invalidate_hl_cache();
        return 0;
    }
plain:
    load_to_hl(out, f, base);
    return off;
}

/* Load 16-bit value into DE (binop second operand). Cache-aware: DE hit
   is a no-op; HL hit uses `ex de,hl`; else load via HL then ex de,hl.
   After: rs.de = vreg_id; HL holds whatever DE was (junk). */
static void load_to_de(FILE *out, const Func *f, int vreg_id)
{
    if (byte_is_parked(f, vreg_id)) {                     /* [byte-park] */
        park_byte_pop(out, f, vreg_id, "de", 1);
        emit(out, "ld\td,0");
        cache_de(vreg_id);
        return;
    }
    /* Stack-transient spill parked at TOS: pop straight into DE (its single use).
       Checked FIRST — before the DE-cache hit — so a stale cache_de(dst) can't
       skip the balancing pop. Doesn't disturb HL. See load_to_hl_adj. */
    if (vreg_is_pr_stack(f, vreg_id) && stack_parked(vreg_id)
        && !(park_more_reads(vreg_id) && de_has(vreg_id))) {
        park_read(out, f, vreg_id, "de");
        cache_de(vreg_id);
        return;
    }
    if (L.rs.de == vreg_id && vreg_id >= 0) {
        ss_note_cache_read(f, vreg_id);
        return;
    }
    /* Word DE-home resident: DE already holds it. A region asserts residency
       through byte_home_holds without setting the DE value belief (see
       cmp_byte_src), and inside the region the slot is stale, so falling
       through would reload an old value over the live home. load_to_hl takes
       the same shortcut. */
    if (g_hc.home_is_word && vreg_id == g_hc.func_whome && vreg_id >= 0
        && byte_home_holds(vreg_id) && f->vregs[vreg_id].width == 2
        && !opt_disabled("de-home-read")) {
        ss_note_cache_read(f, vreg_id);
        cache_de(vreg_id);
        return;
    }
    /* idx2 resident: `push <idx>;pop de` recovers it (HL untouched) —
       cheaper than the per-iteration slot reload. */
    if (vreg_in_exx(f, vreg_id) && f->vregs[vreg_id].width == 2) {
        ss_note_cache_read(f, vreg_id);
        emit(out, "exx");
        emit(out, "push\t%s", exx_pair(f));
        emit(out, "exx");
        emit(out, "pop\tde");
        cache_de(vreg_id);
        return;
    }
    if (vreg_in_idx2(f, vreg_id) && f->vregs[vreg_id].width == 2) {
        ss_note_cache_read(f, vreg_id);
        emit_idx_word_to_reg(out, f, vreg_id, "de");
        cache_de(vreg_id);
        return;
    }
    /* PR_BC hit: copy DE from BC directly. 2 instructions, doesn't
       disturb HL — better than load-via-HL-then-swap. */
    if (bc_has(vreg_id) && f->vregs[vreg_id].width == 2) {
        ss_note_cache_read(f, vreg_id);
        emit(out, "ld\te,c");
        emit(out, "ld\td,b");
        cache_de(vreg_id);
        return;
    }
    /* PR_BC miss with PR_BC allocation: reload BC then take the BC→DE
       cache-hit path. Doesn't touch HL. */
    if (vreg_in_pr_bc(f, vreg_id) && f->vregs[vreg_id].width == 2) {
        emit_bc_reload(out, f, vreg_id, 0);
        emit(out, "ld\te,c");
        emit(out, "ld\td,b");
        cache_de(vreg_id);
        return;
    }
    /* Rematerialize a constant/address into DE instead of a slot read (cache
       miss; not in DE/BC above). Skip when live in HL — the ex de,hl path
       below is cheaper. */
    if (f->vregs[vreg_id].width == 2 && L.rs.hl != vreg_id
        && emit_remat_word(out, f, vreg_id, "de")) {
        rec_note(REC_REMAT, vreg_id);   /* B4: recovered by rematerialisation */
        cache_de(vreg_id);
        return;
    }
    /* FP-relative direct-to-DE: 6 bytes (synthetic `ld de,(ix+d)`) but
       preserves HL — worth the 1-byte difference vs the byte-walk form
       (which clobbers HL and invalidates downstream cache hits).
       Gate on an ix-addressable frame location: slot_off >= 0 covers both a
       real local slot AND a PARAM_IN_PLACE param (at param_caller_off, above
       IX) — a register-only vreg has slot_off == -1 and slot_ix_off would
       synthesise a bogus below-frame offset. Also skip when the value is live
       in HL: the ex de,hl path below is cheaper. */
    if (fp_active(f) && f->vregs[vreg_id].width == 2
        && L.rs.hl != vreg_id
        && slot_off(f, vreg_id) >= 0) {
        /* Deepest slot at TOS: pop de;push de beats synthetic ld de,(ix+d)
           and likewise preserves HL. Real local slots only (params sit above
           IX, never at TOS). */
        if (f->vreg_spill_slot && f->vreg_spill_slot[vreg_id] >= 0
            && fp_tos_slot(f, vreg_id)) {
            ss_note_reload(f, vreg_id);
            emit(out, "pop\tde");
            emit(out, "push\tde");
            cache_de(vreg_id);
            return;
        }
        int ix_off = slot_ix_off(f, vreg_id);
        if (fp_offset_fits(ix_off) && fp_offset_fits(ix_off + 1)) {
            ss_note_reload(f, vreg_id);
            emit(out, "ld\tde,(%s%+d)", frame_reg(), ix_off);
            cache_de(vreg_id);
            return;
        }
    }
    if (L.rs.hl == vreg_id && vreg_id >= 0) {
        /* Served from HL (no slot read) — record the cache hit. */
        ss_note_cache_read(f, vreg_id);
        /* The wanted value is in HL. If it is the pending spill, flushing
           it writes the slot AND leaves it in DE (store_hl's internal
           `ex de,hl`) — the swap's exact result — so resolve instead of
           swapping. */
        if (L.lazy_spill_on && L.pending_spill_v == vreg_id) {
            pending_spill_flush();   /* DE := vreg_id, slot written */
            cache_de(vreg_id);
            return;
        }
        /* [gb-hl-to-de] gbz80 has no `ex de,hl` (a 4-byte push/pop swap):
           when DE holds nothing worth keeping, copy instead, which also
           leaves the value in HL. */
        if (IS_GBZ80() && L.rs.de < 0 && !opt_disabled("gb-hl-to-de")) {
            emit_hl_to_de(out);
            cache_de(vreg_id);
            return;
        }
        emit_ex_de_hl(out);
        /* HL ↔ DE swap: caches swap too. cur_hl now has what DE held
           (the old rs.de or -1); cur_de gets what HL held. */
        swap_hl_de_caches();
        return;
    }
    /* sp-rel direct-to-DE byte walk for width=2. Writes E,D directly
       through (hl), skipping load_to_hl's trailing `ld l,a`. Saves 1 byte
       vs load_to_hl + ex de,hl. HL is clobbered. */
    if (f->vregs[vreg_id].width == 2) {
        require_slot(f, vreg_id);
        int off = slot_sp_off(f, vreg_id);
        /* kc160 native ld de,(sp+d): DE=value, HL untouched — better
           than the byte walk, and leaves a pending HL spill intact. */
        if (IS_KC160()
            && off >= 0 && off <= sp_rel_max(f)) {
            ss_note_reload(f, vreg_id);
            emit(out, "ld\tde,(sp+%d)", off);
            cache_de(vreg_id);
            return;
        }
        /* Rabbit HL-only: ld hl,(sp+N); ex de,hl. Clobbers HL (same as
           the byte walk), so flush a pending spill first. */
        if ((IS_RABBIT() || IS_KC160())
            && off >= 0 && off <= sp_rel_max(f)) {
            pending_spill_resolve();
            ss_note_reload(f, vreg_id);
            emit(out, "ld\thl,(sp+%d)", off);
            emit_ex_de_hl(out);
            hl_about_to_change(-1);
            cache_de(vreg_id);
            return;
        }
        /* Top-of-stack: `pop de; push de` reads the whole word and
           leaves HL (and any pending spill) intact — better than the
           byte walk, which clobbers HL. sp-mode only. */
        if (off == 0 && !fp_active(f) && tos_pushpop_ok(f) && f->frame_size >= 2) {
            ss_note_reload(f, vreg_id);
            emit(out, "pop\tde");
            emit(out, "push\tde");
            cache_de(vreg_id);
            return;
        }
        /* 8085: LDSI + LHLX. `ld de,sp+N` points DE at the slot, LHLX
           loads the word into HL, ex de,hl lands it in DE. 4 bytes vs
           the 7-byte byte walk; like it, clobbers HL. */
        if ((IS_8085()) && off >= 0 && off <= 255) {
            pending_spill_resolve();
            ss_note_reload(f, vreg_id);
            emit(out, "ld\tde,sp+%d", off);
            emit(out, "ld\thl,(de)");
            emit_ex_de_hl(out);
            hl_about_to_change(-1);
            cache_de(vreg_id);
            return;
        }
        /* sp-rel byte walk clobbers HL with the slot address — flush a
           pending spill first (the equal case was handled by the swap
           path above). */
        pending_spill_resolve();
        ss_note_reload(f, vreg_id);
        emit_slot_addr_off(out, f, slot_off(f, vreg_id));
        int ez = IS_EZ80();
        if (ez) {
            emit(out, "ld\tde,(hl)");   /* ez80: DE = *HL (HL preserved) */
        } else {
            load_byte_adv(out, "e", 0);
            load_byte_adv(out, "d", 1);
        }
        cache_de(vreg_id);
        /* HL still holds a known slot address — the base on ez80, the high
           byte after the two-byte walk. Keep it as a reuse source rather
           than throwing it away. */
        hl_about_to_change(-1);
        cache_hl_addr_off(slot_off(f, vreg_id) + (ez ? 0 : 1));
        return;
    }
    /* Byte → DE directly (zero-extend: E=byte, D=0), mirroring load_to_hl's
       width-1 widening but WITHOUT the HL detour (`ld l,..; ld h,0; ex de,hl`)
       — saves the swap and, for the A-cache / fp-ix cases, leaves HL intact
       (so load_to_de_preserve_hl needs no push/pop). A signed byte reaches DE
       already CONV_SX'd to a wider vreg, so a width-1 read is always zero-extend. */
    if (f->vregs[vreg_id].width == 1) {
        if (a_has(vreg_id)) {                    /* byte already in A */
            ss_note_cache_read(f, vreg_id);
            emit(out, "ld\te,a");
            emit(out, "ld\td,0");
            cache_de(vreg_id);
            return;
        }
        /* Z80-family index-half home: these are real DD/FD register moves,
           so widen directly without the A→HL→DE detour. */
        PhysReg ih = idxhalf_phys(f, vreg_id);
        if (ih != IR_PR_NONE) {
            ss_note_cache_read(f, vreg_id);
            emit(out, "ld\te,%s", idxhalf_reg(ih));
            emit(out, "ld\td,0");
            cache_de(vreg_id);
            return;
        }
        /* C/B byte home: widen directly without routing through HL.  The
           home is the low half of BC and survives this DE write; E/D homes
           are deliberately excluded because DE is their backing register. */
        PhysReg bh = byte_home_phys(f, vreg_id);
        if (bh == IR_PR_C || bh == IR_PR_B) {
            ss_note_cache_read(f, vreg_id);
            emit(out, "ld\te,%s", byte_home_reg(bh));
            emit(out, "ld\td,0");
            cache_de(vreg_id);
            return;
        }
        if (fp_active(f) && slot_off(f, vreg_id) >= 0) {
            int ix_off = slot_ix_off(f, vreg_id);
            if (fp_offset_fits(ix_off)) {         /* (ix+d) → E, D=0; HL untouched */
                ss_note_reload(f, vreg_id);
                emit(out, "ld\te,(%s%+d)", frame_reg(), ix_off);
                emit(out, "ld\td,0");
                cache_de(vreg_id);
                return;
            }
        }
        /* sp mode, a plain frame-slot byte: read it into E through the slot
           address and zero D, not into L and across with `ex de,hl`. HL ends
           up holding the address, as it does after the read into L. */
        if (!fp_active(f) && !opt_disabled("byte-de-slot")
            && byte_home_phys(f, vreg_id) == IR_PR_NONE
            && L.rs.hl != vreg_id && !a_has(vreg_id)
            && !vreg_is_pr_stack(f, vreg_id) && !byte_remat_of(f, vreg_id)
            && !(g_hc.remat_def && g_hc.remat_def[vreg_id])
            && !(f->vregs[vreg_id].flags & (IR_VREG_NO_SLOT | IR_VREG_DEAD_SPILL))
            && ir_home_assigned(f, vreg_id) == IR_PR_SPILL
            && slot_off(f, vreg_id) >= 0) {
            ss_note_reload(f, vreg_id);
            require_slot(f, vreg_id);
            pending_spill_resolve();
            emit_byte_slot_addr(out, f, vreg_id);
            emit(out, "ld\te,(hl)%s", vol_stamp(f, vreg_id));
            emit(out, "ld\td,0");
            cache_de(vreg_id);
            return;
        }
    }
    load_to_hl(out, f, vreg_id);
    emit_ex_de_hl(out);
    swap_hl_de_caches();
}

/* Same as load_to_de but preserves HL by wrapping the load in push/pop
   (2 extra bytes), letting the caller keep a cached value in HL. */
static void load_to_de_preserve_hl(FILE *out, const Func *f, int vreg_id)
{
    if (byte_is_parked(f, vreg_id)) {                     /* [byte-park] */
        park_byte_pop(out, f, vreg_id, "de", 1);
        emit(out, "ld\td,0");
        cache_de(vreg_id);
        return;
    }
    /* Stack-transient parked at TOS: `pop de` takes it, leaving HL untouched —
       exactly this function's contract. Checked FIRST (before the DE-cache hit)
       so a stale cache_de(dst) can't skip the balancing pop. (The generic push-hl
       path below would shove HL on top of the park and pop the wrong word.) */
    if (vreg_is_pr_stack(f, vreg_id) && stack_parked(vreg_id)
        && !(park_more_reads(vreg_id) && de_has(vreg_id))) {
        park_read(out, f, vreg_id, "de");
        cache_de(vreg_id);
        return;
    }
    if (L.rs.de == vreg_id && vreg_id >= 0) {
        ss_note_cache_read(f, vreg_id);
        return;
    }
    /* An index or alt-bank home is the only copy of the value: its slot is
       stale, and the kc160 slot read below would take that. Neither read
       touches HL. */
    if (vreg_in_exx(f, vreg_id) && f->vregs[vreg_id].width == 2) {
        ss_note_cache_read(f, vreg_id);
        emit(out, "exx");
        emit(out, "push\t%s", exx_pair(f));
        emit(out, "exx");
        emit(out, "pop\tde");
        cache_de(vreg_id);
        return;
    }
    if (vreg_in_idx2(f, vreg_id) && f->vregs[vreg_id].width == 2) {
        ss_note_cache_read(f, vreg_id);
        emit_idx_word_to_reg(out, f, vreg_id, "de");
        cache_de(vreg_id);
        return;
    }
    /* PR_BC hit: BC→DE doesn't touch HL, so the push/pop is pointless. */
    if (bc_has(vreg_id) && f->vregs[vreg_id].width == 2) {
        ss_note_cache_read(f, vreg_id);
        emit(out, "ld\te,c");
        emit(out, "ld\td,b");
        cache_de(vreg_id);
        return;
    }
    /* PR_BC miss with PR_BC allocation: reload BC (doesn't disturb HL
       when FP is active, but otherwise uses HL — fall through to the
       push/pop path in that case). */
    if (vreg_in_pr_bc(f, vreg_id) && f->vregs[vreg_id].width == 2
        && fp_active(f)) {
        int ix_off = slot_ix_off(f, vreg_id);
        if (fp_offset_fits(ix_off) && fp_offset_fits(ix_off + 1)) {
            emit_bc_reload(out, f, vreg_id, 0);
            emit(out, "ld\te,c");
            emit(out, "ld\td,b");
            cache_de(vreg_id);
            return;
        }
    }
    /* A word slot at the top of the stack: `pop de; push de` reads it without
       touching HL, so there is nothing to save around it. */
    if (L.join_tos_ok && !opt_disabled("tos-de-keep-hl") && !fp_active(f)
        && f->vregs[vreg_id].width == 2 && slot_off(f, vreg_id) >= 0
        && slot_off(f, vreg_id) + L.cur_sp_adjust == 0
        && tos_pushpop_ok(f) && f->frame_size >= 2
        && !vreg_is_pr_stack(f, vreg_id) && !vreg_in_pr_bc(f, vreg_id)
        && !vreg_in_idx2(f, vreg_id) && !vreg_in_exx(f, vreg_id)
        && !vreg_is_remat(f, vreg_id)) {
        ss_note_reload(f, vreg_id);
        emit(out, "pop\tde");
        emit(out, "push\tde");
        cache_de(vreg_id);
        return;
    }
    /* kc160 native ld de,(sp+d) preserves HL on its own — no push/pop. */
    if (IS_KC160() && f->vregs[vreg_id].width == 2
        && slot_off(f, vreg_id) >= 0) {
        int off = slot_sp_off(f, vreg_id);
        if (off >= 0 && off <= sp_rel_max(f)) {
            ss_note_reload(f, vreg_id);
            emit(out, "ld\tde,(sp+%d)", off);
            cache_de(vreg_id);
            return;
        }
    }
    /* Rabbit: park HL in DE across the load — ex de,hl; ld hl,(sp+d);
       ex de,hl. DE ends with the value, HL restored, no stack touch. */
    if ((IS_RABBIT() || IS_KC160()) && f->vregs[vreg_id].width == 2
        && slot_off(f, vreg_id) >= 0) {
        int off = slot_sp_off(f, vreg_id);
        if (off >= 0 && off <= sp_rel_max(f)) {
            ss_note_reload(f, vreg_id);
            emit_ex_de_hl(out);
            emit(out, "ld\thl,(sp+%d)", off);
            emit_ex_de_hl(out);
            cache_de(vreg_id);
            return;
        }
    }
    /* Byte via A-cache or an (ix+d) slot loads straight into E/D without
       touching HL (see load_to_de's width-1 path) — no push/pop needed. */
    if (f->vregs[vreg_id].width == 1
        && (a_has(vreg_id)
            || idxhalf_phys(f, vreg_id) != IR_PR_NONE
            || (fp_active(f) && slot_off(f, vreg_id) >= 0
                && fp_offset_fits(slot_ix_off(f, vreg_id))))) {
        load_to_de(out, f, vreg_id);
        return;
    }
    /* [de-keep-hl] An index home and an (ix+d) word slot both reach DE
       without HL (`lea de,iy` / `push iy; pop de`, `ld de,(ix+d)`). */
    if (f->vregs[vreg_id].width == 2 && L.rs.hl != vreg_id
        && !vreg_is_pr_stack(f, vreg_id) && !opt_disabled("de-keep-hl")) {
        int direct = vreg_in_idx2(f, vreg_id);
        if (!direct && fp_active(f) && slot_off(f, vreg_id) >= 0
            && !(f->vreg_spill_slot && f->vreg_spill_slot[vreg_id] >= 0
                 && fp_tos_slot(f, vreg_id))) {
            int ix_off = slot_ix_off(f, vreg_id);
            direct = fp_offset_fits(ix_off) && fp_offset_fits(ix_off + 1);
        }
        if (direct) {
            load_to_de(out, f, vreg_id);
            return;
        }
    }
    emit_sp(out, 2, "push\thl");
    load_to_de(out, f, vreg_id);
    L.cur_sp_adjust -= 2;
    emit_pop_hl(out);
    /* HL is restored to its prior value — cache stands. */
}

/* Store HL to a vreg's frame slot. Wrapper sets the [dead-store] write context
   (save/restore — nests via pending_spill_resolve) so every slot_off it makes is
   attributed to the write count. */
static void store_hl_impl(FILE *out, const Func *f, int vreg_id);
static void store_hl(FILE *out, const Func *f, int vreg_id)
{
    int save = slot_write_ctx; slot_write_ctx = 1;
    store_hl_impl(out, f, vreg_id);
    slot_write_ctx = save;
}
static void store_hl_impl(FILE *out, const Func *f, int vreg_id)
{
    /* [dead-store word] Dead slot store (see store_hl_keep_hl_impl). This
       helper's contract is DE=value / HL=junk, so the store collapses to the
       single `ex de,hl` that moves the value into place; cache DE for the
       readers. A caller that wanted HL back emits its own `ex de,hl` and copt
       #284 cancels the pair. */
    if (vreg_id >= 0 && (f->vregs[vreg_id].flags & IR_VREG_DEAD_SPILL)) {
        emit_ex_de_hl(out);
        swap_hl_de_caches();
        /* ASSERT the belief, do not merely swap it. This helper's contract is
           that the value arrives in HL, but the CACHE need not already say so
           — and after the swap the DE belief is then whatever rs.hl happened
           to hold, which may be nothing. With the slot still present that did
           not matter, because every reader could fall back to it. With the
           slot elided the readers have nowhere to go and abort. The keep_hl
           variant below always got this right because it calls cache_hl
           outright. (libsrc asctime, regis/tek401x drawto.) */
        cache_de(vreg_id);
        return;
    }
    /* Stack-transient (IR_PR_STACK): park HL on the stack, don't slot-store to
       the -1 sentinel (which the sp fallback turns into a write at sp-1).
       Defensive catch-all for producers that reach store_hl directly rather than
       commit_hl_word/spill_and_swap (which already park). The single use pops it;
       load_to_* check the park before any cache, so a caller's later cache_hl(v)
       can't skip the pop. */
    if (vreg_id >= 0 && vreg_is_pr_stack(f, vreg_id)) {
        L.pv_expect_push = 1; L.pv_next_vreg = vreg_id;   /* [IR_PARK_VERIFY] this push IS the park */
        emit_sp(out, 2, "push\thl");
        park_note_push(vreg_id);
        return;
    }
    if (fp_active(f)) {
        /* Deepest slot at TOS: discard the word (inc sp x2) and push the
           value — cheaper than synthetic ld (ix+d),hl, same contract
           (DE=value, HL=junk). By-coincidence only. */
        if (fp_tos_slot(f, vreg_id)) {
            emit_ex_de_hl(out);
            emit(out, "inc\tsp");
            emit(out, "inc\tsp");
            emit(out, "push\tde");
            return;
        }
        int ix_off = slot_ix_off(f, vreg_id);
        if (fp_offset_fits(ix_off) && fp_offset_fits(ix_off + 1)) {
            /* Honour the store_hl contract (DE=value, HL=junk after) —
               many sites end with `store_hl; ex de,hl` to restore HL. */
            emit(out, "ld\t(%s%+d),hl%s", frame_reg(), ix_off,
                 vol_stamp(f, vreg_id));
            emit_ex_de_hl(out);
            return;
        }
    }
    int off = slot_sp_off(f, vreg_id);
    /* Rabbit/kc160 native sp-relative store: ld (sp+N),hl then the
       contract ex de,hl (DE=value, HL=junk) — mirrors the fp path. */
    if (off >= 0 && off <= sp_rel_max(f)) {
        emit(out, "ld\t(sp+%d),hl%s", off, vol_stamp(f, vreg_id));
        emit_ex_de_hl(out);
        return;
    }
    /* Top-of-stack: discard the slot word (inc sp x2) and push the value.
       Honours the contract (DE=value, HL=junk). sp-mode only, 4 ops vs the
       6-op byte walk. */
    if (off == 0 && !fp_active(f) && tos_pushpop_ok(f) && f->frame_size >= 2) {
        emit_ex_de_hl(out);        /* DE = value */
        emit(out, "inc\tsp");
        emit(out, "inc\tsp");
        emit(out, "push\tde");
        return;
    }
    /* 8085: LDSI + SHLX. `ld de,sp+N` points DE at the slot, SHLX stores HL
       through it; the trailing ex de,hl restores the contract (DE=value,
       HL=junk). 4 bytes vs the 6-byte byte walk. Clobbering DE is
       consistent — the byte walk's leading `ex de,hl` destroys it too. */
    if ((IS_8085()) && off >= 0 && off <= 255) {
        emit(out, "ld\tde,sp+%d", off);
        emit(out, "ld\t(de),hl");
        emit_ex_de_hl(out);
        return;
    }
    emit_ex_de_hl(out);        /* DE = value */
    emit(out, "ld\thl,%d", off);
    emit(out, "add\thl,sp");
    if (ez80_store_pair(out, "e", "d", vol_stamp(f, vreg_id))) return;
    emit(out, "ld\t(hl),e%s", vol_stamp(f, vreg_id));
    emit(out, "inc\thl");
    emit(out, "ld\t(hl),d");
}

/* HL-native store: same slot write as store_hl but leaves the value in HL
   (DE=junk), NOT DE. store_hl's "DE=value" contract forces a gratuitous
   `ex de,hl` that HL-wanting callers undo with a second `ex de,hl` (the value
   is ALREADY in HL and every slot write here preserves it) — a DE round-trip
   copt then has to clean up. This is the store for callers that want HL after:
   the value stays put, the ex de,hl pair never exists. The old-TOS discard uses
   `pop de` (dead DE) not `inc sp; inc sp` (1B/2T cheaper). DE cache dropped. */
/* Write-context wrapper, mirroring store_hl's: this helper IS a store, so every
   slot_off/slot_ix_off it makes must be attributed to the WRITE count. Without
   it a call-result spill (its main caller, ir_lower_call.inc.c) looked "never
   written but read" to the dead-store read/write split, hiding every dead
   call-result store. */
static int store_hl_keep_hl_impl(FILE *out, const Func *f, int vreg_id);
static int g_keep_hl_no_ssd;
static int store_hl_keep_hl(FILE *out, const Func *f, int vreg_id)
{
    int save = slot_write_ctx; slot_write_ctx = 1;
    int r = store_hl_keep_hl_impl(out, f, vreg_id);
    slot_write_ctx = save;
    return r;
}
/* A cached register tenant that is dead after this store may be discarded; a
   live tenant should use another free register or the INC SP rung. Missing
   liveness is conservative, including across a block boundary. */
static int tos_store_vreg_live_after(const Func *f, int vreg)
{
    if (vreg < 0) return 0;
    if (!f || vreg >= f->n_vregs || !cur_bb) return 1;
    const BitSet *live = cur_op_idx + 1 < cur_bb->n_ops
        ? ir_op_live_in(cur_bb, cur_op_idx + 1) : cur_bb->live_out;
    if (!live) return 1;
    return ir_bitset_get(live, vreg);
}
/* Set by a caller that must always write the slot: its reads are not all seen
   by the lazy-spill analysis (the loop-carried pointer of a byte `*p++`). */
static int store_hl_keep_hl_impl(FILE *out, const Func *f, int vreg_id)
{
    /* [dead-store word] Slot written but never read (read/write split,
       coalescing-checked; ir_assign_slots dropped the slot on the re-lower).
       The value is already in HL and this helper's contract is HL=value, so the
       store simply disappears — cache HL so every reader is served from it
       (same BB, or the next via bb_hl_out). Width-2 only; set only on the
       re-lower. */
    if (vreg_id >= 0 && (f->vregs[vreg_id].flags & IR_VREG_DEAD_SPILL)) {
        /* The store is dead, but its REGISTER side effects are not. The real
           path reaches the slot through HL, so it first moves the value to DE
           (`ex de,hl`) and restores HL from there — leaving a SECOND copy in
           DE that the code after it may be compiled against. Dropping the
           store alone removes that copy, and a consumer needing the value
           twice (asctime's `dayofweek(...)*3`, which is `add hl,hl` then
           `add hl,de`) then has nowhere to get the second one: HL has been
           consumed and the slot is gone.

           So reproduce the register effects, not just the memory one. This is
           2 bytes against the 6+ the store cost, and it keeps the elided
           render's register state identical to the render the deadness was
           measured on — which is what makes "rd=0 last time" still true. */
        emit_hl_to_de(out);
        cache_de(vreg_id);
        cache_hl(vreg_id);
        return 1;
    }
    /* No frame slot to store into. Dead-frame elision drops every slot and
       re-lowers, so a store can outlive its slot; the value is register-only
       from here. Emitting the offset anyway would address sp+(-1) — below the
       frame — or, when a stale offset survived as 0, the return address. The
       elision only runs once frame_fully_dead proves no slot is read, so the
       store is dead by construction and keeping the value in HL is complete.
       Mirrors the IR_VREG_DEAD_SPILL case above. */
    if (vreg_id >= 0 && slot_off(f, vreg_id) < 0
        && !(f->vregs[vreg_id].flags & IR_VREG_PARAM_IN_PLACE)) {
        cache_hl(vreg_id);
        return 1;
    }
    if (vreg_id >= 0 && vreg_is_pr_stack(f, vreg_id)) {
        L.pv_expect_push = 1; L.pv_next_vreg = vreg_id;   /* [IR_PARK_VERIFY] this push IS the park */
        emit_sp(out, 2, "push\thl");            /* HL preserved by push */
        park_note_push(vreg_id);
        return 1;
    }
    /* [ss-keep-hl] Lazy spill: a word call result (or other keep-HL commit)
       whose slot no later use reads. Each path below drops only its store and
       keeps its register result: the value stays in HL (return 1), or the
       last path leaves it in DE (return 0). Code after this was compiled
       against that register in the render that proved the store dead. */
    int ssd = 0;
    if (vreg_id >= 0 && !opt_disabled("ss-keep-hl") && !g_keep_hl_no_ssd) {
        ss_note_store(f, vreg_id);
        ssd = ss_store_dead_here();
    }
    if (fp_active(f)) {
        /* not while E or DE holds a home: the ix store below keeps it */
        if (fp_tos_slot(f, vreg_id) && L.cur_de_byte_home_vreg < 0) {
            if (ssd) return 1;
            emit(out, "pop\tde");               /* discard old TOS word (DE dead) */
            emit(out, "push\thl");              /* store; HL preserved */
            invalidate_de_cache();
            return 1;
        }
        int ix_off = slot_ix_off(f, vreg_id);
        if (fp_offset_fits(ix_off) && fp_offset_fits(ix_off + 1)) {
            if (ssd) return 1;
            emit(out, "ld\t(%s%+d),hl%s", frame_reg(), ix_off,
                 vol_stamp(f, vreg_id));         /* HL preserved — no ex */
            return 1;
        }
    }
    int off = slot_sp_off(f, vreg_id);
    if (off >= 0 && off <= sp_rel_max(f)) {
        if (ssd) return 1;
        emit(out, "ld\t(sp+%d),hl%s", off, vol_stamp(f, vreg_id));  /* HL preserved */
        return 1;
    }
    /* Stack-relative store alternative for CPUs without a native
       `ld (sp+n),hl`. `pop de; push hl` is the cheapest rung when DE is free;
       POP AF is the same cost when only A is free; otherwise discard the old
       word with two `inc sp` instructions and push HL. The latter is 2T slower
       than POP/PUSH on Z80 (and 4T slower on GBZ80), but preserves registers,
       flags, and write-only volatile semantics. Rabbit and KC160 have a native
       store and took the direct-address path above. */
    int tos_store_ok = !IS_RABBIT() && !IS_KC160();
    int ktrip_pending = 0;
    if (IS_8085() && cur_bb && cur_op_idx >= 0
        && cur_op_idx < cur_bb->n_ops
        && cur_bb->ops[cur_op_idx].kind == IR_DEC) {
        int j = cur_op_idx + 1;
        while (j < cur_bb->n_ops && cur_bb->ops[j].kind == IR_NOP) j++;
        ktrip_pending = j < cur_bb->n_ops
            && cur_bb->ops[j].kind == IR_BR_COND
            && cur_bb->ops[j].imm == IR_BRCOND_KTRIP;
    }
    /* Keep the optional selector default-on only for the CPU with no losing
       corpus cells. Volatile write-only handling above is unconditional. */
    int tos_store_selector_on = IS_GBZ80();
    if (off == 0 && !fp_active(f) && tos_store_ok && f->frame_size >= 2
        && vreg_id >= 0) {
        int is_volatile = (f->vregs[vreg_id].flags & IR_VREG_VOLATILE) != 0;
        if (is_volatile) {
            if (!ktrip_pending) {
                emit_sp(out, -1, "inc\tsp");
                emit_sp(out, -1, "inc\tsp");
                emit_sp(out,  2, "push\thl%s", vol_stamp(f, vreg_id));
                return 1;
            }
        } else if (tos_store_selector_on) {
            int de_live = (L.rs.de >= 0 && L.rs.de != vreg_id
                           && tos_store_vreg_live_after(f, L.rs.de))
                       || (L.rs.dehl >= 0 && L.rs.dehl != vreg_id
                           && tos_store_vreg_live_after(f, L.rs.dehl));
            int de_free = !de_live && L.cur_de_byte_home_vreg < 0;
            if (!is_volatile && de_free) {
                if (ssd) return 1;
                emit(out, "pop\tde");
                emit(out, "push\thl");
                invalidate_de_cache();
                return 1;
            }
            int a_free = L.rs.a < 0
                      || !tos_store_vreg_live_after(f, L.rs.a);
            if (!is_volatile && !ktrip_pending && CPU_POP_AF_IS_SAFE()
                && a_free) {
                if (ssd) return 1;
                emit(out, "pop\taf");
                emit(out, "push\thl");
                invalidate_a_cache();
                return 1;
            }
            if (!ktrip_pending) {
                if (ssd) return 1;
                emit_sp(out, -1, "inc\tsp");
                emit_sp(out, -1, "inc\tsp");
                emit_sp(out,  2, "push\thl%s", vol_stamp(f, vreg_id));
                return 1;
            }
        }
    }
    /* Keep the legacy non-volatile sequence when the selector is disabled.
       Volatile stores always use the write-only route above. */
    if (off == 0 && !fp_active(f) && tos_pushpop_ok(f) && f->frame_size >= 2
        && vreg_id >= 0
        && !(f->vregs[vreg_id].flags & IR_VREG_VOLATILE)
        && !tos_store_selector_on) {
        /* E or DE may hold a home, which `pop de` would destroy. */
        if (L.cur_de_byte_home_vreg < 0) {
            if (ssd) return 1;
            emit(out, "pop\tde");
            emit(out, "push\thl");
            invalidate_de_cache();
            return 1;
        }
        if (!ktrip_pending) {
            if (ssd) return 1;
            emit_sp(out, -1, "inc\tsp");
            emit_sp(out, -1, "inc\tsp");
            emit_sp(out,  2, "push\thl");
            return 1;
        }
    }
    if ((IS_8085()) && off >= 0 && off <= 255) {
        if (ssd) return 1;
        emit(out, "ld\tde,sp+%d", off);         /* DE = &slot (dead after) */
        emit(out, "ld\t(de),hl");               /* HL preserved */
        invalidate_de_cache();
        return 1;
    }
    /* z80 sp-mode large-offset byte walk: HL is needed for the slot address, so
       stage the value in DE and LEAVE it there — forcing it back to HL would
       cost the very `ex de,hl` we are eliminating. Return 0 so the caller caches
       DE. Identical cost to store_hl's fallback. */
    if (ssd) {
        /* DE = value, as the store path leaves it (gbz80: copy, its
           `ex de,hl` is a stack swap) */
        if (IS_GBZ80()) emit_hl_to_de(out);
        else emit_ex_de_hl(out);
        invalidate_hl_cache();
        return 0;
    }
    emit_ex_de_hl(out);        /* DE = value; HL scratch for the address */
    emit(out, "ld\thl,%d", off);
    emit(out, "add\thl,sp");
    int hl_hi = 1;                 /* HL ends on the slot's high byte ... */
    if (ez80_store_pair(out, "e", "d", vol_stamp(f, vreg_id))) hl_hi = 0;   /* ... or on its low byte */
    else {
        emit(out, "ld\t(hl),e%s", vol_stamp(f, vreg_id));
        emit(out, "inc\thl");
        emit(out, "ld\t(hl),d");
    }
    /* HL is not junk: it points at the slot's HIGH byte (low byte after the
       ez80 pair store). Publishing that as an
       address belief lets the next slot access walk to it with inc/dec instead
       of recomputing `ld hl,nn;add hl,sp`. invalidate_hl_cache() first, for the
       DE/DEHL/A clobbers and the pending-spill flush it also performs. */
    invalidate_hl_cache();         /* HL holds the slot address, not the value */
    cache_hl_addr_off(slot_off(f, vreg_id) + hl_hi);
    return 0;                      /* value left in DE */
}

/* Byte-home residency state. Defined here (ahead of the byte
   load/store emitters that read them); helper functions live further down. */
/* Home-resident loop: the bb-id span [lo,hi] of a loop the slot-backed E/D
   home stays register-resident across (compute_home_region proves every body
   op preserves E and the home is live-in at the header). Within it the
   per-iteration spill is suppressed and residency is ASSERTED at the header
   (the single forward pass can't carry E in over the unlowered back-edge).
   -1 = no such loop. */
/* Word DE-home only: id of a dedicated loop-exit block (reached ONLY from the
   resident region) at whose entry the home is flushed ONCE — hoisting the
   flush off the per-iteration header path. -1 = not applicable → fall back to
   the per-iter header flush. */

/* Windowed A-carry safety gate (RESIDENCY_HANDOVER first increment). Caching A
   after a slot read (so a chained reader — same BB or, via bb_a_out, the next
   compare-arm BB — elides the reload) is sound only while A's belief cannot go
   stale. The whole-function `wc<=1` gate is the conservative superset. Relax it
   to a per-op reaching check: it is ALSO safe to cache when the vreg is
   READ-ONLY for the remainder of the current BB — i.e. no later op in this BB
   rewrites it (dst==v or a POSTSTEP on v). Any such later write (e.g. an
   `inc (ix+d)` loop-counter poststep that bypasses A) would leave the A cache
   pointing at a stale value; the read-only-to-BB-end window forbids exactly
   that. Cross-BB carry is separately gated by bb_a_out (consensus + live_in),
   and the A cache is reset at every BB entry, so within-BB read-only suffices. */
static int a_cache_carry_safe(const Func *f, int vreg_id)
{
    (void)f;
    if (L.vreg_wc && L.vreg_wc[vreg_id] <= 1) return 1;   /* never rewritten */
    /* Widened window (a-carry): also safe when the VREG is READ-ONLY for the
       rest of this BB (no later dst==v / POSTSTEP on v). Historically this alone
       was UNSOUND — it ignores PHYSICAL A being clobbered between the cache_a and
       the reuse (a class of direct `ld a,…` inline emits). It is sound ONLY paired
       with the vemit invalidate-by-default A tracker (also gated on a-carry),
       which drops rs.a
       across any A-value-changing line. Cross-BB carry stays gated by bb_a_out;
       the A-cache resets at every BB entry, so within-BB read-only suffices. */
    if (!cur_bb) return 0;                                /* no context → refuse */
    for (int j = cur_op_idx + 1; j < cur_bb->n_ops; j++) {
        const Op *o = &cur_bb->ops[j];
        if (o->dst == vreg_id) return 0;
        if (o->kind == IR_POSTSTEP && o->src[0] == vreg_id) return 0;
    }
    return 1;
}

/* Load 8-bit value from a vreg's frame slot into A. Cache-aware:
   if A already holds the wanted vreg, skip the slot read. */
static void load_byte_to_a(FILE *out, const Func *f, int vreg_id)
{
    /* AF-parked NO_SLOT byte (store_a_byte pushed it): pop it back. LIFO — only
       the top entry, and only while still at TOS (cur_sp_adjust unchanged since
       the park). Checked before the A-cache so the push always balances. */
    if (L.af_park_depth > 0
        && L.af_park_vreg[L.af_park_depth - 1] == vreg_id
        && L.cur_sp_adjust == L.af_park_spadj[L.af_park_depth - 1]) {
        emit_sp(out, -2, "pop\taf");
        L.af_park_depth--;
        cache_a(vreg_id);
        return;
    }
    /* Stack-transient word parked at TOS: pop into HL, low byte → A. Before the
       A-cache hit so a stale a_has can't skip the pop. */
    if (vreg_is_pr_stack(f, vreg_id) && stack_parked(vreg_id)) {
        if (f->vregs[vreg_id].width == 1) {      /* [byte-park] */
            if (L.park_lo[L.n_park - 1]) {       /* `push hl`, the byte in L */
                pending_spill_resolve();
                park_read(out, f, vreg_id, "hl");
                emit(out, "ld\ta,l");
                hl_about_to_change(-1);
            } else {
                park_read(out, f, vreg_id, "af");
            }
            cache_a(vreg_id);
            return;
        }
        park_read(out, f, vreg_id, "hl");
        emit(out, "ld\ta,l");
        cache_a(vreg_id);
        return;
    }
    if (a_has(vreg_id)) return;
    /* Index-half home: always valid (slotless, never clobbered) — read direct. */
    PhysReg ih = idxhalf_phys(f, vreg_id);
    if (ih != IR_PR_NONE) {
        emit(out, "ld\ta,%s", idxhalf_reg(ih));
        cache_a(vreg_id);
        return;
    }
    /* Byte home (PR_C/E/D/B): when the register currently holds this vreg,
       read it directly (C-home: always; E/D-home: when not clobbered). */
    PhysReg bh = byte_home_phys(f, vreg_id);
    if (bh != IR_PR_NONE && byte_home_holds(vreg_id)) {
        emit(out, "ld\ta,%s", byte_home_reg(bh));
        cache_a(vreg_id);
        return;
    }
    /* The width-2 DE home resident in DE: its low byte is E. The residency
       tracker is separate from the generic DE cache, so `de_has` may not name
       the home; reading its slot instead is stale once the in-loop def updates
       DE in place (`v >>= 1`). */
    if (g_hc.home_is_word && vreg_id == g_hc.func_whome && byte_home_holds(vreg_id)
        && !opt_disabled("declean-home-byte")) {
        emit(out, "ld\ta,e");
        cache_a(vreg_id);
        return;
    }
    /* Byte values held in HL/DE keep the meaningful byte in the low
       register (L / E). Honour those caches so a producer that left the
       byte in HL (no spill) is still readable. */
    if (hl_has(vreg_id)) { ss_note_cache_read(f, vreg_id); emit(out, "ld\ta,l"); return; }
    if (de_has(vreg_id)) { ss_note_cache_read(f, vreg_id); emit(out, "ld\ta,e"); return; }
    /* A word resident in BC keeps its low byte in C — read it directly.
       Without this a byte-extract of a BC-homed value (e.g. `i & 15` where the
       induction var i rides BC) fell to a SLOT read of a slot the BC home never
       writes → stale value (all-'a' fill bug). Mirrors the DE case. */
    if (bc_has(vreg_id)) { ss_note_cache_read(f, vreg_id); emit(out, "ld\ta,c"); return; }
    /* idx2-homed word: the whole vreg lives in the spare index register with NO
       stack slot, so the slot read below would address a NO_SLOT (-1) offset
       below sp — garbage. Recover the word into HL (push/pop works on every CPU
       that has idx2, incl. rabbit/kc160 which lack index-half byte access) and
       take the low byte. z80/z80n never reach here for a byte-read counter —
       idx2_counter_hostile_use keeps it out of idx2 there; on ez80/kc160/rabbit
       the gate is off, so this is the byte-read that was mis-lowered. */
    if (vreg_in_idx2(f, vreg_id) && f->vregs[vreg_id].width == 2) {
        emit_idx_word_to_reg(out, f, vreg_id, "hl");
        emit(out, "ld\ta,l");
        invalidate_hl_keep_de();
        cache_a(vreg_id);
        return;
    }
    /* [IR_BYTE_REMAT] Rematerialise a single-use global byte load into A. */
    {
        const Op *br = byte_remat_of(f, vreg_id);
        if (br) {
            emit_byte_remat_to_a(out, br);
            cache_a(vreg_id);
            return;
        }
    }
    /* A REMAT word (LD_IMM / LD_SYM / LEA) has NO SLOT by construction — its
       readers re-materialise it. The byte reads below would address its absent
       slot: slot_off returns -1, so sp-mode emitted `ld hl,-1; add hl,sp;
       ld a,(hl)` and read BELOW the stack. Re-materialise into HL and take the
       low byte. Only surfaces where the value is read a BYTE at a time — the
       word paths (load_to_hl/de/bc) already call emit_remat_word. */
    if (vreg_id >= 0 && f->vregs[vreg_id].width == 2
        && vreg_is_remat(f, vreg_id)) {
        /* A constant's low byte is an immediate: no HL, no belief to drop. */
        const Op *rd = g_hc.remat_def ? g_hc.remat_def[vreg_id] : NULL;
        if (rd && rd->kind == IR_LD_IMM) {
            emit(out, "ld\ta,%u", (unsigned)((uint64_t)rd->imm & 0xff));
            invalidate_a_cache();
            return;
        }
        if (emit_remat_word(out, f, vreg_id, "hl")) {
            emit(out, "ld\ta,l");
            invalidate_hl_cache();   /* HL took the rebuilt value */
            return;
        }
    }
    /* Past the register-cache hits: a slot read follows (fp or sp). */
    ss_note_reload(f, vreg_id);
    require_slot(f, vreg_id);
    if (fp_active(f)) {
        int ix_off = slot_ix_off(f, vreg_id);
        if (fp_offset_fits(ix_off)) {
            emit(out, "ld\ta,(%s%+d)%s", frame_reg(), ix_off,
                 vol_stamp(f, vreg_id));
            /* A now holds the byte — cache it (non-volatile only) so a chained
               read (e.g. the same char tested in an if/switch chain, incl.
               across BBs via bb_a_out) reloads nothing. */
            if (!(f->vregs[vreg_id].flags & IR_VREG_VOLATILE)
                && a_cache_carry_safe(f, vreg_id)) cache_a(vreg_id);
            return;
        }
    }
    /* The sp-rel slot read clobbers HL with the slot address. Reuse the
       cached slot address (exact or within 2 bytes via inc/dec hl) instead
       of recomputing; emit_byte_slot_addr advertises it for the next access.
       NOTE: a slot-backed home is NOT re-homed into E on a read — the home
       register is (re)established only by a WRITE (store_a_byte). Re-homing
       on a read would put the value in E during a DE-clobbering op that
       reads it (e.g. `a + *p` promoted to `add hl,de`), corrupting E. */
    pending_spill_resolve();
    emit_byte_slot_addr(out, f, vreg_id);
    emit(out, "ld\ta,(hl)%s", vol_stamp(f, vreg_id));
    if (!(f->vregs[vreg_id].flags & IR_VREG_VOLATILE)
                && a_cache_carry_safe(f, vreg_id)) cache_a(vreg_id);
}

/* Store A to a vreg's 8-bit frame slot. Clobbers HL+E. Wrapper sets the
   [dead-store] write context (save/restore — nests via pending_spill_resolve)
   so every slot_off it makes counts as a write, not a read. */
static void store_a_byte_impl(FILE *out, const Func *f, int vreg_id);
static int byte_home_is_de_lane(int v);
static void byte_home_bc_written(PhysReg bh);
/* Store the byte held in register `reg` (l, e, c ...) as vreg's value. Where the
   frame slot is a plain (ix+d) the store is `ld (ix+d),reg` and A is never
   touched; every other path loads A first and goes through store_a_byte. */
static const char *g_store_src;
/* load_to_dehl on a stack-top long: pop it and leave the slot empty (see gen_shl_cxor). */
static int g_dehl_tos_nopush, g_dehl_tos_popped;
static void store_a_byte(FILE *out, const Func *f, int vreg_id);
static void store_byte_from_reg(FILE *out, const Func *f, int vreg_id,
                                const char *reg)
{
    g_store_src = reg;
    store_a_byte(out, f, vreg_id);
    g_store_src = NULL;
}
static void store_a_byte(FILE *out, const Func *f, int vreg_id)
{
    int save = slot_write_ctx; slot_write_ctx = 1;
    store_a_byte_impl(out, f, vreg_id);
    slot_write_ctx = save;
}
/* Does the op right after the current one read v? Then A should keep it. */
static int store_next_op_reads(const Func *f, int v)
{
    (void)f;
    if (!cur_bb || cur_op_idx + 1 >= cur_bb->n_ops) return 0;
    int uses[16];
    int nu = ir_op_uses(&cur_bb->ops[cur_op_idx + 1], uses,
                        (int)(sizeof uses / sizeof uses[0]));
    for (int i = 0; i < nu; i++) if (uses[i] == v) return 1;
    return 0;
}

static void store_a_byte_impl(FILE *out, const Func *f, int vreg_id)
{
    const char *sreg = g_store_src;
    g_store_src = NULL;
    /* [byte-park] The byte is in L already: park HL, A is not touched. */
    if (sreg && !strcmp(sreg, "l") && vreg_is_pr_stack(f, vreg_id) && !fp_active(f)) {
        L.pv_expect_push = 1; L.pv_next_vreg = vreg_id;
        emit_sp(out, 2, "push\thl");
        park_note_push(vreg_id);
        if (L.n_park > 0) L.park_lo[L.n_park - 1] = 1;
        bpk_pushes++;
        return;
    }
    if (sreg) {
        /* register source: only the plain frame-slot store avoids A */
        const VReg *sv = &f->vregs[vreg_id];
        if (!opt_disabled("byte-store-reg") && fp_active(f) && !L.cur_frameless
            && !vreg_is_pr_stack(f, vreg_id)
            && !(sv->flags & (IR_VREG_VOLATILE | IR_VREG_DEAD_SPILL | IR_VREG_NO_SLOT))
            && idxhalf_phys(f, vreg_id) == IR_PR_NONE
            && byte_home_phys(f, vreg_id) == IR_PR_NONE
            && slot_off(f, vreg_id) >= 0
            && !store_next_op_reads(f, vreg_id)) {
            ss_note_store(f, vreg_id);
            if (!ss_store_dead_here()) {
                int ix_off = slot_ix_off(f, vreg_id);
                if (fp_offset_fits(ix_off)) {
                    emit(out, "ld\t(%s%+d),%s", frame_reg(), ix_off, sreg);
                    return;
                }
            }
        }
        emit(out, "ld\ta,%s", sreg);
    }
    /* [byte-park] Parked on the stack. A is not advertised as holding it, so the
       reader goes through the loader that pops. */
    if (vreg_is_pr_stack(f, vreg_id)) {
        L.pv_expect_push = 1; L.pv_next_vreg = vreg_id;
        emit_sp(out, 2, "push\taf");
        park_note_push(vreg_id);
        invalidate_a_cache();
        bpk_pushes++;
        return;
    }
    /* [dead-store] Dead spill: the slot is written but never read (proven by
       the read/write split, coalescing-checked). Skip the store entirely — A
       already holds the value; cache it so every use (same BB, or the next via
       bb_a_out) reads it from A. ir_assign_slots dropped the slot, so there is
       nothing to write; the frame shrinks and deadframe may go frameless. Set
       only on the re-lower (first render never has it), width-1 only. */
    if (f->vregs[vreg_id].flags & IR_VREG_DEAD_SPILL) {
        cache_a(vreg_id);
        return;
    }
    /* Index-half home: write the half, keep A cached. Slotless + clobber-free
       so no slot store, no dirty tracking — the value simply rides the half. */
    PhysReg ih = idxhalf_phys(f, vreg_id);
    if (ih != IR_PR_NONE) {
        emit(out, "ld\t%s,a", idxhalf_reg(ih));
        cache_a(vreg_id);
        return;
    }
    /* Byte home: keep the value in the home register, elide the slot store.
       - C/B (slotless): rides the register for the whole function.
       - E/D (slot-backed): mark DIRTY — spilled to the slot before a
         DE-clobbering op or at a BB end (byte_home_flush). */
    PhysReg bh = byte_home_phys(f, vreg_id);
    if (bh != IR_PR_NONE) {
        emit(out, "ld\t%s,a", byte_home_reg(bh));
        /* Writing E or D makes whatever the pair belief names stale. */
        if (byte_home_is_de_lane(vreg_id)) invalidate_de_cache();
        byte_home_bc_written(bh);
        byte_home_note(vreg_id);
        if (byte_home_slotbacked(bh)) L.cur_de_byte_home_dirty = 1;
        cache_a(vreg_id);   /* A still holds the value — next read elides */
        return;
    }
    /* No real slot (NO_SLOT byte, slot_off == -1): the value in A must survive
       whatever clobbers A before its use (e.g. a store whose address load uses
       `ld a,(hl+)`). Park it with `push af` — a real, interrupt-safe stack slot —
       NOT the old `ld (ix-(frame+1)),a` / sp-1 write below sp. load_byte_to_a's
       AF-park path pops it. cur_sp_adjust holds +2 so sp-relative slot reads in
       between stay correct (fp ix-relative reads are unaffected). LIFO-nested. */
    if (slot_off(f, vreg_id) < 0 && L.af_park_depth < 4) {
        emit_sp(out, 2, "push\taf");
        L.af_park_vreg[L.af_park_depth]  = vreg_id;
        L.af_park_spadj[L.af_park_depth] = L.cur_sp_adjust;
        L.af_park_depth++;
        L.rs.a = -1;   /* value now lives at TOS; readers must go through the pop */
        return;
    }
    /* A still physically holds the stored byte after any of the slot-store paths
       below (none clobbers A). Advertise it so an immediately-following
       load_byte_to_a(v) elides the reload AT SOURCE — the byte analog of inc1
       (what copt #269/#R2 recover post-hoc). Slot-backed here ⇒ recoverable, and
       the default-on A-invalidator drops rs.a if a later op value-changes A, so
       the belief can't go stale. Not for a VOLATILE (it must reload). */
    int a_stays = !(f->vregs[vreg_id].flags & IR_VREG_VOLATILE);
    /* [ss-byte] Lazy spill: no later use reads this slot. Every path below
       leaves the value in A (cached when a_stays); the last one first
       resolves a pending word spill, which a dropped store does as well. */
    ss_note_store(f, vreg_id);
    if (ss_store_dead_here()) {
        if (!(fp_active(f) && fp_offset_fits(slot_ix_off(f, vreg_id)))
            && L.cur_hl_addr_off < 0)
            pending_spill_resolve();
        if (a_stays) cache_a(vreg_id);
        return;
    }
    if (fp_active(f)) {
        int ix_off = slot_ix_off(f, vreg_id);
        if (fp_offset_fits(ix_off)) {
            emit(out, "ld\t(%s%+d),a%s", frame_reg(), ix_off,
                 vol_stamp(f, vreg_id));
            if (a_stays) cache_a(vreg_id);
            return;
        }
    }
    /* Address cache live ⇒ no pending spill (a cached address implies
       rs.hl==-1), and inc/dec hl all preserve A — so store A directly via
       emit_byte_slot_addr, no E-stash. The address survives sp moves (absolute
       slot address is fixed), so no spadj match required. */
    if (L.cur_hl_addr_off >= 0) {
        emit_byte_slot_addr(out, f, vreg_id);
        emit(out, "ld\t(hl),a%s", vol_stamp(f, vreg_id));
        if (a_stays) cache_a(vreg_id);
        return;
    }
    /* No address cache: flush any pending spill (while HL still holds it),
       then materialize the slot address. `ld hl,off; add hl,sp` and the
       flush both leave A untouched, so store A directly — no E-stash. */
    pending_spill_resolve();
    int off = slot_sp_off(f, vreg_id);
    emit(out, "ld\thl,%d", off);
    emit(out, "add\thl,sp");
    emit(out, "ld\t(hl),a%s", vol_stamp(f, vreg_id));
    /* HL clobbered with the slot address — drop stale cache claims (a
       caller may have cached the deref base in HL), then advertise HL as
       this slot's address for the next same-slot access. DE is untouched:
       a value held only there (its slot elided) must stay claimed. */
    invalidate_hl_keep_de();
    cache_hl_slot_addr(f, vreg_id);
    if (a_stays) cache_a(vreg_id);
}

/* Load 4-byte (long) value from a vreg's frame slot into DEHL.
   DE = high half, HL = low half. Slot layout little-endian:
   slot+0..1 = low, slot+2..3 = high. Clobbers BC (low-half scratch).
   `sp_adj` compensates for caller pushes since the slot offset was last
   canonical. Pass 0 if sp is at its frame-entry position. */

/* Partial load of a width-4 source for long IR_SHR with byte_shift ≥ 1.
   Reads only the source bytes that survive the shift directly into
   their final target positions (no separate byte-shuffle step needed),
   plus zeros the wiped-off high bytes. Skips the un-needed low bytes
   entirely. After this, DEHL holds the shifted-by-(byte_shift*8) value
   of the source, ready for the bit_shift remainder loop.

   byte_shift=1: target L=byte1 H=byte2 E=byte3 D=0
   byte_shift=2: target L=byte2 H=byte3 E=0 D=0
   byte_shift=3: target L=byte3 H=0 E=0 D=0 */
static void partial_load_long_shr(FILE *out, const Func *f, int v,
                                   int byte_shift)
{
    if (fp_active(f)) {
        int ix = slot_ix_off(f, v);
        switch (byte_shift) {
        case 1:
            if (fp_offset_fits(ix + 1) && fp_offset_fits(ix + 3)) {
                emit(out, "ld\tl,(%s%+d)", frame_reg(), ix + 1);
                emit(out, "ld\th,(%s%+d)", frame_reg(), ix + 2);
                emit(out, "ld\te,(%s%+d)", frame_reg(), ix + 3);
                emit(out, "ld\td,0");
                return;
            }
            break;
        case 2:
            if (fp_offset_fits(ix + 2) && fp_offset_fits(ix + 3)) {
                emit(out, "ld\tl,(%s%+d)", frame_reg(), ix + 2);
                emit(out, "ld\th,(%s%+d)", frame_reg(), ix + 3);
                emit(out, "ld\te,0");
                emit(out, "ld\td,e");
                return;
            }
            break;
        case 3:
            if (fp_offset_fits(ix + 3)) {
                emit(out, "ld\tl,(%s%+d)", frame_reg(), ix + 3);
                emit(out, "ld\th,0");
                emit(out, "ld\te,h");
                emit(out, "ld\td,e");
                return;
            }
            break;
        }
        /* FP-offset out of range — fall through to sp-rel. */
    }
    int off = slot_sp_off(f, v);
    switch (byte_shift) {
    case 1:
        /* Reads 3 bytes (1, 2, 3) into target L, H, E. We can't write
           H mid-sequence because the running address lives in HL and
           is still being incremented — clobbering H breaks subsequent
           `inc hl; ld _,(hl)` steps. Stage through BC, then transfer. */
        emit(out, "ld\thl,%d", off + 1);
        emit(out, "add\thl,sp");
        emit(out, "ld\tc,(hl)");        /* C = byte 1 */
        emit(out, "inc\thl");
        emit(out, "ld\tb,(hl)");        /* B = byte 2 */
        emit(out, "inc\thl");
        emit(out, "ld\te,(hl)");        /* E = byte 3 */
        emit(out, "ld\thl,bc");         /* HL = (byte 2, byte 1) */
        emit(out, "ld\td,0");
        return;
    case 2:
        emit(out, "ld\thl,%d", off + 2);
        emit(out, "add\thl,sp");
        emit(out, "ld\ta,(hl+)");        /* A = byte 2 */
        emit(out, "ld\th,(hl)");        /* H = byte 3 */
        emit(out, "ld\tl,a");           /* L = byte 2 */
        emit(out, "ld\te,0");
        emit(out, "ld\td,e");
        return;
    case 3:
        emit(out, "ld\thl,%d", off + 3);
        emit(out, "add\thl,sp");
        emit(out, "ld\tl,(hl)");        /* L = byte 3 */
        emit(out, "ld\th,0");
        emit(out, "ld\te,h");
        emit(out, "ld\td,e");
        return;
    }
}

/* [shr-narrow] Narrow a width-4 constant shift to the bytes a
   following CONV_TRUNC keeps. Evidence, and the exhaustive validation sweep it needed:
   adr/0053. */

/* [IR_SHRNARROW] The whole-byte part of a long shift right whose value is already
   in DEHL, when only the low `W` bytes of the result are read (the CONV_TRUNC that
   follows): move just the source bytes those come from, byte_shift up to
   (count + 8W - 1)/8, down to L, H, ... and leave the bytes above as they are; a
   kept byte beyond the top of the source is cleared.
   With `zero_above` the byte above them is cleared too, for a following bit
   shift that runs over all four bytes. Returns how many bytes now hold data, or 0 when the trim does not apply and the
   caller does the full four-byte move. `shr-narrow-dehl` turns it off. */
static int shr_trunc_dehl_moves(FILE *out, int count, int zero_above)
{
    int W = L.la.cur_shr_trunc_bytes;
    int byte_shift = count / 8;
    if (W <= 0 || W >= 4 || byte_shift < 1 || opt_disabled("shr-narrow-dehl")) return 0;
    int hi = (count + 8 * W - 1) / 8;
    if (hi > 3) hi = 3;
    int want = hi - byte_shift + 1;
    if (want < 1 || want > 4 - byte_shift) return 0;
    static const char *const r[4] = { "l", "h", "e", "d" };
    if (byte_shift == 2 && want == 2)
        emit(out, IS_GBZ80() ? "ld\thl,de" : "ex\tde,hl");
    else
        for (int i = 0; i < want; i++)
            emit(out, "ld\t%s,%s", r[i], r[i + byte_shift]);
    /* A kept byte past the top of the source (`(unsigned)(p >> 24)`) is zero. */
    for (int i = want; i < W; i++)
        emit(out, "ld\t%s,0", r[i]);
    int n = want > W ? want : W;
    /* A bit shift over all of DEHL (the 8080 helper) pulls the byte above down
       into the kept ones, so that byte has to be zero; the ones above it only
       reach bytes the truncation drops. */
    if (zero_above && n < 4)
        emit(out, "ld\t%s,0", r[n]);
    return n;
}

/* Uses of v across the whole function — the single-use test [IR_SHRNARROW]
   needs, because a second reader can be served from the DEHL cache rather than
   from the slot, so an in-BB or dead-store test would not be enough. */
static int vreg_use_count_fn(const Func *f, int v)
{
    int n = 0;
    for (int b = 0; b < f->n_bbs; b++)
        for (int j = 0; j < f->bbs[b].n_ops; j++) {
            int u[16];
            int nu = ir_op_uses(&f->bbs[b].ops[j], u, 16);
            for (int k = 0; k < nu; k++) if (u[k] == v) n++;
        }
    return n;
}

/* [IR_SHRNARROW] Load source bytes 0..hi of a width-4 slot into DEHL (L=byte0,
   H=byte1, E=byte2) and zero the rest. The high-end counterpart to
   partial_load_long_shr, which trims only the LOW bytes a shift discards; this
   trims BOTH ends — the low bytes the shift drops and the high bytes the
   truncation drops — loading source bytes [lo..hi] into L,H,E from the bottom.

   Returns 1 if it emitted the load, 0 if the caller must fall back (an fp
   offset out of displacement range). */
static int partial_load_long_window(FILE *out, const Func *f, int v,
                                    int lo, int hi)
{
    int n = hi - lo + 1;
    if (lo < 0 || hi > 3 || n < 1 || n > 3) return 0;
    if (fp_active(f)) {
        int ix = slot_ix_off(f, v) + lo;
        if (!fp_offset_fits(ix) || !fp_offset_fits(ix + n - 1)) return 0;
        /* `ld hl,(ix+d)` is native and SHORT on ez80/rabbit/kc160, and is
           synthesised into the same two byte loads on plain z80, so prefer it
           over hand-rolled halves — hand-rolling cost rabbit and kc160 bytes. */
        if (n >= 2) emit(out, "ld\thl,(%s%+d)", frame_reg(), ix + 0);
        else      { emit(out, "ld\tl,(%s%+d)", frame_reg(), ix + 0);
                    emit(out, "ld\th,0"); }
        if (n >= 3) emit(out, "ld\te,(%s%+d)", frame_reg(), ix + 2);
        else        emit(out, "ld\te,0");
        emit(out, "ld\td,0");
        return 1;
    }
    int off = slot_off(f, v) + L.cur_sp_adjust + lo;
    /* Rabbit/kc160 read a word off sp natively in ONE two-byte op, so the
       generic add-hl-sp byte walk below is a REGRESSION there — it cost
       +13 B a cell on r2ka/r4k/r6k and +9 on kc160 before this path existed. */
    if (n == 2 && off >= 0 && off <= sp_rel_max(f)) {
        emit(out, "ld\thl,(sp+%d)", off);
        emit(out, "ld\te,0");
        emit(out, "ld\td,e");
        return 1;
    }
    /* A 3-byte window has no native form, and on a target that reads a WORD
       off sp in one op the BC-staging walk below costs more than trimming the
       fourth byte saves (+7 B a cell on rabbit, +1 on kc160). Decline. */
    if (n == 3 && sp_rel_max(f) >= 0) return 0;
    switch (n) {
    case 1:
        emit(out, "ld\thl,%d", off);
        emit(out, "add\thl,sp");
        emit(out, "ld\tl,(hl)");
        emit(out, "ld\th,0");
        emit(out, "ld\te,h");
        emit(out, "ld\td,h");
        return 1;
    case 2:
        emit(out, "ld\thl,%d", off);
        emit(out, "add\thl,sp");
        emit(out, "ld\ta,(hl+)");
        emit(out, "ld\th,(hl)");
        emit(out, "ld\tl,a");
        emit(out, "ld\te,0");
        emit(out, "ld\td,e");
        return 1;
    case 3:
        /* HL carries the running address, so H cannot be written mid-walk —
           stage through BC exactly as the byte_shift==1 case does. */
        emit(out, "ld\thl,%d", off);
        emit(out, "add\thl,sp");
        emit(out, "ld\tc,(hl)");
        emit(out, "inc\thl");
        emit(out, "ld\tb,(hl)");
        emit(out, "inc\thl");
        emit(out, "ld\te,(hl)");
        emit(out, "ld\thl,bc");
        emit(out, "ld\td,0");
        return 1;
    }
    return 0;
}

/* Mirror of partial_load_long_shr for SHL: byte_shift ≥ 1 means the
   high bytes of the source are discarded.

   byte_shift=1: target D=byte2 E=byte1 H=byte0 L=0
   byte_shift=2: target D=byte1 E=byte0 H=0 L=0
   byte_shift=3: target D=byte0 E=0 H=0 L=0 */
static void partial_load_long_shl(FILE *out, const Func *f, int v,
                                   int byte_shift)
{
    if (fp_active(f)) {
        int ix = slot_ix_off(f, v);
        switch (byte_shift) {
        case 1:
            if (fp_offset_fits(ix) && fp_offset_fits(ix + 2)) {
                emit(out, "ld\th,(%s%+d)", frame_reg(), ix + 0);
                emit(out, "ld\te,(%s%+d)", frame_reg(), ix + 1);
                emit(out, "ld\td,(%s%+d)", frame_reg(), ix + 2);
                emit(out, "ld\tl,0");
                return;
            }
            break;
        case 2:
            if (fp_offset_fits(ix) && fp_offset_fits(ix + 1)) {
                emit(out, "ld\te,(%s%+d)", frame_reg(), ix + 0);
                emit(out, "ld\td,(%s%+d)", frame_reg(), ix + 1);
                emit(out, "ld\th,0");
                emit(out, "ld\tl,h");
                return;
            }
            break;
        case 3:
            if (fp_offset_fits(ix)) {
                emit(out, "ld\td,(%s%+d)", frame_reg(), ix + 0);
                emit(out, "ld\te,0");
                emit(out, "ld\th,e");
                emit(out, "ld\tl,h");
                return;
            }
            break;
        }
    }
    int off = slot_sp_off(f, v);
    switch (byte_shift) {
    case 1:
        emit(out, "ld\thl,%d", off);
        emit(out, "add\thl,sp");
        emit(out, "ld\ta,(hl+)");        /* A = byte 0 */
        emit(out, "ld\te,(hl)");        /* E = byte 1 */
        emit(out, "inc\thl");
        emit(out, "ld\td,(hl)");        /* D = byte 2 */
        emit(out, "ld\th,a");           /* H = byte 0 */
        emit(out, "ld\tl,0");
        return;
    case 2:
        emit(out, "ld\thl,%d", off);
        emit(out, "add\thl,sp");
        emit(out, "ld\te,(hl)");        /* E = byte 0 */
        emit(out, "inc\thl");
        emit(out, "ld\td,(hl)");        /* D = byte 1 */
        emit(out, "ld\th,0");
        emit(out, "ld\tl,h");
        return;
    case 3:
        emit(out, "ld\thl,%d", off);
        emit(out, "add\thl,sp");
        emit(out, "ld\td,(hl)");        /* D = byte 0 */
        emit(out, "ld\te,0");
        emit(out, "ld\th,e");
        emit(out, "ld\tl,h");
        return;
    }
}


/* Publish the DEHL cache after a long load that left the high half in DE and
   the low half in HL. The cache invariant is "BC = low half when rs.dehl is
   set", so normally stash BC=HL and claim dehl=vreg_id: a later load_to_dehl
   hit recovers HL via `ld hl,bc`. When the caller signalled no_bc (a
   byte-direct unary chain — IR_NOT/IR_NEG — that walks H/L/E/D through A and
   never reads BC), skip the stash AND don't publish the BC-implying claim, or
   that later `ld hl,bc` would read stale BC. */
static void emit_gb_long_load(FILE *out, const char *sym, int off);
static void publish_dehl_from_hl(FILE *out, int vreg_id, int no_bc)
{
    if (!no_bc)
        emit(out, "ld\tbc,hl");
    hl_about_to_change(vreg_id);
    L.rs.de = -1;                      /* DE took the high half */
    if (no_bc) L.rs.dehl = -1;
    else {
        cache_dehl(vreg_id);
        L.rs.dehl_stale = 0;       /* a slot/global load leaves the slot coherent */
    }
}

/* --opt-code-size reads and writes a four-byte frame slot through l_80cc_load32
   and l_80cc_store32 (libsrc/l/sccz80/9-common/i32), one call each where the
   inline address setup and byte walk is eleven bytes. It costs the call's cycles,
   which is what the mode trades for size; --opt-disable=size-slot-long keeps the
   inline form. Only the generic sp-relative paths use it: an IX frame, the
   top-of-stack pop/push, and the Rabbit, kc160 and 8085 native forms are shorter
   than the call already. */
static int size_slot_long_ok(void)
{
    return c_opt_code_size && !opt_disabled("size-slot-long");
}

static void load_to_dehl_adj(FILE *out, const Func *f, int vreg_id, int sp_adj)
{
    int no_hl = L.la.cur_load_to_dehl_no_hl;
    L.la.cur_load_to_dehl_no_hl = 0;
    /* Capture + reset the no-BC-stash request up front: every early return
       below must consume it, else it leaks into the NEXT load_to_dehl and
       wrongly suppresses that load's BC stash. */
    int no_bc = L.la.cur_load_to_dehl_no_bc;
    L.la.cur_load_to_dehl_no_bc = 0;
    /* The long-load emits below all clobber HL. Flush a pending width-2
       spill first. The no-emit returns are safe: the no_hl cache-hit means
       the caller overwrites HL itself, and the rs.hl==vreg_id hit can't
       coincide with a width-2 pending (different widths). */
    pending_spill_resolve();
    const Op *wm4 = (f->vregs[vreg_id].width == 4 && !dehl_has(vreg_id))
                  ? wide_mem_of(f, vreg_id) : NULL;
    if (wm4) {                                  /* [wide-mem] read the global here */
        const char *sn = ir_sym_name(wm4->mem.sym);
        int off = wm4->mem.offset;
        if (IS_GBZ80()) {
            emit_gb_long_load(out, sn, off);
        } else if (IS_808x()) {
            /* no absolute `ld de,(nn)`: high half into HL, to DE, then the low */
            if (off) emit(out, "ld\thl,(_%s+%d)", sn, off + 2);
            else     emit(out, "ld\thl,(_%s+2)", sn);
            emit_ex_de_hl(out);
            if (off) emit(out, "ld\thl,(_%s+%d)", sn, off);
            else     emit(out, "ld\thl,(_%s)", sn);
        } else {
            if (off) emit(out, "ld\thl,(_%s+%d)", sn, off);
            else     emit(out, "ld\thl,(_%s)", sn);
            emit(out, "ld\tde,(_%s+%d)", sn, off + 2);
        }
        invalidate_de_cache();
        invalidate_a_cache();
        publish_dehl_from_hl(out, vreg_id, no_bc);
        return;
    }
    if (dehl_has(vreg_id)) {
        /* Cache hit: DE has high half, BC has low half. Recover HL with
           `ld hl,bc` (~12 T-states) vs ~120 for a full slot read. Skip the
           recovery when no_hl is set (caller overwrites HL) OR when
           rs.hl == vreg_id (HL already holds the low half from a prior
           cache_dehl_no_spill). */
        /* Lazy-spill pass 1: a genuine register serve, NOT a slot reload — the
           value is in DE:BC (the cache invariant, invalidated at every BB
           boundary so this is precise within the BB). Recording it lets a
           preceding width-4 spill store be proven dead. */
        ss_note_cache_read(f, vreg_id);
        if (!no_hl && L.rs.hl != vreg_id) {
            emit(out, "ld\thl,bc");
        }
        if (!no_hl) hl_about_to_change(vreg_id);
        return;
    }
    /* Narrower-than-long vreg read AS a long: load it at its OWN width and
       sign-extend into DEHL — the C integer widening (char/int → long) — rather
       than reading `width` valid bytes plus (4-width) garbage bytes past its
       (narrower) slot. This makes a kind/width-split vreg (kind LONG but width 2,
       e.g. a long-typed `x+r` whose int operands leave it width-2) read back
       correctly wherever it is later used as a long, instead of pulling a
       neighbouring slot's bytes in as the high half. */
    if (f->vregs[vreg_id].width == 4 && vreg_is_remat(f, vreg_id)
        && g_hc.remat_def[vreg_id]->kind == IR_LD_IMM) {
        uint32_t k = (uint32_t)g_hc.remat_def[vreg_id]->imm;   /* [remat-imm32] */
        emit(out, "ld\thl,%u", (unsigned)(k & 0xffff));
        emit(out, "ld\tde,%u", (unsigned)((k >> 16) & 0xffff));
        invalidate_de_cache();
        publish_dehl_from_hl(out, vreg_id, no_bc);
        return;
    }
    if (f->vregs[vreg_id].width == 2) {
        int save = L.cur_sp_adjust;
        L.cur_sp_adjust += sp_adj;              /* sp-rel slot at sp+sp_adj (fp: ignored) */
        load_to_hl(out, f, vreg_id);            /* HL = the 2 valid bytes */
        L.cur_sp_adjust = save;
        emit(out, "push\taf");                  /* preserve caller's A/flags */
        emit(out, "ld\ta,h");
        emit(out, "rlca");
        emit(out, "sbc\ta,a");                  /* A = 0x00 / 0xFF (sign of HL) */
        emit(out, "ld\te,a");
        emit(out, "ld\td,a");                   /* DE = sign extension */
        emit(out, "pop\taf");
        publish_dehl_from_hl(out, vreg_id, no_bc);
        return;
    }
    if (f->vregs[vreg_id].width == 1) {
        int save = L.cur_sp_adjust;
        L.cur_sp_adjust += sp_adj;
        load_byte_to_a(out, f, vreg_id);        /* A = the byte */
        L.cur_sp_adjust = save;
        emit(out, "ld\tl,a");
        emit(out, "rlca");
        emit(out, "sbc\ta,a");
        emit(out, "ld\th,a");
        emit(out, "ld\te,a");
        emit(out, "ld\td,a");                   /* DEHL = sign-extended byte */
        invalidate_a_cache();
        publish_dehl_from_hl(out, vreg_id, no_bc);
        return;
    }
    /* FP-relative long load. sp_adj is irrelevant for the IX-addressed
       path below, but NOT for the TOS pop/push trick (sp-relative): with
       sp_adj>0 the slot is at sp+sp_adj, so the trick would pop the
       just-pushed value — fall through to IX addressing there. */
    if (fp_active(f)) {
        /* Deepest slot at TOS: pop hl;pop de beats the synthetic long
           ld (4x ld r,(ix+d) = 12B/76t vs 6B/50t). By-coincidence only. */
        if (sp_adj == 0 && fp_tos_slot(f, vreg_id)) {
            ss_note_reload(f, vreg_id);
            emit_pop_hl(out);           /* HL = low half (bytes 0-1) */
            emit(out, "pop\tde");           /* DE = high half (bytes 2-3) */
            emit(out, "push\tde");
            emit(out, "push\thl");
            publish_dehl_from_hl(out, vreg_id, no_bc);
            return;
        }
        int ix_off = slot_ix_off(f, vreg_id);
        if (fp_offset_fits(ix_off) && fp_offset_fits(ix_off + 3)) {
            ss_note_reload(f, vreg_id);   /* defensive: width-2 never here */
            emit(out, "ld\thl,(%s%+d)", frame_reg(), ix_off);
            emit(out, "ld\tde,(%s%+d)", frame_reg(), ix_off + 2);
            /* Set BC=HL (low) so the DEHL cache invariant (BC = low half
               when rs.dehl is set) holds, then publish. publish_dehl_from_hl
               skips the stash when the caller won't read BC. */
            publish_dehl_from_hl(out, vreg_id, no_bc);
            return;
        }
    }
    ss_note_reload(f, vreg_id);       /* defensive: width-2 never here */
    require_slot(f, vreg_id);
    int off = slot_off(f, vreg_id) + sp_adj + L.cur_sp_adjust;
    /* Top-of-stack long load: a slot at sp+0 read whole with `pop hl;
       pop de` (HL=low, DE=high), the two pushes put it back — no address
       compute, no 4-byte walk. sp-mode + tos_pushpop_ok only. */
    if (off == 0 && !fp_active(f) && tos_pushpop_noex_ok(f)) {
        emit_pop_hl(out);           /* HL = low half (bytes 0-1) */
        emit(out, "pop\tde");           /* DE = high half (bytes 2-3) */
        if (g_dehl_tos_nopush) {
            /* The caller rewrites this slot in place and pushes the result back itself. */
            g_dehl_tos_nopush = 0;
            g_dehl_tos_popped = 1;
            invalidate_hl_cache();
            return;
        }
        emit(out, "push\tde");
        emit(out, "push\thl");
        publish_dehl_from_hl(out, vreg_id, no_bc);
        return;
    }
    /* Rabbit/kc160 native sp-relative long load. DE=high half (native
       ld de,(sp+d) on kc160; ld hl,(sp+N+2)+ex de,hl on Rabbit), HL+BC
       =low half (BC keeps the dehl-cache invariant). Both halves in
       range (off+2). */
    if (off >= 0 && off + 2 <= sp_rel_max(f)) {
        if (IS_KC160()) {
            emit(out, "ld\tde,(sp+%d)", off + 2);
        } else {
            emit(out, "ld\thl,(sp+%d)", off + 2);
            emit_ex_de_hl(out);
        }
        emit(out, "ld\thl,(sp+%d)", off);
        emit(out, "ld\tbc,hl");
        /* HL now holds the low half — advertise it so rs.hl is honest
           (else a stale tenant leaks into bb_hl_out and a merge carry
           trusts HL holding the wrong vreg). */
        hl_about_to_change(vreg_id);
        L.rs.de = -1;                  /* DE took the high half */
        cache_dehl(vreg_id);
        L.rs.dehl_stale = 0;
        return;
    }
    /* 8085 sp-relative long load: LDSI + LHLX per half, the extended-op
       analogue of the Rabbit/kc160 path above. Read the LOW half first so it
       can go straight to BC (the DEHL cache invariant) while DE is still free
       to address the high half — 52c/9B against the byte walk's 66c/11B, and
       60c/11B against 74c/13B when HL has to end up holding the low half.
       A is untouched either way. LDSI's offset is an unsigned byte. */
    if (IS_8085() && !size_slot_long_ok() && off >= 0 && off + 2 <= 255) {
        emit(out, "ld\tde,sp+%d", off);
        emit(out, "ld\thl,(de)");    /* HL = low half */
        emit(out, "ld\tbc,hl");      /* BC = low half (cache invariant) */
        emit(out, "ld\tde,sp+%d", off + 2);
        emit(out, "ld\thl,(de)");    /* HL = high half */
        emit_ex_de_hl(out);      /* DE = high half, HL = the address */
        if (!no_hl)
            emit(out, "ld\thl,bc");  /* HL = low half */
        hl_about_to_change(no_hl ? -1 : vreg_id);
        cache_dehl(vreg_id);
        L.rs.dehl_stale = 0;
        return;
    }
    if (size_slot_long_ok()) {
        /* --opt-code-size: `ld hl,N; call l_80cc_load32` is 6 bytes against 11
           for the address setup and byte walk below. The routine adds SP itself,
           so N counts the return address the call pushes. DE = high, HL = BC =
           low, exactly where the inline sequence leaves them. */
        emit(out, "ld\thl,%d", off + 2);
        emit(out, "call\tl_80cc_load32");
    } else {
    emit(out, "ld\thl,%d", off);
    emit(out, "add\thl,sp");
    load_byte_adv(out, "c", 0);     /* C = byte 0 */
    load_byte_adv(out, "b", 0);     /* B = byte 1 — BC = low half */
    load_byte_adv(out, "e", 0);     /* E = byte 2 */
    load_byte_adv(out, "d", 1);     /* D = byte 3 — DE = high half */
    if (!no_hl) {
        emit(out, "ld\thl,bc");     /* HL = BC = low half */
    }
    }
    /* Keep rs.hl honest: HL holds the low half (!no_hl) or junk (no_hl).
       Else a stale tenant feeds bb_hl_out and makes an if/else (or ||/&&)
       merge carry trust HL holding a vreg it didn't — e.g. `return
       (long_v)` returning 0 on the short-circuit edge (sp-mode). */
    hl_about_to_change(no_hl ? -1 : vreg_id);
    cache_dehl(vreg_id);
    L.rs.dehl_stale = 0;
}

static void load_to_dehl(FILE *out, const Func *f, int vreg_id)
{
    load_to_dehl_adj(out, f, vreg_id, 0);
}

/* Store 4-byte (long) value DEHL to a vreg's frame slot. Leaves the
   value in DEHL after the store; high half stays in DE. Clobbers BC. */
/* One-shot flag: when set, load_to_dehl_adj skips the trailing HL restore
   from BC. Callers set this when the next instruction overwrites HL (e.g.
   `pop hl`). After: BC = low half, DE = high half, HL = junk. */

static void store_dehl(FILE *out, const Func *f, int vreg_id)
{
    /* A fused byte chain hands us BC=low / DE=high with HL holding junk, where
       every other producer hands us DE=high / HL=low. Consume that signal once
       here; each path below either does not need HL (skip its `ld bc,hl`) or
       restores it first. */
    int bc_low = L.la.cur_dehl_bc_is_low;
    L.la.cur_dehl_bc_is_low = 0;
    /* FP-relative long store. Preserves HL+DE entirely — no BC stash
       needed. PR_BC vregs survive across long stores when FP is on. */
    if (fp_active(f)) {
        if (bc_low) emit_bc_to_hl(out);     /* fp paths store from HL */
        /* Deepest slot at TOS: discard the word (pop bc x2) and re-push
           DEHL — beats the synthetic long store. HL+DE kept, BC=low
           (contract). By-coincidence only. */
        if (fp_tos_slot(f, vreg_id)) {
            emit(out, "pop\tbc");
            emit(out, "pop\tbc");
            emit(out, "push\tde");
            emit(out, "push\thl");
            emit(out, "ld\tbc,hl");
            return;
        }
        int ix_off = slot_ix_off(f, vreg_id);
        if (fp_offset_fits(ix_off) && fp_offset_fits(ix_off + 3)) {
            emit(out, "ld\t(%s%+d),hl", frame_reg(), ix_off);
            /* Rabbit has a native `ld (ix+d),hl` (2 bytes) but NOT the DE form,
               which z80asm synthesises as two `ld (ix+d),r` = 6 bytes. Swapping
               the halves around the store costs 4 (ex + native + ex) and is
               faster too. ez80/kc160 have both natively at 3 bytes, so they take
               the direct form; plain z80 synthesises either way. */
            if (IS_RABBIT()) {
                emit_ex_de_hl(out);
                emit(out, "ld\t(%s%+d),hl", frame_reg(), ix_off + 2);
                emit_ex_de_hl(out);
            } else {
                emit(out, "ld\t(%s%+d),de", frame_reg(), ix_off + 2);
            }
            /* DEHL cache contract: BC = low half so a later load_to_dehl_adj
               cache hit recovers HL via `ld hl,bc`. Dead when the next op
               clobbers BC first — store_dehl_cached then drops the claim. */
            if (!L.la.cur_store_dehl_bc_dead && !L.la.cur_store_dehl_stash_dead)
                emit(out, "ld\tbc,hl");
            return;
        }
    }
    int off = slot_sp_off(f, vreg_id);
    /* Top-of-stack long store: overwrite the sp+0 slot in place — discard
       its 4 bytes (`pop bc; pop bc`, BC clobbered by contract) and re-push
       DEHL. No address compute, no 4-byte walk, and HL stays valid (low
       half) afterwards. sp-mode + tos_pushpop_ok only. */
    if (off == 0 && !fp_active(f) && tos_pushpop_noex_ok(f)) {
        /* This path discards the old slot contents THROUGH BC and pushes the low
           half from HL, so a fused byte chain's BC=low / junk-HL form has to be
           put back first. Two bytes, and measured to fire once in the whole bench
           corpus (crcbench) — a special-cased discard here (`pop af` twice, or
           `add sp,4` on gbz80/Rabbit) would be a hand-derived branch on a path
           that essentially never runs, which is how the pop-clobbers-BC bug got
           in in the first place. */
        if (bc_low) emit_bc_to_hl(out);
        emit(out, "pop\tbc");           /* drop old low half */
        emit(out, "pop\tbc");           /* drop old high half */
        emit(out, "push\tde");          /* write high half (bytes 2-3) */
        emit(out, "push\thl");          /* write low half (bytes 0-1) */
        emit(out, "ld\tbc,hl");         /* BC = low half (contract) */
        return;
    }
    /* Rabbit/kc160 native sp-relative long store: low half from HL, high
       half from DE (native ld (sp+d),de on kc160; ex-de-hl on Rabbit).
       Ends DE=high, BC=low (the contract). */
    if (off >= 0 && off + 2 <= sp_rel_max(f)) {
        if (bc_low) emit_bc_to_hl(out);     /* this path stores the low half from HL */
        emit(out, "ld\t(sp+%d),hl", off);
        if (!bc_low) emit(out, "ld\tbc,hl");
        if (IS_KC160()) {
            emit(out, "ld\t(sp+%d),de", off + 2);
        } else {
            emit_ex_de_hl(out);
            emit(out, "ld\t(sp+%d),hl", off + 2);
            emit_ex_de_hl(out);
        }
        return;
    }
    /* 8085 sp-relative long store: SHLX the HIGH half, byte-walk the low one
       DOWNWARDS. Only the high half can go through SHLX — the exit contract is
       DE = high half, and SHLX wants the address in DE, so a second `ld (de),hl`
       would leave DE holding an address instead of the value. Storing the high
       half first and swapping back recovers DE (`ex de,hl` after the store puts
       the value back), and the low half's two bytes go out through HL, which
       reads B and C without disturbing DE. 62c/11B against 74c/13B.
       A is untouched. LDSI's offset is an unsigned byte. */
    if (IS_8085() && !size_slot_long_ok() && off >= 0 && off + 2 <= 255) {
        if (!bc_low) emit(out, "ld\tbc,hl");   /* BC = low half (contract) */
        emit_ex_de_hl(out);          /* HL = high half */
        emit(out, "ld\tde,sp+%d", off + 2);
        emit(out, "ld\t(de),hl");        /* slot+2..3 = high half */
        emit_ex_de_hl(out);          /* DE = high half again (contract) */
        emit(out, "dec\thl");            /* HL = &slot+1 */
        emit(out, "ld\t(hl),b");         /* slot+1 = low half, high byte */
        emit(out, "dec\thl");            /* HL = &slot+0 */
        emit(out, "ld\t(hl),c");         /* slot+0 = low half, low byte */
        return;
    }
    /* Stash low half (HL) into BC so HL is free for slot addressing (BC is
       clobbered by contract). 8 T-states for ld bc,hl vs 21 for the
       push hl ... pop bc round trip. Already done when a fused byte chain left
       the low half in BC. */
    if (!bc_low) emit(out, "ld\tbc,hl");   /* BC = low (B=hi byte, C=lo byte) */
    if (size_slot_long_ok()) {
        /* --opt-code-size: 6 bytes against 11 (the byte walk below). BC = low and
           DE = high are already where the routine wants them; it leaves both. */
        emit(out, "ld\thl,%d", off + 2);
        emit(out, "call\tl_80cc_store32");
        return;
    }
    emit(out, "ld\thl,%d", off);
    emit(out, "add\thl,sp");         /* HL = &slot+0 */
    if (IS_EZ80() && !opt_disabled("ez80-word-st")) {
        emit(out, "ld\t(hl),bc");        /* slot+0..1 = low half */
        emit(out, "inc\thl");
        emit(out, "inc\thl");
        emit(out, "ld\t(hl),de");        /* slot+2..3 = high half */
        return;
    }
    store_byte_adv(out, "c", 0);
    store_byte_adv(out, "b", 0);
    store_byte_adv(out, "e", 0);
    store_byte_adv(out, "d", 1);
    /* HL now points one past slot+3 — junk. store_dehl leaves HL invalid;
       callers needing HL=low must reload via ld l,c; ld h,b. */
}

/* store_dehl + cache wire-up for long-result op sites. After store_dehl:
   HL junk, DE=high, BC=low. Invalidate HL/DE/DEHL then re-cache DEHL=vreg
   so a follow-on load_to_dehl(vreg) recovers via `ld l,c; ld h,b`. */
static void cache_dehl_no_spill(FILE *out, int vreg_id);

static void store_dehl_cached(FILE *out, const Func *f, int vreg_id)
{
    /* Lazy-spill: skip a provably-dead width-4 slot store (its slot is
       overwritten / unread before any reload within the BB — a cross-BB reader
       would have reloaded, keeping it live). The value stays in DE:HL; establish
       the BC=low half of the DEHL cache invariant (a cheap `ld bc,hl` vs the
       ~11-instruction slot walk) so same-BB cache-served readers recover via
       `ld hl,bc`. Mirrors spill_and_swap_unless_dead for width-2. */
    ss_note_store(f, vreg_id);
    if (!L.la.cur_store_dehl_bc_dead && ss_store_dead_here()) {
        /* This IS the no-spill case, so publish it the same way
           cache_dehl_no_spill does rather than hand-rolling a weaker version.
           Both arrive with DE=high and HL=low and write no slot; the only
           difference was that this branch then threw the HL knowledge away
           (invalidate_hl_cache), which forces every later read through
           `ld hl,bc` and therefore makes the `ld bc,hl` stash look mandatory.
           Advertising HL instead lets a same-BB reader take the low half
           straight from the register — and lets the no-bc-stash conditions
           apply here too. */
        cache_dehl_no_spill(out, vreg_id);
        return;
    }
    int bc_dead = L.la.cur_store_dehl_bc_dead;
    /* Only the (ix+d) store path leaves HL:DE intact and honours the flag. */
    int stash_dead = L.la.cur_store_dehl_stash_dead && !bc_dead
        && fp_active(f) && !fp_tos_slot(f, vreg_id)
        && fp_offset_fits(slot_ix_off(f, vreg_id))
        && fp_offset_fits(slot_ix_off(f, vreg_id) + 3);
    store_dehl(out, f, vreg_id);
    invalidate_hl_cache();
    if (stash_dead) {
        /* No stash was emitted: HL:DE still hold the value for the helper
           call that reads it next, so advertise them rather than BC. */
        hl_about_to_change(vreg_id);
        L.rs.de = -1;
        L.rs.dehl = vreg_id;
        L.rs.dehl_stale = 0;       /* store_dehl wrote the slot */
    } else if (bc_dead) {
        /* store_dehl skipped the `ld bc,hl`, so BC != low — don't claim a
           DEHL cache a later hit would recover via `ld hl,bc`. Reads reload
           from the slot. */
        L.rs.bc = -1;
        L.rs.dehl = -1;
    } else {
        cache_dehl(vreg_id);
        L.rs.dehl_stale = 0;       /* store_dehl wrote the slot */
    }
}

/* Dead-dst long result: dst is dead AND the immediately-following op
   consumes it as its first DEHL load. Skip the 11-instruction slot write;
   stash the low half into BC (already in HL) so the DEHL cache invariant
   holds and the next op's load_to_dehl(dst) hits via `ld l,c; ld h,b`.
   After: DE=high, HL=low, BC=low, cache_dehl(dst). HL cache is NOT
   advertised — its content is half of a long, not an int-class value. */
static void cache_dehl_no_spill(FILE *out, int vreg_id)
{
    note_wide_noslot(vreg_id);
    /* Arrived straight off a fused byte chain: BC already holds the low half and
       HL holds junk. Do not emit the stash. It would read the wrong register.
       Publish the DEHL cache without it and leave HL unclaimed — a
       later reader recovers the low half itself via load_to_dehl's lazy
       `ld hl,bc`. */
    if (L.la.cur_dehl_bc_is_low) {
        L.la.cur_dehl_bc_is_low = 0;
        L.la.cur_dehl_dst_no_bc_stash = 0;
        invalidate_hl_cache();          /* HL is junk; clears rs.de/rs.dehl too */
        L.rs.dehl = vreg_id;
        L.rs.dehl_stale = 1;       /* no slot store: slot may be stale */
        return;
    }
    /* The `ld bc,hl` stash is wasted when the next consumer is the
       FP-mode byte-direct binop chain — it reads H/L directly and writes
       BC itself at the chain's tail, so subsequent ops still see BC=low. */
    if (!L.la.cur_dehl_dst_no_bc_stash)
        emit(out, "ld\tbc,hl");
    L.la.cur_dehl_dst_no_bc_stash = 0;
    /* HL still holds the long's low half (precondition). Advertise it via
       rs.hl so the next load_to_dehl cache hit can skip its `ld hl,bc`
       recovery (saves 2 bytes per chained long-binop). */
    hl_about_to_change(vreg_id);
    L.rs.de = -1;
    L.rs.dehl = vreg_id;
    L.rs.dehl_stale = 1;       /* no slot store: slot may be stale */
}

/* Forward decl: defined with the other vreg_is_pr_* helpers below. */
static int vreg_is_pr_dehl(const Func *f, int v);

/* Push a width-4 result (in DEHL) to the data stack instead of a frame
   slot. `ld bc,hl` stashes the low half so the pushed image is [low][high]
   (low on top) — identical to a normal stacked-arg push — and the DEHL
   cache invariant (BC=low) holds after cache_dehl. Records the pending
   push for the consumer (a long bitop's fused-(hl) path, or gen_hcall's
   stacked-arg skip). */
static void emit_dehl_stack_push(FILE *out, int vreg_id)
{
    note_wide_noslot(vreg_id);
    /* BC already the low half (fused byte chain) — the stash would read a junk
       HL. The pushed image is the same either way. */
    if (L.la.cur_dehl_push_nostash && !L.la.cur_dehl_bc_is_low
        && !opt_disabled("f32-prepush-nostash")) {
        /* The helper that pops this image is the value's only reader. */
        emit(out, "push\tde");
        emit(out, "push\thl");
        L.cur_sp_adjust += 4;
        L.la.cur_dehl_inline_push = vreg_id;
        L.la.cur_dehl_inline_push_base_sp = L.cur_sp_adjust;
        if (f32_stack_n < (int)(sizeof f32_stack_v / sizeof f32_stack_v[0])) {
            f32_stack_v[f32_stack_n] = vreg_id;
            f32_stack_sp[f32_stack_n] = L.cur_sp_adjust;
            f32_stack_n++;
        }
        invalidate_hl_cache();
        return;
    }
    if (L.la.cur_dehl_bc_is_low) L.la.cur_dehl_bc_is_low = 0;
    else                         emit(out, "ld\tbc,hl");
    emit(out, "push\tde");
    emit(out, "push\tbc");
    L.cur_sp_adjust += 4;
    L.la.cur_dehl_inline_push = vreg_id;
    L.la.cur_dehl_inline_push_base_sp = L.cur_sp_adjust;
    if (f32_stack_n < (int)(sizeof f32_stack_v / sizeof f32_stack_v[0])) {
        f32_stack_v[f32_stack_n] = vreg_id;
        f32_stack_sp[f32_stack_n] = L.cur_sp_adjust;
        f32_stack_n++;
    }
    /* HL was consumed producing the value; claim it for OUR low half so
       the next op doesn't treat a stale tenant as an address. */
    invalidate_hl_cache();
    hl_about_to_change(vreg_id);
    cache_dehl(vreg_id);
}

static void store_dehl_finalize(FILE *out, const Func *f, int vreg_id)
{
    note_wide_def(vreg_id);
    if (dpp_next && !L.la.cur_dehl_push_to_stack && !vreg_is_pr_dehl(f, vreg_id)) {
        /* [f32-prepush] push it for its helper instead of storing it */
        dpp_next = 0;
        note_wide_noslot(vreg_id);
        /* The value's only reader is the helper that pops this image (see
           f32_prepush_ok), so nothing will ever want BC = low: push HL as it
           stands instead of copying it to BC first. */
        if (L.la.cur_dehl_bc_is_low) {
            L.la.cur_dehl_bc_is_low = 0;
            emit(out, "push\tde");
            emit(out, "push\tbc");
        } else if (!opt_disabled("f32-prepush-nostash")) {
            emit(out, "push\tde");
            emit(out, "push\thl");
        } else {
            emit(out, "ld\tbc,hl");
            emit(out, "push\tde");
            emit(out, "push\tbc");
        }
        L.cur_sp_adjust += 4;
        dpp_v[dpp_n] = vreg_id;
        dpp_sp[dpp_n] = L.cur_sp_adjust;
        dpp_n++;
        invalidate_hl_cache();
        if (opt_disabled("f32-prepush-nostash")) {
            hl_about_to_change(vreg_id);
            cache_dehl(vreg_id);
        }
        L.la.cur_dehl_push_to_stack = 0;
        return;
    }
    dpp_next = 0;
    if (L.la.cur_dehl_dst_dead_safe || vreg_is_pr_dehl(f, vreg_id)) {
        cache_dehl_no_spill(out, vreg_id);
    } else if (L.la.cur_dehl_push_to_stack
               && L.la.cur_dehl_inline_push < 0
               && L.la.cur_stack_long_top < 0) {
        emit_dehl_stack_push(out, vreg_id);
    } else {
        store_dehl_cached(out, f, vreg_id);
    }
    L.la.cur_dehl_push_to_stack = 0;
}

/* Load 16-bit value from a raw sp-relative offset into HL.
   Used by the param-init prologue to read caller-pushed args from
   above the local frame. */
/* Fill an index home (idx2/idx3) with the WORD AT (HL), for the param
   prologue: HL already holds the caller-slot address.

   ez80 has `ld <idx>,(hl)` as one 2-byte instruction. Other CPUs need a
   longer sequence. Keep this path gated on IS_EZ80(), because z80asm accepts
   the synthetic spelling on CPUs that lack the instruction.
   Returns 1 if it emitted the whole fill; 0 means the caller does it the
   long way. */
static void emit_idx_word_to_reg(FILE *out, const Func *f, int vreg_id,
                                 const char *rr);
static int emit_idx_word_from_hl_ptr(FILE *out, const Func *f, int vreg_id)
{
    if (!IS_EZ80()) return 0;
    emit(out, "ld\t%s,(hl)", vreg_idx_name(f, vreg_id));
    return 1;
}

/* Fill an index home DIRECTLY from a frame displacement: `ld iy,(ix+d)`.
   ez80 and kc160 have it as one 3-byte instruction, which replaces the whole
   `ld hl,off; add hl,sp; ld iy,(hl)` — and on ez80 forming an sp-relative
   address is the DEAR part (its fp slot is 2 cycles against 8 for sp).

   z80asm also accepts this synthetic spelling on CPUs that lack it. Gate the
   fast path on the CPUs with native support. */
/* The sp-relative mirror: `ld iy,(sp+n)`. kc160 ONLY — ez80 has the (ix+d)
   and (hl) forms but NOT this one (z80asm rejects `ld iy,(sp+6)` for ez80),
   which is why the two helpers are separate rather than one CPU test.
   Displacement is the same signed byte. */
static int emit_idx_word_from_sp(FILE *out, const Func *f, int vreg_id,
                                 int sp_off)
{
    if (sp_off < 0 || sp_off >= sp_rel_max(f)) return 0;   /* also excludes -1 */
    if (IS_KC160()) {
        emit(out, "ld\t%s,(sp+%d)", vreg_idx_name(f, vreg_id), sp_off);
        return 1;
    }
    /* Rabbit: no `ld iy,(sp+n)`, but `ld hl,(sp+n)` is 2 bytes and
       emit_hl_to_idx_word is the 1-op `ld iy,hl` — so the whole fill is 3
       bytes against the generic sequence's 11. sp_rel_max is -1 on every
       target without the form, which the bound above rejects. */
    emit(out, "ld\thl,(sp+%d)", sp_off);
    emit_hl_to_idx_word(out, f, vreg_id);
    invalidate_hl_cache();
    return 1;
}

static int emit_idx_word_from_frame(FILE *out, const Func *f, int vreg_id,
                                    int disp)
{
    if (!fp_active(f) || L.cur_frameless) return 0;
    if (!fp_offset_fits(disp) || !fp_offset_fits(disp + 1)) return 0;
    if (IS_EZ80() || IS_KC160()) {
        emit(out, "ld\t%s,(%s%+d)", vreg_idx_name(f, vreg_id), frame_reg(), disp);
        return 1;
    }
    /* Everywhere else, go through HL. `ld iy,(ix+d)` would ASSEMBLE here too —
       z80asm synthesises it — but at 12 bytes against the 9 this costs, so the
       pair is the destination and the index takes it from HL.
       This form also matches the existing copt rules for `ld hl,(ix+d)`. */
    emit(out, "ld\thl,(%s%+d)", frame_reg(), disp);
    emit_hl_to_idx_word(out, f, vreg_id);
    invalidate_hl_cache();
    return 1;
}

static void load_sp_off_to_hl(FILE *out, int sp_off)
{
    emit(out, "ld\thl,%d", sp_off);
    emit(out, "add\thl,sp");
    emit_word_via_hl(out);
}

/* ----- Op dispatch ------------------------------------------------------ */

/* Returns 1 if rs.hl matches `v` (and v >= 0). The caller uses
   this to skip a redundant load_to_hl. */
static int hl_has(int v)
{
    return v >= 0 && L.rs.hl == v;
}

static int de_has(int v)
{
    return v >= 0 && L.rs.de == v;
}

/* Any DE change invalidates the long-DEHL cache (DE holds the high
   half — clobbering it breaks the cache). */
static void cache_de(int v) { L.rs.de = v; L.rs.dehl = -1; L.rs.dehl_stale = 0; g_de_epoch++; belief_line[1] = verify_nlines; }
static void invalidate_de_cache(void) { L.rs.de = -1; L.rs.dehl = -1; L.rs.dehl_stale = 0; }

static int dehl_has(int v) { return v >= 0 && L.rs.dehl == v; }
/* Publishing DEHL normally assumes its slot may be stale: only a path that
   actually loaded or stored the slot clears dehl_stale. */
static void cache_dehl(int v) { L.rs.dehl = v; L.rs.dehl_stale = 1; }

/* BC cache. Function-lifetime: ir_alloc marks at most one PARAM as PR_BC,
   only in a narrow envelope (no CALL/HCALL, no width-4 vregs), where BC is
   loaded by the prologue and never overwritten. load_to_hl / load_to_de
   short-circuit slot reads with `ld l,c; ld h,b` / `ld e,c; ld d,b`. */
static int bc_has(int v) { return v >= 0 && L.rs.bc == v; }
/* BC is the long cache's low half (DE high, BC low): a new BC tenant or a
   clobbered BC ends that claim too. */
static void cache_bc(int v) { L.rs.bc = v; L.rs.dehl = -1; L.rs.dehl_stale = 0; belief_line[2] = verify_nlines; }
static void invalidate_bc_cache(void) { L.rs.bc = -1; L.rs.dehl = -1; L.rs.dehl_stale = 0; }

/* Byte (A) value cache. Tracks which width-1 vreg A holds. Set when a
   byte spill is dead-skipped (value stays in A); consumed by the 1→2
   widening lowerers to skip the load_byte_to_a slot read. Heavily
   invalidated: most lowerer paths clear it via invalidate_hl_cache
   (which also clears A). */
static int a_has(int v) { return v >= 0 && L.rs.a == v; }
static void cache_a(int v) { L.rs.a = v; belief_line[3] = verify_nlines; }
static void invalidate_a_cache(void) { L.rs.a = -1; }

/* Byte-register residency. A width-1 vreg pinned to a byte register keeps
   its value there across a loop. `cur_byte_home_vreg` tracks the slotless B/C home;
   `cur_de_byte_home_vreg` tracks the slot-backed D/E home. PR_C/PR_B (no-call BC-clean envelope)
   are slotless and never clobbered, so the value rides for the whole
   function (never dirty). Slot-backed homes (PR_E/PR_D — low/high of DE)
   are clobbered by DE-scratch ops, so the lowerer lazy-spills: a home write
   leaves the value in the register and marks dirty (slot stale); before any
   DE-clobbering op, and before back-edge/merge exits, it is spilled E→slot
   so the slot is coherent at boundaries. bb_byte_out drives the cross-BB
   carry (mirror of bb_hl_out); cur_func_ehome is the function's E/D vreg. */
static PhysReg byte_home_phys(const Func *f, int v)
{
    if (v < 0 || !f || !f->vreg_to_phys) return IR_PR_NONE;
    PhysReg pr = ir_home_at(f, v);
    if (pr == IR_PR_C || pr == IR_PR_E || pr == IR_PR_D || pr == IR_PR_B)
        return pr;
    return IR_PR_NONE;
}
static int byte_home_slotbacked(PhysReg pr)   /* clobberable → lazy-spill */
{
    /* The register half of ir_home_requires_slot — same fact, one owner. */
    return ir_home_reg_is_slotbacked(pr);
}
static const char *byte_home_reg(PhysReg pr)
{
    switch (pr) {
    case IR_PR_C: return "c";
    case IR_PR_E: return "e";
    case IR_PR_D: return "d";
    case IR_PR_B: return "b";
    default:      return NULL;
    }
}
/* A cached DEHL carries its low half in BC; writing B or C ends that. */
static void byte_home_bc_written(PhysReg bh)
{
    if (bh == IR_PR_B || bh == IR_PR_C) L.rs.dehl = -1;
}
static int byte_home_is_de_lane(int v)
{
    if (v < 0) return 0;
    if (g_hc.home_is_word && v == g_hc.func_whome) return 1;
    return byte_home_slotbacked(byte_home_phys(cur_lazy_func, v));
}
/* Does this function keep a byte in B or C all through? Code that borrows B as a
   scratch counter must then save BC, whichever of the homes was written last. */
static int func_has_bc_byte_home(const Func *f)
{
    if (!f || !f->vreg_to_phys || !ir_bcbyte_homes_enabled_f(f)) return 0;
    for (int v = 0; v < f->n_vregs; v++) {
        PhysReg p = ir_home_assigned(f, v);
        if (p == IR_PR_B || p == IR_PR_C) return 1;
    }
    return 0;
}
static int byte_home_holds(int v)
{
    if (v < 0) return 0;
    /* A slotless B or C home is always resident from its definition on (the
       function is call-free and nothing else uses BC), so there is no belief to
       lose across a block edge, and two of them can coexist. */
    { PhysReg bp = byte_home_phys(cur_lazy_func, v);
      /* ...unless its definition is rematerialised at the use and so never
         writes the register. */
      if (ir_bcbyte_homes_enabled_f(cur_lazy_func) && (bp == IR_PR_B || bp == IR_PR_C)
          && !byte_remat_of(cur_lazy_func, v)) return 1; }
    return byte_home_is_de_lane(v)
        ? L.cur_de_byte_home_vreg == v
        : L.cur_byte_home_vreg == v;
}
static void byte_home_note(int v)
{
    if (byte_home_is_de_lane(v)) L.cur_de_byte_home_vreg = v;
    else                        L.cur_byte_home_vreg = v;
}

/* Index-half byte home (PR_IXL/IXH/IYL/IYH): a SEPARATE, simpler mechanism from
   the E/D/C/B home above. Slotless and clobber-free in the no-call region the
   proposer requires, so the value is ALWAYS in its half from its def — no belief
   variable, no lazy-spill, no cross-BB carry. Recognised purely by vreg_to_phys;
   every byte read/write/ALU path consults this and routes through A (ld a,iyl /
   ld iyl,a) or uses the half as an ALU source (add a,iyl / sub iyl / cp iyl).
   z80/z80n/ez80 only (see cpu_has_index_halves). */
static PhysReg idxhalf_phys(const Func *f, int v)
{
    if (v < 0 || !f || !f->vreg_to_phys) return IR_PR_NONE;
    PhysReg pr = ir_home_at(f, v);
    if (pr == IR_PR_IXL || pr == IR_PR_IXH
        || pr == IR_PR_IYL || pr == IR_PR_IYH)
        return pr;
    return IR_PR_NONE;
}
static const char *idxhalf_reg(PhysReg pr)
{
    switch (pr) {
    case IR_PR_IXL: return "ixl";
    case IR_PR_IXH: return "ixh";
    case IR_PR_IYL: return "iyl";
    case IR_PR_IYH: return "iyh";
    default:        return NULL;
    }
}
/* Is v homed in a clobberable slot-backed byte register (PR_E/PR_D)? */
static int byte_home_is_slotbacked(const Func *f, int v)
{
    return byte_home_slotbacked(byte_home_phys(f, v));
}

/* A width-2 unsigned ordered compare lowered byte-wise (`ld a,c; sub mem; ld
   a,b; sbc a,mem`) instead of `load_binop_operands + sbc hl,de` — shorter AND
   DE/E-clean (so a slot-backed byte home survives the loop test, no spill).
   Eligible iff: ULT/UGE, branch-fused, LHS in BC, RHS in a frame slot (fp:
   both bytes' ix offsets must fit). Shared by gen_cmp and op_de_clean, which
   must agree (identical conditions) so the home isn't needlessly flushed. */
static int fp_active(const Func *f);
static int fp_offset_fits(int off);
static int slot_ix_off(const Func *f, int vreg_id);
/* The byte-wise compare's structural eligibility (everything except the
   runtime branch-fusion flag) — so the static home-region analysis can test
   it before lowering sets cur_branch_test_kind. */
static int cmp_bytewise_shape_ok(const Func *f, const Op *o)
{
    if (o->kind != IR_CMP_ULT && o->kind != IR_CMP_UGE) return 0;
    int s0 = o->src[0], s1 = o->src[1];
    if (s0 < 0 || s1 < 0 || s0 >= f->n_vregs || s1 >= f->n_vregs) return 0;
    if (f->vregs[s0].width != 2 || f->vregs[s1].width != 2) return 0;
    if (!f->vreg_to_phys) return 0;
    if (!vreg_in_pr_bc(f, s0)) return 0;     /* LHS in BC */
    if (!vreg_is_spilled(f, s1)) return 0;   /* RHS in a slot */
    /* ...and it must HAVE one. A rematerialisable constant (LD_IMM / LD_SYM /
       remat LEA) is IR_PR_SPILL but carries IR_VREG_NO_SLOT, so vreg_is_spilled
       says yes while slot_off returns -1 and the sp form emits `ld hl,-1;
       add hl,sp` — a garbage address the byte-walk then compares against. Read
       those by rematerialising instead. cmp_bytewise_mem_shape_ok and
       word_dehome_signed_test_shape_ok both already make this check; this one
       did not, which was latent until a pass started folding more addresses
       into LD_SYM (ptrbench matrix_walk_global). */
    if (g_hc.remat_def && g_hc.remat_def[s1]) return 0;
    if (f->vreg_spill_slot && f->vreg_spill_slot[s1] < 0) return 0;
    if (f->vregs[s1].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE)) return 0;
    if (fp_active(f)) {
        int ix = slot_ix_off(f, s1);
        if (!fp_offset_fits(ix) || !fp_offset_fits(ix + 1)) return 0;
    }
    return 1;
}

/* Word DE-home DE-clean SIGNED loop test: `i < n` / `i >= n` lowered as
   `<load n→HL>; ld a,(ix+i_lo); sub l; ld a,(ix+i_hi); sbc a,h` + the S^V
   sign correction — A/HL only, so the home in DE survives. Eligible iff:
   fp-mode, signed ordered (LT/GE), LHS (i) in an ix-addressable slot, RHS (n)
   any non-home width-2 vreg loadable to HL, branch-fused. */
static int word_dehome_signed_test_shape_ok(const Func *f, const Op *o)
{
    if (!g_hc.home_is_word || !fp_active(f)) return 0;
    if (o->kind != IR_CMP_LT && o->kind != IR_CMP_GE) return 0;
    int s0 = o->src[0], s1 = o->src[1];
    if (s0 < 0 || s1 < 0 || s0 >= f->n_vregs || s1 >= f->n_vregs) return 0;
    if (f->vregs[s0].width != 2 || f->vregs[s1].width != 2) return 0;
    if (!f->vreg_to_phys || !f->vreg_spill_slot) return 0;
    if (!vreg_is_spilled(f, s0)) return 0;   /* LHS i in a slot */
    if (f->vreg_spill_slot[s0] < 0) return 0;
    if (f->vregs[s0].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE)) return 0;
    if (s1 == g_hc.func_whome) return 0;                 /* RHS not the home */
    int ix = slot_ix_off(f, s0);
    if (!fp_offset_fits(ix) || !fp_offset_fits(ix + 1)) return 0;
    return 1;
}

/* A width-2 vreg in a frame slot reachable via (ix+d) in fp mode — a byte at
   (ix+d)/(ix+d+1) can be folded straight into an ALU/compare op instead of
   reloading the whole word into a pair. Ordinary spilled locals + PARAM_IN_PLACE. */
static int op_is_ixd_slot(const Func *f, int v)
{
    if (v < 0 || v >= f->n_vregs) return 0;
    if (!fp_active(f)) return 0;
    if (f->vregs[v].width != 2) return 0;
    if (f->vregs[v].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE)) return 0;
    /* A rematerialisable constant must be read by re-emitting the constant, not
       via an (ix+d) slot: two remat vregs can share a slot the allocator leaves
       unwritten, or collide onto one slot, so the read returns garbage / the
       wrong operand (`a<b` byte-walked to `ld a,(ix-3); sub (ix-3)` =
       self-compare). Mirror of load_binop_operands'
       both-remat handling; the load path rematerialises correctly. */
    if (g_hc.remat_def && g_hc.remat_def[v]) return 0;
    if (!vreg_is_spilled(f, v)) return 0;
    if (slot_off(f, v) < 0) return 0;
    int ix = slot_ix_off(f, v);
    return fp_offset_fits(ix) && fp_offset_fits(ix + 1);
}

/* Fill lo[]/hi[] with the 8-bit ALU operand for each byte of vreg v, read IN
   PLACE — a register-pair half (c/b, l/h, e/d), an (ix+d) slot, or an idx2 half
   (iyl/iyh). Returns 2 if v is memory/index (folding it saves a pair load/push),
   1 if it's a gp-register pair (cheap either way), 0 if unreadable in place.
   Shared by the compare fold (ir_lower_cmp) and the ALU fold (ir_lower_ops). */
static int cmp_byte_src(const Func *f, int v, int idxhalf_ok,
                        char *lo, char *hi, size_t n)
{
    /* HL first: a value just computed there may not have been written back to
       its BC home yet, so BC can hold the previous value while HL holds this one. */
    if (hl_has(v)) { snprintf(lo,n,"l"); snprintf(hi,n,"h"); return 1; }
    if (bc_has(v)) { snprintf(lo,n,"c"); snprintf(hi,n,"b"); return 1; }
    if (de_has(v)) { snprintf(lo,n,"e"); snprintf(hi,n,"d"); return 1; }
    /* Resident word DE-home: the DE regcache belief may be dropped at a region
       header (residency is asserted via byte_home_holds, not cache_de), so
       consult residency directly — the home rides e/d by the region proof. */
    if (g_hc.home_is_word && v == g_hc.func_whome && v >= 0
        && byte_home_holds(v) && f->vregs[v].width == 2) {
        snprintf(lo, n, "e"); snprintf(hi, n, "d"); return 1;
    }
    if (op_is_ixd_slot(f, v)) {
        int ix = slot_ix_off(f, v);
        snprintf(lo, n, "(%s%+d)", frame_reg(), ix);
        snprintf(hi, n, "(%s%+d)", frame_reg(), ix + 1);
        return 2;
    }
    if (idxhalf_ok && vreg_in_idx2(f, v) && f->vregs[v].width == 2) {
        const char *r = vreg_idx_name(f, v);
        snprintf(lo, n, "%sl", r); snprintf(hi, n, "%sh", r);
        return 2;
    }
    return 0;
}

static int cmp_bytewise_ok(const Func *f, const Op *o)
{
    if (g_hc.branch_test_kind == 0) return 0;
    return cmp_bytewise_shape_ok(f, o);
}

/* Slot-vs-slot unsigned word compare lowered byte-wise through A
   (`ld a,(ix+lo0); sub (ix+lo1); ld a,(ix+hi0); sbc a,(ix+hi1)`) instead of two
   synthetic ix pair-loads + `sbc hl,de`. fp only; 12B/76T vs 15B/95T AND
   DE/BC/HL-clean, so a word DE-home rides through a mem-vs-mem loop test.
   ULT/UGE, both operands in ix-addressable slots. (BC-resident LHS case is
   cmp_bytewise_shape_ok; this is the both-in-frame case.) */
static int cmp_bytewise_mem_shape_ok(const Func *f, const Op *o)
{
    if (o->kind != IR_CMP_ULT && o->kind != IR_CMP_UGE) return 0;
    if (!fp_active(f)) return 0;
    int s0 = o->src[0], s1 = o->src[1];
    if (s0 < 0 || s1 < 0 || s0 >= f->n_vregs || s1 >= f->n_vregs) return 0;
    if (f->vregs[s0].width != 2 || f->vregs[s1].width != 2) return 0;
    if (!f->vreg_to_phys) return 0;
    if (!vreg_is_spilled(f, s0)) return 0;   /* both in a slot */
    if (!vreg_is_spilled(f, s1)) return 0;
    if (f->vregs[s0].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE)) return 0;
    if (f->vregs[s1].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE)) return 0;
    /* Remat constants have no reliable slot content — read via rematerialisation,
       not a byte-walk. See op_is_ixd_slot / load_binop_operands. */
    if (g_hc.remat_def && (g_hc.remat_def[s0] || g_hc.remat_def[s1])) return 0;
    /* Also asked before the slots are assigned, when there are none to read. */
    if (!f->vreg_spill_slot || slot_off(f, s0) < 0 || slot_off(f, s1) < 0) return 0;
    int ix0 = slot_ix_off(f, s0), ix1 = slot_ix_off(f, s1);
    if (!fp_offset_fits(ix0) || !fp_offset_fits(ix0 + 1)) return 0;
    if (!fp_offset_fits(ix1) || !fp_offset_fits(ix1 + 1)) return 0;
    return 1;
}

static int cmp_bytewise_mem_ok(const Func *f, const Op *o)
{
    if (g_hc.branch_test_kind == 0) return 0;
    return cmp_bytewise_mem_shape_ok(f, o);
}

/* Is op `o` the word DE-home's accumulate — `home = home OP w`? It lowers to
   `add hl,de; ex de,hl` (try_word_accumulate), re-establishing DE = home
   (DE-clean). Must match try_word_accumulate's conditions exactly so the
   region analysis never disagrees with the emitter. ADD only for now;
   SUB/AND/OR/XOR pending. */
static int is_word_accumulate(const Func *f, const Op *o)
{
    if (!g_hc.home_is_word || g_hc.func_whome < 0) return 0;
    if (o->dst != g_hc.func_whome) return 0;
    if (o->kind != IR_ADD) return 0;
    if (o->src[1] < 0) return 0;                       /* needs a vreg addend */
    if (o->src[0] != o->dst && o->src[1] != o->dst) return 0;
    if (o->dst >= f->n_vregs || f->vregs[o->dst].width != 2) return 0;
    return 1;
}

/* General DE-home (cur_de_home>=0): allocation-based class of a compare operand
   for the (ix+d) fold — 1 = read cheaply from a register half (home e/d, or a
   BC/DE/HL tenant), 2 = read in place from an (ix+d) slot or an idx2 half, 0 =
   not foldable. Keyed on the FIXED physical assignment (the static region proof
   runs before the regcache is populated, so runtime caches are unknown here). */
static int cmp_fold_static_class(const Func *f, int v)
{
    if (v < 0 || v >= f->n_vregs || f->vregs[v].width != 2) return 0;
    if (v == g_hc.func_whome) return 1;              /* home rides DE (e/d) */
    if (!f->vreg_to_phys) return 0;
    int phys = ir_home_at(f, v);
    if (phys == IR_PR_BC || phys == IR_PR_DE || phys == IR_PR_HL) return 1;
    if (op_is_ixd_slot(f, v)) return 2;
    if (((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N()) && vreg_in_idx2(f, v)) return 2;
    return 0;
}

/* Word AND/OR/XOR (two vregs) or NOT whose result lives in the BC home and whose
   operands are readable in place (BC, the DE word home, an (ix+d) slot, an idx2
   half): lowered byte-wise through A straight into C/B, never staging an
   operand through DE or HL. Keyed on the fixed assignment so the region proof
   and try_pair_bitop agree. */
static int pair_bitop_src_ok(const Func *f, int v)
{
    if (v < 0 || v >= f->n_vregs || f->vregs[v].width != 2) return 0;
    if (f->vregs[v].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE)) return 0;
    if (v == g_hc.func_whome) return 1;
    if (!f->vreg_to_phys) return 0;
    if (ir_home_at(f, v) == IR_PR_BC) return 1;
    if (op_is_ixd_slot(f, v)) return 1;
    if (((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N()) && vreg_in_idx2(f, v)) return 1;
    return 0;
}

static int pair_bitop_shape_ok(const Func *f, const Op *o)
{
    if (opt_disabled("pair-bitop")) return 0;
    int is_not = (o->kind == IR_NOT);
    if (!is_not && o->kind != IR_AND && o->kind != IR_OR && o->kind != IR_XOR)
        return 0;
    int d = o->dst;
    if (d < 0 || d >= f->n_vregs || f->vregs[d].width != 2) return 0;
    if (!f->vreg_to_phys || !vreg_in_pr_bc(f, d)) return 0;
    if (d == g_hc.func_whome) return 0;
    if (f->vregs[d].flags & (IR_VREG_CALL_SPLIT | IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE))
        return 0;
    if (!pair_bitop_src_ok(f, o->src[0])) return 0;
    if (is_not) return o->src[1] < 0;
    return o->src[1] >= 0 && pair_bitop_src_ok(f, o->src[1]);
}

/* Set while the home-region proof is run a second time without the pair forms, to
   learn whether the home was admitted only because of them. */
static int pair_forms_off;

/* A word in a register pair whose two halves a byte-wise form reads or writes
   directly: a BC home, the DE word home, or an idx2 half pair (z80, z80n, r800). */
static int pair_reg_ok(const Func *f, int v)
{
    if (v < 0 || v >= f->n_vregs || f->vregs[v].width != 2) return 0;
    if (f->vregs[v].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE | IR_VREG_CALL_SPLIT))
        return 0;
    if (g_hc.home_is_word && v == g_hc.func_whome) return 1;
    if (!f->vreg_to_phys) return 0;
    if (vreg_in_pr_bc(f, v)) return 1;
    if (((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N() || IS_EZ80()) && vreg_in_idx2(f, v)) return 1;
    return 0;
}

/* MOV between two register pairs while a word DE home is live: two byte moves,
   which touch neither HL nor (unless it is the home) DE. */
static int pair_mov_shape_ok(const Func *f, const Op *o)
{
    if (pair_forms_off) return 0;
    if (opt_disabled("pair-mov")) return 0;
    if (!g_hc.home_is_word || g_hc.func_whome < 0) return 0;
    if (o->kind != IR_MOV) return 0;
    int d = o->dst, s = o->src[0];
    if (d < 0 || s < 0 || d == s) return 0;
    if (!pair_reg_ok(f, d) || !pair_reg_ok(f, s)) return 0;
    if (vreg_in_idx2(f, d) && vreg_in_idx2(f, s)) return 0;
    return 1;
}

/* `home = x - y` on the word DE home, x and y in register pairs: byte-wise
   through A straight into E/D. */
static int pair_sub_home_shape_ok(const Func *f, const Op *o)
{
    if (pair_forms_off) return 0;
    if (opt_disabled("pair-sub-home")) return 0;
    if (!g_hc.home_is_word || g_hc.func_whome < 0) return 0;
    if (o->kind != IR_SUB || o->dst != g_hc.func_whome) return 0;
    if (o->src[0] < 0 || o->src[1] < 0) return 0;
    return pair_reg_ok(f, o->dst) && pair_reg_ok(f, o->src[0]) && pair_reg_ok(f, o->src[1]);
}

/* A branch-fused word compare between two register-pair values (BC home, the DE
   word home, an idx2 half pair): lowered byte-wise through A by try_cmp_ixd_fold,
   so neither operand is staged through HL or DE. The static region proof and the
   emitter use this one predicate so they agree. */
static int cmp_pair_bytewise_shape_ok(const Func *f, const Op *o)
{
    if (pair_forms_off) return 0;
    if (opt_disabled("cmp-pair-bytewise")) return 0;
    switch (o->kind) {
    case IR_CMP_LT: case IR_CMP_LE: case IR_CMP_GT: case IR_CMP_GE:
    case IR_CMP_ULT: case IR_CMP_ULE: case IR_CMP_UGT: case IR_CMP_UGE:
    case IR_CMP_EQ: case IR_CMP_NE: break;
    default: return 0;
    }
    int s0 = o->src[0], s1 = o->src[1];
    if (s0 < 0 || s1 < 0 || s0 == s1) return 0;
    if (!pair_bitop_src_ok(f, s0) || !pair_bitop_src_ok(f, s1)) return 0;
    /* a memory operand is the ixd fold's business */
    if (op_is_ixd_slot(f, s0) || op_is_ixd_slot(f, s1)) return 0;
    return 1;
}

/* An int compare inside the general DE-home region that try_cmp_ixd_fold will
   lower DE-clean (reads both operands in place through A, never staging one into
   DE). Requires >=1 operand mem/idx (else the fold defers to `sbc hl,de`, which
   here PRESERVES DE only when the home is the DE operand — handled separately).
   Mirrors try_cmp_ixd_fold's structural gates so the region proof agrees with
   the emitter. Branch-fusion is checked by the callers. */
static int cmp_ixd_fold_de_clean_ok(const Func *f, const Op *o)
{
    /* Fires for the GENERAL DE-home (cur_de_home>=0) and the word-ACCUMULATOR
       home (cur_home_is_word, cur_de_home<0). In the word-acc case the fold is
       only DE-clean when NEITHER operand is the home (a bare loop test on the
       counter etc.) — mirrors try_cmp_ixd_fold's word-acc gate. */
    int word_acc = (g_hc.de_home < 0 && g_hc.home_is_word);
    if (g_hc.de_home < 0 && !word_acc) return 0;
    if (!fp_active(f)) return 0;
    if (!((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N() || c_cpu == CPU_Z180)) return 0;
    switch (o->kind) {
    case IR_CMP_LT: case IR_CMP_LE: case IR_CMP_GT: case IR_CMP_GE:
    case IR_CMP_ULT: case IR_CMP_ULE: case IR_CMP_UGT: case IR_CMP_UGE:
    case IR_CMP_EQ: case IR_CMP_NE: break;
    default: return 0;
    }
    int s0 = o->src[0], s1 = o->src[1];
    if (s0 < 0 || s1 < 0 || s0 == s1) return 0;
    if (word_acc && (s0 == g_hc.func_whome || s1 == g_hc.func_whome)) return 0;
    int c0 = cmp_fold_static_class(f, s0);
    int c1 = cmp_fold_static_class(f, s1);
    if (c0 == 0 || c1 == 0) return 0;
    if (c0 == 1 && c1 == 1) return 0;    /* both gp pairs → sbc hl,de path */
    return 1;
}

/* General DE-home ALU fold: a width-2 ADD/SUB/AND/OR/XOR that try_binop_ixd_fold
   lowers byte-wise through A (`ld a,<lo>; <op> <lo'>; ld l,a; …`) reading both
   operands in place — never staging one into DE — with the result committed to a
   non-home spill slot (DE-preserving in fp). DE-clean, so a general DE-home
   survives it. Mirrors try_binop_ixd_fold's gates so the region proof agrees with
   the emitter. (ADD also has the home-operand / indexed-deref paths handled
   separately; this covers the both-operands-foldable, neither-is-home case, and
   is the ONLY path for AND/OR/XOR.) */
static int binop_ixd_fold_de_clean_ok(const Func *f, const Op *o)
{
    if (g_hc.de_home < 0) return 0;
    if (!fp_active(f)) return 0;
    if (!((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N() || c_cpu == CPU_Z180)) return 0;
    switch (o->kind) {
    case IR_ADD: case IR_SUB: case IR_AND: case IR_OR: case IR_XOR: break;
    default: return 0;
    }
    if (o->dst < 0 || o->dst >= f->n_vregs || f->vregs[o->dst].width != 2) return 0;
    if (o->dst == g_hc.func_whome) return 0;          /* home-def uses ex de,hl */
    if (!f->vreg_to_phys || vreg_in_pr_de(f, o->dst)) return 0; /* dst not DE */
    int s0 = o->src[0], s1 = o->src[1];
    if (s0 < 0 || s1 < 0) return 0;
    int c0 = cmp_fold_static_class(f, s0);
    int c1 = cmp_fold_static_class(f, s1);
    if (c0 == 0 || c1 == 0) return 0;
    if (c0 != 2 && c1 != 2) return 0;    /* need >=1 mem/idx (else add hl,de path) */
    return 1;
}

/* General DE-home indexed word deref address: `dst = base + (idx << k)` (k in
   1..2) with idx riding BC and base rematerializable (LD_IMM/LD_SYM). Lowered
   `ld hl,base; add hl,bc` (2^k times) — HL + BC only, so the home in DE survives.
   Shared by try_de_home_indexed_add (emitter) and op_de_clean (region proof). */
static int de_home_indexed_add_ok(const Func *f, const Op *o)
{
    if (g_hc.de_home < 0 || !g_hc.home_is_word) return 0;
    if (o->kind != IR_ADD) return 0;
    if (o->dst < 0 || o->dst >= f->n_vregs || f->vregs[o->dst].width != 2) return 0;
    if (o->src[0] < 0 || o->src[1] < 0) return 0;
    if (!f->vreg_to_phys) return 0;
    for (int which = 0; which < 2; which++) {
        int sidx = o->src[which], sbase = o->src[which ^ 1];
        const Op *d = ir_sole_def(f, sidx);
        if (!d || d->kind != IR_SHL || d->src[1] >= 0) continue;
        if (d->imm < 1 || d->imm > 2) continue;
        int idx = d->src[0];
        if (idx < 0 || idx >= f->n_vregs) continue;
        if (!vreg_in_pr_bc(f, idx)) continue;
        if (!g_hc.remat_def || sbase < 0 || sbase >= f->n_vregs
            || !g_hc.remat_def[sbase]) continue;
        return 1;
    }
    return 0;
}

/* In-place array transform (`a[i] = f(acc)`) inside a word DE-home loop —
   the two DE-clean ops that a write-back through a loop pointer needs:

   1. de_home_clean_bitop_ok: a width-2 AND/OR/XOR of the DE-home (or another
      register/slot operand) with a CONSTANT, result committed to a spill slot.
      gen_bitop's const path reads src0 via load_to_hl (`ld l,e; ld h,d` for the
      home — DE-preserving), masks byte-wise through A, and commits with the fp
      DE-home fastpath (`ld (ix+d),hl`, no ex de,hl). So DE survives — the mask/
      clamp of the accumulator (`v = s & 0x7fff`) stays in-region.
   2. de_home_clean_store_ok: a width-2 store to a BC-resident or rematerialised
      base + const offset, value = the home (read E/D) or a spill slot (read via
      A). try_de_home_clean_store computes the address in HL (DE/BC-clean) and
      writes the value bytes without staging through DE.

   Both fp-only, z80-family. Mirror the emitters exactly
   so the region proof and codegen agree. */
static int de_home_clean_bitop_ok(const Func *f, const Op *o)
{
    if (!g_hc.home_is_word || g_hc.func_whome < 0) return 0;
    if (!((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N() || c_cpu == CPU_Z180)) return 0;
    if (o->kind != IR_AND && o->kind != IR_OR && o->kind != IR_XOR) return 0;
    if (o->src[1] >= 0) return 0;                      /* const RHS only */
    if (o->dst < 0 || o->dst >= f->n_vregs || f->vregs[o->dst].width != 2) return 0;
    if (o->dst == g_hc.func_whome) return 0;          /* home-def not this path */
    if (vreg_is_pr_de(f, o->dst)) return 0;            /* dst must not be DE */
    if (f->vregs[o->dst].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE)) return 0;
    int s0 = o->src[0];
    if (s0 < 0 || s0 >= f->n_vregs) return 0;
    /* src0 read by load_to_hl DE-cleanly: the home (ld l,e;ld h,d), a BC tenant
       (ld hl,bc), or a slot reload — all leave DE intact. */
    /* A register-home dst is committed without touching DE: `ld bc,hl` (BC),
       `push hl; pop <idx>` (index), or HL itself. */
    /* A call-split BC value is slot-backed: its commit also writes the slot,
       which stages through DE, so it is not DE-clean. */
    if (((ir_home_assigned(f, o->dst) == IR_PR_BC
          && !(f->vregs[o->dst].flags & IR_VREG_CALL_SPLIT))
         || vreg_in_idx2(f, o->dst)) && !opt_disabled("declean-bitop-reg"))
        return 1;
    /* A spilled dst needs fp, where the store is `ld (ix+d),hl`; sp's store_hl
       stages through DE. */
    if (!fp_active(f)) return 0;
    if (!vreg_is_spilled(f, o->dst)) return 0;
    if (!fp_offset_fits(slot_ix_off(f, o->dst))
        || !fp_offset_fits(slot_ix_off(f, o->dst) + 1)) return 0;
    return 1;
}

/* Value class for a DE-clean store's value operand: 1 = the home (read E/D),
   2 = a spill slot (read via A), 0 = not DE-clean-readable here. Excludes an
   HL-cached value (HL holds the address) — a slot-backed value is read from its
   coherent slot regardless of the HL cache. */
static int de_clean_store_val_class(const Func *f, int v)
{
    if (v < 0 || v >= f->n_vregs || f->vregs[v].width != 2) return 0;
    if (v == g_hc.func_whome) return 1;               /* home → E/D (any mode) */
    if (!fp_active(f)) return 0;                        /* slot read needs HL; sp: HL=addr */
    if (!vreg_is_spilled(f, v)) return 0;
    if (f->vregs[v].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE)) return 0;
    if (!op_is_ixd_slot(f, v)) return 0;
    return 2;
}

/* A write-back store's base is reachable DE/BC-clean: BC-resident or a
   rematerialisable constant/address. Shared by the plain and masked stores. */
static int de_clean_store_base_ok(const Func *f, int base)
{
    if (base < 0 || base >= f->n_vregs || !f->vreg_to_phys) return 0;
    return vreg_in_pr_bc(f, base)
        || (g_hc.remat_def && g_hc.remat_def[base]);
}

static int de_home_clean_store_ok(const Func *f, const Op *o)
{
    if (!g_hc.home_is_word || g_hc.func_whome < 0) return 0;
    /* sp only for the reduction ACCUMULATOR home (general DE-home's sp block);
       the value class further restricts sp to the home value (E/D). */
    if (!fp_active(f) && g_hc.de_home >= 0) return 0;
    if (!((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N() || c_cpu == CPU_Z180 || IS_EZ80() || IS_808x())) return 0;
    if (o->kind != IR_ST_MEM) return 0;
    if (o->mem.kind != IR_MEM_VREG) return 0;
    if (o->mem.post_step != 0) return 0;
    if (mem_bank_fn(&o->mem) != NULL) return 0;
    if (o->src[0] < 0) return 0;                       /* not a const-imm store */
    if (de_clean_store_val_class(f, o->src[0]) == 0) return 0;
    if (!de_clean_store_base_ok(f, o->mem.base)) return 0;
    /* Value in the same BC register as the base can't happen (two live vregs,
       one phys) — but the val-class already excludes BC-resident values. */
    return 1;
}

/* Masked write-back fusion: a width-2 ST_MEM immediately preceded (same BB) by
   a width-2 AND/OR/XOR of the DE-home with a CONSTANT whose ONLY use is this
   store, to a DE/BC-clean base. Returns that mask op, else NULL. The pair lowers
   to a single DE-clean masked store reading the home from E/D (`ld a,e; and Klo;
   ld (hl),a; …`), so the masked value never rides HL — sidestepping the HL
   conflict when the allocator homes the single-use mask result in HL. Adjacency
   guarantees the home is unchanged between the mask and the store. fp /
   z80-family only; mirrors the emitter (try_de_home_mask_store)
   and the AND-side region proof exactly. */
static const Op *fused_mask_store_mask(const Func *f, const Op *store_op)
{
    if (!g_hc.home_is_word || g_hc.func_whome < 0) return NULL;
    /* sp only for the reduction accumulator home (reads home E/D, masks via A,
       address ld hl,bc / remat — all DE-clean in sp). */
    if (!fp_active(f) && g_hc.de_home >= 0) return NULL;
    if (!((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N() || c_cpu == CPU_Z180 || IS_EZ80() || IS_808x())) return NULL;
    if (store_op->kind != IR_ST_MEM || store_op->mem.kind != IR_MEM_VREG) return NULL;
    if (store_op->mem.post_step != 0 || mem_bank_fn(&store_op->mem) != NULL) return NULL;
    int val = store_op->src[0];
    if (val < 0 || val >= f->n_vregs || f->vregs[val].width != 2) return NULL;
    if (!de_clean_store_base_ok(f, store_op->mem.base)) return NULL;
    for (int i = 0; i < f->n_bbs; i++) {
        const BB *bb = &f->bbs[i];
        for (int j = 0; j < bb->n_ops; j++) {
            if (&bb->ops[j] != store_op) continue;
            if (j == 0) return NULL;                    /* need a preceding op */
            const Op *m = &bb->ops[j - 1];
            if ((m->kind == IR_AND || m->kind == IR_OR || m->kind == IR_XOR)
                && m->dst == val && m->src[1] < 0        /* const RHS */
                && m->src[0] == g_hc.func_whome         /* mask of the home */
                && f->vregs[val].width == 2
                && find_unique_use(f, val) == store_op)  /* val feeds only this */
                return m;
            return NULL;
        }
    }
    return NULL;
}

/* Is op `o` the MASK half of a fused masked write-back (its adjacent successor
   is the store it feeds)? Emit nothing for it — the store does the work. */
static int op_is_fused_mask(const Func *f, const Op *o)
{
    if (o->kind != IR_AND && o->kind != IR_OR && o->kind != IR_XOR) return 0;
    for (int i = 0; i < f->n_bbs; i++) {
        const BB *bb = &f->bbs[i];
        for (int j = 0; j < bb->n_ops; j++) {
            if (&bb->ops[j] != o) continue;
            if (j + 1 >= bb->n_ops) return 0;
            return fused_mask_store_mask(f, &bb->ops[j + 1]) == o;
        }
    }
    return 0;
}

/* Fused Kernighan bit-clear `home = home & (home - 1)`: the SUB `t = home - 1`
   (single-use) immediately followed by the AND `home = home & t`. Returns the
   SUB half for the AND op, NULL otherwise. The SUB emits nothing; the AND
   emits the byte-wise DE/HL/A sequence (try_de_home_dec_and). */
static const Op *fused_dec_and_sub(const Func *f, const Op *and_op)
{
    if (opt_disabled("fused-dec-and")) return NULL;
    if (!g_hc.home_is_word || g_hc.func_whome < 0) return NULL;
    if (!((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N() || c_cpu == CPU_Z180)) return NULL;
    if (and_op->kind != IR_AND || and_op->dst != g_hc.func_whome) return NULL;
    if (and_op->dst < 0 || and_op->dst >= f->n_vregs
        || f->vregs[and_op->dst].width != 2) return NULL;
    int a0 = and_op->src[0], a1 = and_op->src[1];
    if (a0 < 0 || a1 < 0) return NULL;
    int t = (a0 == g_hc.func_whome) ? a1
          : (a1 == g_hc.func_whome) ? a0 : -1;
    if (t < 0 || t == g_hc.func_whome || t >= f->n_vregs
        || f->vregs[t].width != 2) return NULL;
    for (int i = 0; i < f->n_bbs; i++) {
        const BB *bb = &f->bbs[i];
        for (int j = 0; j < bb->n_ops; j++) {
            if (&bb->ops[j] != and_op) continue;
            if (j == 0) return NULL;
            const Op *s = &bb->ops[j - 1];
            if (s->kind != IR_SUB || s->dst != t) return NULL;
            if (s->src[0] != g_hc.func_whome || s->src[1] >= 0 || s->imm != 1)
                return NULL;
            if (find_unique_use(f, t) != and_op) return NULL;
            return s;
        }
    }
    return NULL;
}

static int op_is_fused_dec_and_sub(const Func *f, const Op *sub_op)
{
    if (sub_op->kind != IR_SUB || !g_hc.home_is_word || g_hc.func_whome < 0)
        return 0;
    for (int i = 0; i < f->n_bbs; i++) {
        const BB *bb = &f->bbs[i];
        for (int j = 0; j < bb->n_ops; j++) {
            if (&bb->ops[j] != sub_op) continue;
            if (j + 1 >= bb->n_ops) return 0;
            return fused_dec_and_sub(f, &bb->ops[j + 1]) == sub_op;
        }
    }
    return 0;
}

/* sp-mode word deref that is DE-clean for a reduction ACCUMULATOR home: the
   field value is loaded into HL and consumed immediately by the accumulate
   (`add hl,de`), never spilled — so no `ex de,hl` clobbers the home. In fp the
   deref result spills DE-cleanly (`ld (ix+d),hl`); sp has no such store (the
   slot address needs HL), so a spilled temp would stage through DE. Proven safe:
   dst is a spill (not the home, not PR_DE), single-use, and that use is the very
   next op — a word-accumulate reading dst — so it rides HL straight into the add
   and the store is dead. Accumulator home only (cur_de_home<0); the general
   DE-home's loop temporaries have the separate sp HL-residency block. */
static int sp_accum_deref_hl_carried(const Func *f, const Op *o)
{
    if (fp_active(f)) return 0;
    /* Only where the sp reduction region can actually form (a DE-clean loop
       compare exists) — else this partial clean-rule perturbs codegen on CPUs
       that never complete the region (a Rabbit regression). Matches
       sp_dehome_loop_cmp_ok's CPU set. */
    if (!((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N() || c_cpu == CPU_Z180 || IS_EZ80() || IS_808x())) return 0;
    if (g_hc.de_home >= 0) return 0;               /* accumulator home only */
    if (o->kind != IR_LD_MEM || o->dst < 0 || o->dst >= f->n_vregs) return 0;
    if (f->vregs[o->dst].width != 2) return 0;
    if (o->dst == g_hc.func_whome) return 0;
    if (!vreg_is_spilled(f, o->dst)) return 0;
    if (f->vregs[o->dst].flags
        & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE | IR_VREG_PARAM)) return 0;
    for (int i = 0; i < f->n_bbs; i++) {
        const BB *bb = &f->bbs[i];
        for (int j = 0; j < bb->n_ops; j++) {
            if (&bb->ops[j] != o) continue;
            if (j + 1 >= bb->n_ops) return 0;
            const Op *nx = &bb->ops[j + 1];
            if (nx->kind != IR_ADD) return 0;
            if (nx->src[0] != o->dst && nx->src[1] != o->dst) return 0;
            if (!is_word_accumulate(f, nx)) return 0;
            return find_unique_use(f, o->dst) == nx;
        }
    }
    return 0;
}

/* sp DE-clean loop compare (counter vs slot bound) helpers. Classify a width-2
   operand as a register-half (idx2 IX/IY halves on z80/z80n, or BC) — read
   without touching HL/DE — filling lo/hi mnemonics. */
static int sp_cmp_reghalf(const Func *f, int v, char *lo, char *hi, size_t n)
{
    if (v < 0 || v >= f->n_vregs || f->vregs[v].width != 2) return 0;
    if (((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N()) && vreg_in_idx2(f, v)) {
        const char *r = vreg_idx_name(f, v);
        snprintf(lo, n, "%sl", r); snprintf(hi, n, "%sh", r); return 1;
    }
    if (vreg_in_pr_bc(f, v)) {
        snprintf(lo, n, "c"); snprintf(hi, n, "b"); return 1;
    }
    return 0;
}
/* The other operand: an sp-addressable spill slot (the bound), read via (hl). */
static int sp_cmp_slot(const Func *f, int v)
{
    if (v < 0 || v >= f->n_vregs || f->vregs[v].width != 2) return 0;
    if (!vreg_is_spilled(f, v)) return 0;
    /* Spilled is not the same as HAVING AN ADDRESS. A rematerialisable constant
       (LD_IMM / LD_SYM / remat LEA) is IR_PR_SPILL but NO_SLOT, so slot_off
       returns -1 and a caller that assumed otherwise emits `ld hl,-1; add hl,sp`.

       Ask slot_off, which is what the caller actually emits from. Asking
       vreg_spill_slot instead ALSO rejects every PARAMETER (homed in the
       caller's frame, so no spill slot) — which cost structbench +10.5 %
       on z80 sp for 117 B. adr/0073. */
    if (g_hc.remat_def && g_hc.remat_def[v]) return 0;
    if (slot_off(f, v) < 0) return 0;
    if (f->vregs[v].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE)) return 0;
    return 1;
}

/* A branch-fused int loop test `counter REL bound` inside an sp reduction
   ACCUMULATOR DE-home, where the counter rides an index-half/BC register and the
   bound sits in an sp spill slot. Lowered byte-wise through A (`ld hl,&bound;
   add hl,sp; ld a,ixl; sub (hl); inc hl; ld a,ixh; sbc a,(hl)`) — HL addresses
   the bound, A does the subtract, IX/BC hold the counter — so DE (the running
   sum) survives. The fp analog is try_cmp_ixd_fold (reads (ix+d) in place); sp
   has no (ix+d) so the bound is read via HL. Mirrors try_sp_dehome_loop_cmp. */
static int sp_dehome_loop_cmp_ok(const Func *f, const Op *o)
{
    if (fp_active(f)) return 0;
    if (!g_hc.home_is_word || g_hc.func_whome < 0 || g_hc.de_home >= 0) return 0;
    /* z80/z80n: counter in an index half or BC. z180/808x: no usable index half
       (z180 traps them, 808x has none), so sp_cmp_reghalf yields only BC — the
       byte compare (`ld a,c; sub (hl); …`; JPO/RAL for the signed test) is valid
       on all of these. Rabbit is EXCLUDED: it dropped the P/V parity flag, so the
       `jp po` signed-compare form is unavailable (and it regressed there). */
    if (!((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N() || c_cpu == CPU_Z180 || IS_EZ80() || IS_808x())) return 0;
    switch (o->kind) {
    case IR_CMP_LT: case IR_CMP_LE: case IR_CMP_GT: case IR_CMP_GE:
    case IR_CMP_ULT: case IR_CMP_ULE: case IR_CMP_UGT: case IR_CMP_UGE: break;
    default: return 0;
    }
    int s0 = o->src[0], s1 = o->src[1];
    if (s0 < 0 || s1 < 0 || s0 == s1 || s0 >= f->n_vregs || s1 >= f->n_vregs) return 0;
    if (f->vregs[s0].width != 2 || f->vregs[s1].width != 2) return 0;
    if (s0 == g_hc.func_whome || s1 == g_hc.func_whome) return 0;
    char lo[16], hi[16];
    int r0 = sp_cmp_reghalf(f, s0, lo, hi, sizeof lo);
    int r1 = sp_cmp_reghalf(f, s1, lo, hi, sizeof lo);
    return (r0 && sp_cmp_slot(f, s1)) || (r1 && sp_cmp_slot(f, s0));
}

/* Is op `o`'s lowering proven DE-clean — does the slot-backed byte home (in
   E/D) survive it? CONSERVATIVE whitelist (default: assume DE-clobber, force
   a flush): a false dirty only costs a spill, but a false clean miscompiles.
   Clean = byte ALU through A, byte deref, pointer step, byte truth-test
   branch, plain branches, byte-wise loop test. Everything else (16/32-bit
   ops, stores, calls, switches, wide conversions) is a clobber. */
static int cmpk_imm_shape_ok(const Func *f, const Op *o);
static int cd_b_counter(const Func *f, int v);
static int cmp_ne0_bc_shape_ok(const Func *f, const Op *o);
static int mov_slot_to_park_ok(const Func *f, const Op *o);
static int mov_home_to_slot_ok(const Func *f, const Op *o);
static int bb_in_loop(const Func *f, const BB *bb);

/* The walking-pointer DE home tested against a word bound: the bound reaches
   HL (a slot read or a BC copy), and `ld a,e; sub l; ld a,d; sbc a,h` leaves
   CF = the unsigned borrow. A, HL and flags only, so DE keeps the pointer. */
static int ptr_home_cmp_ok(const Func *f, const Op *o)
{
    if (opt_disabled("de-ptr-cmp")) return 0;
    if (g_hc.de_home < 0 || !f->de_home_is_ptr) return 0;
    if (o->kind != IR_CMP_ULT && o->kind != IR_CMP_UGE) return 0;
    int s0 = o->src[0], s1 = o->src[1];
    if (s0 < 0 || s0 != g_hc.func_whome) return 0;
    if (s1 < 0 || s1 >= f->n_vregs || s1 == s0) return 0;
    if (f->vregs[s1].width != 2) return 0;
    if (f->vregs[s1].flags & IR_VREG_CALL_SPLIT) return 0;
    return ir_home_assigned(f, s1) == IR_PR_SPILL || vreg_in_pr_bc(f, s1);
}

/* The BC in-place forms (see bc_word_home_ok): a word held in BC is shifted by
   `sla c; rl b`, tested through the carry and updated byte-wise through A, so
   none of it touches DE. Structural, so the static region proof and the
   per-op check agree without a lowering point. */
static int bc_word_home_ok(const Func *f, int v);
static const BB *bb_of_id(const Func *f, int id)
{
    for (int b = 0; b < f->n_bbs; b++) if (f->bbs[b].id == id) return &f->bbs[b];
    return NULL;
}
/* ops[j] is the AND of a fused shift-and-test (gen_bitop): `v & 0x8000`, its
   branch, and an in-place `v <<= 1` leading both arms. */
static int bc_fused_test_op(const Func *f, const BB *bb, int j)
{
    const Op *o = &bb->ops[j];
    if (opt_disabled("bc-inplace") || !CPU_HAS_CB_SHIFTS()) return 0;
    if (o->kind != IR_AND || o->src[1] != -1 || (uint16_t)o->imm != 0x8000) return 0;
    if (o->src[0] < 0 || !bc_word_home_ok(f, o->src[0])) return 0;
    if (j + 1 >= bb->n_ops) return 0;
    const Op *br = &bb->ops[j + 1];
    if ((br->kind != IR_BR_ZERO && br->kind != IR_BR_COND) || br->src[0] != o->dst) return 0;
    if (bb->succ[0] < 0 || bb->succ[1] < 0) return 0;
    const BB *a = bb_of_id(f, bb->succ[0]), *b = bb_of_id(f, bb->succ[1]);
    if (!a || !b || a->n_ops == 0 || b->n_ops == 0) return 0;
    const Op *sa = &a->ops[0], *sb = &b->ops[0];
    return sa->kind == IR_SHL && sa->src[0] == o->src[0] && sa->dst == o->src[0]
        && sa->src[1] == -1 && sa->imm == 1
        && sb->kind == IR_SHL && sb->src[0] == o->src[0] && sb->dst == o->src[0]
        && sb->src[1] == -1 && sb->imm == 1;
}
/* An op that lowers to a BC in-place form and leaves DE alone. */
static int bc_inplace_clean(const Func *f, const Op *o)
{
    if (opt_disabled("bc-inplace")) return 0;
    if (o->kind != IR_AND && o->kind != IR_OR && o->kind != IR_XOR && o->kind != IR_SHL)
        return 0;
    if (o->dst < 0 || o->dst >= f->n_vregs || f->vregs[o->dst].width != 2) return 0;
    for (int b = 0; b < f->n_bbs; b++) {
        const BB *bb = &f->bbs[b];
        for (int j = 0; j < bb->n_ops; j++) {
            if (&bb->ops[j] != o) continue;
            if (o->kind == IR_SHL) {
                /* the in-place shift that opens an arm of a fused test */
                if (j != 0 || o->src[1] != -1 || o->imm != 1 || o->dst != o->src[0]) return 0;
                for (int p = 0; p < f->n_bbs; p++)
                    for (int q = 0; q < f->bbs[p].n_ops; q++)
                        if (f->bbs[p].ops[q].kind == IR_AND
                            && bc_fused_test_op(f, &f->bbs[p], q)
                            && (f->bbs[p].succ[0] == bb->id || f->bbs[p].succ[1] == bb->id))
                            return 1;
                return 0;
            }
            if (o->kind == IR_AND && bc_fused_test_op(f, bb, j)) return 1;
            /* a constant bit-op on the BC home itself: byte-wise through A */
            return o->src[1] == -1 && o->dst == o->src[0] && !o->imm_sym
                && bc_word_home_ok(f, o->dst);
        }
    }
    return 0;
}

static int op_de_clean(const Func *f, const Op *o)
{
    if (bc_inplace_clean(f, o)) return 1;
    int dw = (o->dst >= 0 && o->dst < f->n_vregs)
           ? f->vregs[o->dst].width : 0;
    /* Word DE-home: the accumulate and the home's own `ld de,K` init both
       re-establish DE = home; everything else that is DE-clean for the byte
       home (it touches A/HL/BC, never DE) is equally clean here. */
    if (g_hc.home_is_word) {
        if (is_word_accumulate(f, o)) return 1;
        if (op_is_fused_dec_and_sub(f, o)) return 1;
        if (fused_dec_and_sub(f, o) != NULL) return 1;
        if (pair_mov_shape_ok(f, o) || pair_sub_home_shape_ok(f, o)) return 1;
        if (g_hc.branch_test_kind != 0 && cmp_pair_bytewise_shape_ok(f, o)) return 1;
        if (o->kind == IR_LD_IMM && o->dst == g_hc.func_whome) return 1;
        if (o->kind == IR_LD_SYM && o->dst == g_hc.func_whome && f->de_home_is_ptr
            && !opt_disabled("de-ptr-init"))
            return 1;
        if (o->kind == IR_LEA && o->dst == g_hc.func_whome && f->de_home_is_ptr
            && !opt_disabled("de-ptr-lea"))
            return 1;
        /* A constant into a BC-homed word (`ld bc,K`) never touches DE. */
        if (o->kind == IR_LD_IMM && dw == 2 && o->dst != g_hc.func_whome
            && vreg_in_pr_bc(f, o->dst) && !opt_disabled("declean-ldimm")
            && !(f->vregs[o->dst].flags & IR_VREG_CALL_SPLIT))
            return 1;
        /* A counter that lives in B alone: `dec b` and the latch test read B
           and A only. */
        if (o->kind == IR_DEC && o->dst >= 0 && o->src[0] == o->dst
            && cd_b_counter(f, o->dst))
            return 1;
        if ((o->kind == IR_BR_COND || o->kind == IR_BR_ZERO)
            && o->src[0] >= 0 && cd_b_counter(f, o->src[0]))
            return 1;
        /* A byte held in C or B widened into HL: `ld a,c; ld l,a; ld h,0`. */
        if (o->kind == IR_CONV_ZX && dw == 2 && o->src[0] >= 0
            && f->vregs[o->src[0]].width == 1
            && ir_home_assigned(f, o->dst) == IR_PR_HL
            && (byte_home_phys(f, o->src[0]) == IR_PR_C
                || byte_home_phys(f, o->src[0]) == IR_PR_B
                || (ir_home_assigned(f, o->src[0]) == IR_PR_SPILL
                    && byte_home_phys(f, o->src[0]) == IR_PR_NONE
                    && !(f->vregs[o->src[0]].flags & IR_VREG_NO_SLOT)))
            && !opt_disabled("de-zx-c"))
            return 1;
        /* Step of the home itself (`i++`): `inc de` / `dec de` in place. */
        if ((o->kind == IR_INC || o->kind == IR_DEC) && o->dst == g_hc.func_whome
            && o->src[0] == o->dst && dw == 2 && !opt_disabled("de-home-step"))
            return 1;
        /* Int deref (fp): register/sym base, offset>=-3 (inc/dec hl, no DE
           scratch), no post-step, not far/banked, dst not the home. Loads
           into HL/A with a DE-preserving spill, so DE (the home) survives —
           vs the *p++ word form (loads into DE) and wide/offset forms (DE
           scratch), which stay dirty. */
        if (o->kind == IR_LD_MEM && dw == 2
            && (fp_active(f) || sp_accum_deref_hl_carried(f, o))
            && o->dst != g_hc.func_whome
            && o->mem.post_step == 0 && mem_bank_fn(&o->mem) == NULL
            && o->mem.elem != KIND_CPTR
            && (o->mem.kind == IR_MEM_VREG || o->mem.kind == IR_MEM_SYM)
            && o->mem.offset >= -3)        /* any +offset: emit_pair_add_de_clean */
            return 1;
        /* Counter step (i++/i--): width-2 INC/DEC of a non-home vreg — A/HL
           only, DE survives. (The home itself steps via the accumulate.) In sp
           the counter typically rides a spare index (IX) or BC — `inc ix`/`inc bc`
           are DE-clean; only un-gate those register-resident forms (a slot INC in
           sp needs HL for the value+address and would stage through DE). */
        if ((o->kind == IR_INC || o->kind == IR_DEC) && dw == 2
            && o->dst != g_hc.func_whome
            && (fp_active(f)
                || (g_hc.de_home >= 0 && f->de_home_is_ptr && o->src[0] == o->dst
                    && vreg_in_pr_bc(f, o->dst) && !(f->vregs[o->dst].flags & IR_VREG_CALL_SPLIT)
                    && !opt_disabled("de-ptr-bcstep"))
                || (g_hc.de_home < 0 && f->vreg_to_phys
                    && ((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N() || c_cpu == CPU_Z180 || IS_EZ80() || IS_808x())
                    && (vreg_in_pr_bc(f, o->dst)
                        || vreg_in_idx2(f, o->dst)))))
            return 1;
        /* Counter step of a register-homed value (BC or a spare index)
           inside a general word DE-home region: `inc bc` / `inc ix` touches
           only that pair, so DE keeps its home (same as the word-acc case). */
        if ((o->kind == IR_INC || o->kind == IR_DEC) && dw == 2
            && o->dst != g_hc.func_whome && g_hc.de_home >= 0
            && g_hc.home_is_word && !f->de_home_is_ptr
            && o->src[0] == o->dst && f->vreg_to_phys
            && ((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N() || c_cpu == CPU_Z180
                || IS_EZ80() || IS_808x())
            && !opt_disabled("declean-inc-bc")
            && ((vreg_in_pr_bc(f, o->dst)
                 && !(f->vregs[o->dst].flags & IR_VREG_CALL_SPLIT))
                || vreg_in_idx2(f, o->dst)))
            return 1;
        /* In-place transform of the accumulator (`v = s & K`; `a[i] = v`): the
           const-mask ALU and the write-back store are both DE-clean (see the
           predicates above). Lets a reduction loop that writes a function of the
           running sum back to the array keep the sum in DE. */
        if (de_home_clean_bitop_ok(f, o))
            return 1;
        if (de_home_clean_store_ok(f, o))
            return 1;
        /* Masked write-back fused pair: the mask (emitted as nothing) and the
           store (emits the fused DE-clean masked store) — see fused_mask_store_mask. */
        if (o->kind == IR_ST_MEM && fused_mask_store_mask(f, o))
            return 1;
        if (op_is_fused_mask(f, o))
            return 1;
        /* IVSR stepped pointer `bc += k` (PR_BC dst, small const step, dst==src0)
           → `inc bc` chain in gen_add — DE-clean. */
        if (o->kind == IR_ADD && dw == 2 && o->src[1] < 0
            && o->dst == o->src[0] && o->dst != g_hc.func_whome
            && o->imm >= 1                 /* any stride: emit_pair_add_de_clean */
            && vreg_in_pr_bc(f, o->dst))
            return 1;
        /* Small const add `dst = src0 + k` (k<=3): `inc hl` chain + the
           DE-preserving fp slot store — DE-clean, so an element pointer
           stepped in-loop (`p += 2`) doesn't revert the region. fp only (sp
           commit_hl_word clobbers DE). Mirror gen_add's condition EXACTLY. */
        if (o->kind == IR_ADD && dw == 2 && o->src[1] < 0 && fp_active(f)
            && o->dst != g_hc.func_whome && o->imm >= 1 && o->imm <= 3
            && !vreg_in_pr_bc(f, o->dst))
            return 1;
        /* `counter != 0` on a BC counter (see cmp_ne0_bc_shape_ok), branch-fused. */
        if (g_hc.branch_test_kind != 0 && cmp_ne0_bc_shape_ok(f, o))
            return 1;
        if (mov_slot_to_park_ok(f, o)) return 1;
    if (mov_home_to_slot_ok(f, o)) return 1;
        /* DE-clean signed loop test (branch-fused). */
        if ((o->kind == IR_CMP_LT || o->kind == IR_CMP_GE)
            && g_hc.branch_test_kind != 0
            && word_dehome_signed_test_shape_ok(f, o))
            return 1;
        /* Branch-fused int loop test (counter in idx2/BC vs slot, operands not
           the home) lowered by the (ix+d)/idx-half compare fold — A-only, DE
           survives. Covers the word-acc home's i-in-idx2 test. */
        if (g_hc.branch_test_kind != 0 && cmp_ixd_fold_de_clean_ok(f, o))
            return 1;
        /* sp reduction loop test `counter[idx2/BC] REL bound[slot]`: byte-wise
           through A with the bound read via (hl) — DE survives (the fp analog is
           the (ix+d) fold above; sp has no (ix+d)). */
        if (g_hc.branch_test_kind != 0 && sp_dehome_loop_cmp_ok(f, o))
            return 1;
        /* --- General (non-accumulate) DE-home region ops (cur_de_home>=0) --- */
        if (g_hc.de_home >= 0) {
            /* Loop-regalloc walking-pointer home (IR_LOOP_RA): the home is a
               byte pointer in DE. Its own deref (ld a,(de)), store (ld (de),a),
               and step (inc/dec de / POSTSTEP) keep DE = the (stepped) pointer —
               all DE-clean via the gp (de) lowering. A byte deref of ANOTHER
               pointer stays clean via the general switch below (dw==1 → A). */
            if (f->de_home_is_ptr) {
                if (g_hc.branch_test_kind != 0 && ptr_home_cmp_ok(f, o))
                    return 1;
                if ((o->kind == IR_LD_MEM || o->kind == IR_ST_MEM)
                    && o->mem.kind == IR_MEM_VREG
                    && o->mem.base == g_hc.func_whome
                    && o->mem.offset == 0
                    /* A stepped word is read into DE, a wider value into DEHL, and a word
                       that goes to its slot in sp mode is stored through DE. */
                    && !(o->kind == IR_LD_MEM && dw != 1
                         && (dw != 2 || o->mem.post_step != 0
                             || !(fp_active(f) || !vreg_is_spilled(f, o->dst)
                                  || (f->vregs[o->dst].flags & (IR_VREG_NO_SLOT | IR_VREG_DEAD_SPILL)))))
                    && !(o->kind == IR_ST_MEM && o->src[0] >= 0
                         && o->src[0] < f->n_vregs
                         /* A word store even from a narrowed byte value: the
                            destination element is what decides the byte-store
                            path in gen_st_mem, and a word store stages through
                            DE. */
                         && (f->vregs[o->src[0]].width > 1
                             || kind_scalar_width(o->mem.elem) > 1)
                         && !opt_disabled("de-ptr-wstore")))
                    return 1;
                /* Fused byte copy-loop (COPY_STEP_BRZ): the DE home is one of
                   the two stepped pointers (src[0]=source, src[1]=dest). It
                   reads/writes/steps that pointer in DE (`ld a,(de); inc de` or
                   `ld (de),a; inc de`) and the OTHER through BC, byte via A —
                   DE stays = the (stepped) home. Clean only when the home IS one
                   of the pointers (else a slot-backed pointer would use DE as
                   HL/DE scratch). */
                if (o->kind == IR_COPY_STEP_BRZ
                    && (o->src[0] == g_hc.func_whome
                        || o->src[1] == g_hc.func_whome))
                    return 1;
                /* A SECOND walking pointer homed in BC alongside the DE home
                   (strcpy: dst `*d++` in BC, src the DE home). A post-step byte
                   store through it takes the gp `ld (bc),a; inc bc` path
                   (guaranteed for st_step in gen_st_mem) — A + BC only, so DE
                   survives. Restricted to post_step: a plain BC store may take
                   the E-stashing fallback, which would clobber the home. */
                if (o->kind == IR_ST_MEM && o->mem.kind == IR_MEM_VREG
                    && o->mem.offset == 0 && o->mem.post_step != 0
                    && o->mem.base >= 0 && o->mem.base < f->n_vregs
                    && vreg_in_pr_bc(f, o->mem.base)
                    && o->src[0] >= 0 && o->src[0] < f->n_vregs
                    && f->vregs[o->src[0]].width == 1)
                    return 1;
                if ((o->kind == IR_INC || o->kind == IR_DEC)
                    && o->dst == g_hc.func_whome)
                    return 1;
                if (o->kind == IR_POSTSTEP && o->src[0] == g_hc.func_whome)
                    return 1;
                /* Byte compare (`*a == *b`, `*a < *b`): operands reach A via
                   `cp`/slot, never staged into DE. Byte operands only. */
                if (o->kind == IR_CMP_EQ || o->kind == IR_CMP_LT
                    || o->kind == IR_CMP_ULT) {
                    int s0 = o->src[0], s1 = o->src[1];
                    int w0 = (s0 >= 0 && s0 < f->n_vregs) ? f->vregs[s0].width : 2;
                    int w1 = (s1 >= 0 && s1 < f->n_vregs) ? f->vregs[s1].width : 1;
                    if (w0 <= 1 && w1 <= 1) return 1;
                }
            }
            /* Post-stepped byte store of a spilled value through a BC pointer
               (`ld a,<slot>; ld (bc),a; inc bc`): A and HL only, so DE survives.
               A plain store may stage the byte through E, so it stays dirty. */
            if (o->kind == IR_ST_MEM && o->mem.kind == IR_MEM_VREG
                && o->mem.offset == 0
                && o->mem.post_step == 1       /* `ld (bc),a; inc bc`: always via A */
                && mem_bank_fn(&o->mem) == NULL
                && o->mem.base >= 0 && o->mem.base < f->n_vregs
                && vreg_in_pr_bc(f, o->mem.base)
                && o->src[0] >= 0 && o->src[0] < f->n_vregs
                && f->vregs[o->src[0]].width == 1
                && f->vreg_to_phys && ir_home_assigned(f, o->src[0]) == IR_PR_SPILL
                && !opt_disabled("de-bcstore"))
                return 1;
            /* Branch-fused int compare lowered by try_cmp_ixd_fold: reads both
               operands in place through A, never staging one into DE. */
            if (g_hc.branch_test_kind != 0 && cmp_ixd_fold_de_clean_ok(f, o))
                return 1;
            /* RET of a width<=2 value: the return sits in HL, DE untouched, then
               the function leaves — the home need not survive past it. */
            if (o->kind == IR_RET) {
                int rw = (o->src[0] >= 0 && o->src[0] < f->n_vregs)
                       ? f->vregs[o->src[0]].width : 0;
                return rw <= 2;
            }
            /* Word const shift (mid=(lo+hi)>>1): srl h;rr l — HL only, DE clean. A result that goes to a frame slot in
               sp mode is stored by store_hl, which stages through DE (`ex de,hl`) and so destroys the home. */
            if ((o->kind == IR_SHL || o->kind == IR_SHR) && dw == 2
                && o->src[1] < 0 && o->dst != g_hc.func_whome
                && (fp_active(f) || !vreg_is_spilled(f, o->dst)
                    || (f->vregs[o->dst].flags & (IR_VREG_NO_SLOT | IR_VREG_DEAD_SPILL))))
                return 1;
            /* The home shifted by a constant: load_to_hl reads DE (`ld hl,de`),
               the logical shift runs in HL/A (or the z80n barrel shifts DE in
               place), and commit_hl_result's `ex de,hl` re-establishes the
               home. Excluded where the shift helper takes its value in DE
               (808x l_asr_u, vm1), and for the arithmetic variant, whose
               8080/gbz80 paths have their own DE-staged helpers. */
            if (o->kind == IR_SHR && dw == 2 && o->src[1] < 0
                && o->dst == g_hc.func_whome && o->src[0] == g_hc.func_whome
                && !(o->imm & IR_SHR_ARITH)
                && !IS_808x() && !IS_KR580VM1()
                && !opt_disabled("declean-shift-home"))
                return 1;
            /* `dst = other + home` (dst != home): try_de_home_operand_add loads
               other→HL and `add hl,de` — the home in DE survives. */
            if (o->kind == IR_ADD && dw == 2 && o->dst != g_hc.func_whome
                && o->src[0] >= 0 && o->src[1] >= 0
                && (o->src[0] == g_hc.func_whome || o->src[1] == g_hc.func_whome))
                return 1;
            /* A word ADD with an operand in the BC home: the [add-bc] path
               loads the other operand into HL (`load_to_hl` never writes DE),
               `add hl,bc`, then commits — DE holds its home throughout. This is
               the path that exists precisely so a DE accumulator survives the
               add (see gen_add). */
            /* A call-split BC value is only BC-resident inside its span and
               reloads from its slot on a cold belief, which is not the
               [add-bc] path; require a whole-function BC home. */
            if (o->kind == IR_ADD && dw == 2 && !opt_disabled("declean-bcadd")
                && o->src[1] >= 0     /* two-register add; an immediate uses DE */
                && ((o->src[0] >= 0 && vreg_in_pr_bc(f, o->src[0])
                     && !(f->vregs[o->src[0]].flags & IR_VREG_CALL_SPLIT))
                    || (vreg_in_pr_bc(f, o->src[1])
                        && !(f->vregs[o->src[1]].flags & IR_VREG_CALL_SPLIT))))
                return 1;
            /* Indexed word deref address `base + (idx<<k)` via ld hl,base;add hl,bc. */
            if (de_home_indexed_add_ok(f, o))
                return 1;
            /* Home-def `home = src0 +/- imm` (try_de_home_def): computes in HL
               then ex de,hl → re-establishes DE = home. */
            if ((o->kind == IR_ADD || o->kind == IR_SUB)
                && o->dst == g_hc.func_whome && o->src[0] >= 0 && o->src[1] < 0
                && o->imm >= 0 && o->imm <= 4)
                return 1;
            /* Byte-wise ALU fold (ADD/SUB/AND/OR/XOR of foldable operands): reads
               in place through A, result to a non-home spill — DE-clean. */
            if (binop_ixd_fold_de_clean_ok(f, o))
                return 1;
        }
    }
    if (pair_bitop_shape_ok(f, o)) return 1;
    switch (o->kind) {
    case IR_NOP: case IR_BR:
        return 1;
    case IR_POSTSTEP:                 /* pointer self-step: inc bc / inc hl */
        /* With a word DE home, a slot-resident operand is stepped through DE
           (`ld e,(hl); ld d,(hl); dec de`), which destroys the home: only the
           home itself or a BC/index-resident operand is clean. */
        if (g_hc.home_is_word && !opt_disabled("de-poststep")) {
            int x = o->src[0];
            return x >= 0 && (x == g_hc.func_whome || vreg_in_pr_bc(f, x)
                              || vreg_in_idx2(f, x));
        }
        return 1;
    case IR_BR_ZERO: case IR_BR_COND: {
        int s  = o->src[0];
        int sw = (s >= 0 && s < f->n_vregs) ? f->vregs[s].width : 2;
        if (sw <= 1) return 1;        /* byte → `or a`, DE-clean on all CPUs */
        /* The word DE home's own zero test reads d and e through A. */
        if (sw == 2 && g_hc.home_is_word && s == g_hc.func_whome
            && !opt_disabled("home-test-zero"))
            return 1;
        /* The tested word already rides HL (a POSTSTEP result): `ld a,h; or l`
           reads nothing from a slot, so DE survives in sp mode too. */
        if (sw == 2 && g_hc.de_home >= 0 && f->vreg_to_phys
            && ir_home_assigned(f, s) == IR_PR_HL && !opt_disabled("de-poststep"))
            return 1;
        /* word → emit_test_zero's `load_to_hl; ld a,h; or l` (or Rabbit4k
           `test`) — HL+A only, DE untouched. This lets a pointer-chase loop
           (`while (p) { acc += p->f; p = p->next; }`) keep its accumulator in
           DE across the null test. FP ONLY: in sp mode a sibling width-2
           counter op (`while (n--)`) loads the counter into DE (`ld e,(hl);
           ld d,(hl); dec de; … ex de,hl`), clobbering the home — and the
           accumulate's `ex de,hl` (`xchg` on 808x) isn't available on gbz80.
           fp keeps such counter ops in (ix+d) (HL-only), so DE survives. */
        return sw == 2 && fp_active(f)
            && ((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N() || c_cpu == CPU_Z180
                || IS_EZ80() || IS_808x() || IS_RABBIT() || IS_KC160());
    }
    case IR_AND: case IR_OR: case IR_XOR: case IR_ADD: case IR_SUB:
    case IR_RSUB: case IR_INC: case IR_DEC: case IR_NOT: case IR_NEG:
    case IR_MOV: case IR_LD_IMM:
        return dw == 1;               /* byte result computed in A */
    case IR_SHL: case IR_SHR:
        return dw == 1 && o->src[1] < 0;  /* const-count byte shift only */
    case IR_SHL_CXOR:
        /* byte in A, or `sla r` on a resident home; a word held in BC shifts in place there
           (or in HL across a region), and neither touches DE */
        return dw == 1
            || (dw == 2 && o->dst == o->src[0] && CPU_HAS_CB_SHIFTS()
                && bc_word_home_ok(f, o->dst) && !opt_disabled("shl-cxor-bc"));
    case IR_CONV_TRUNC: {
        /* width1<-width1 truncation is load_byte_to_a + store_a_byte — an
           A-only byte copy (slot address via HL), never touching DE/E. The
           narrowed `crc ^= *data` idiom lowers to one of these. */
        int sw = (o->src[0] >= 0 && o->src[0] < f->n_vregs)
               ? f->vregs[o->src[0]].width : 2;
        if (dw == 1 && sw == 2 && g_hc.de_home >= 0 && f->de_home_is_ptr
            && o->src[0] >= 0 && vreg_in_pr_bc(f, o->src[0])
            && !opt_disabled("de-ptr-trunc-store"))
            return 1;     /* A and HL only, or fused into `ld a,c; ld (de),a` */
        return dw == 1 && sw == 1;
    }
    case IR_LD_MEM:
        if (dw != 1) return 0;
        /* `*p++` / `*p--` through a pointer that is not in a register: the
           stepped pointer goes back to its slot with store_hl, whose contract is DE = value,
           so a DE home is overwritten (z80-bench zx0 on the SM83: the copy loop's length in DE
           was replaced by the stepped source pointer). Only a pointer in BC, DE or an index
           register is stepped in place. */
        if (o->mem.post_step != 0 && o->mem.kind == IR_MEM_VREG
            && o->mem.base >= 0 && o->mem.base < f->n_vregs
            && !vreg_in_pr_bc(f, o->mem.base) && !vreg_in_pr_de(f, o->mem.base)
            && !vreg_in_idx2(f, o->mem.base)) {
            /* Except the pointer parked at the top of the stack, which gen_ld_mem steps by
               `pop hl; ld a,(hl); inc hl; push hl` (±1 steps) and never routes through DE.
               Where push/pop are not usable (the SM83) it falls back to store_hl. */
            int tos = (o->mem.post_step == 1 || o->mem.post_step == -1)
                   && ((fp_active(f) && fp_tos_slot(f, o->mem.base))
                       || (!fp_active(f) && tos_pushpop_ok(f) && slot_off(f, o->mem.base) == 0));
            if (!tos) return 0;
        }
        /* A displacement outside the inc/dec range is added through DE
           (`ld de,K; add hl,de`, or the 8085 LDHI form), clobbering a D/E
           byte home; home_clobber must flush it before this op. */
        if (o->mem.kind == IR_MEM_VREG
            && (o->mem.offset > 3 || o->mem.offset < -3))
            return 0;
        return 1;                     /* byte deref → A */
    case IR_CMP_ULT: case IR_CMP_UGE:
        /* byte-wise loop test: A-only, DE-clean — BC-vs-slot or slot-vs-slot */
        return cmp_bytewise_ok(f, o) || cmp_bytewise_mem_ok(f, o)
            || (g_hc.branch_test_kind != 0 && cmpk_imm_shape_ok(f, o));
    case IR_CMP_LT: case IR_CMP_GE:
        /* Signed X REL 0 sign-bit test (gen_cmp_lt_ge fastpath): branch-fused,
           loads the top byte + `add a,a` — A/HL only for width<=2, so DE (the
           byte home) survives. width4 uses load_to_dehl (DE scratch) → dirty. */
        if (o->src[1] == -1 && o->imm == 0 && g_hc.branch_test_kind != 0) {
            int sw = (o->src[0] >= 0 && o->src[0] < f->n_vregs)
                   ? f->vregs[o->src[0]].width : 4;
            return sw <= 2;
        }
        return g_hc.branch_test_kind != 0 && cmpk_imm_shape_ok(f, o);
    default:
        return 0;                     /* assume DE-clobbering */
    }
}

/* DE-cleanliness for the STATIC home-region analysis (runs before lowering, so
   cur_branch_test_kind is unset). Recognises the fused byte-wise loop test
   structurally — a CMP_ULT/UGE consumed by the immediately-following branch,
   and that branch itself — both of which lower to the A+BC-only
   `ld a,c; sub mem; ld a,b; sbc a,mem; jp` form. Everything else defers to
   the runtime op_de_clean. */

/* The byte-wise signed form loses on the 8085, whose native 16-bit subtract
   makes the `sbc hl,de` route the same size or smaller. */
static int cmpk_signed_enabled(void)
{
    return !opt_disabled("cmp-k-signed") && !IS_8085();
}

/* Unsigned word compare against a constant, branch-fused, read in place
   byte-wise through A (`ld a,lo; sub K; ld a,hi; sbc a,K`): A only, so DE, HL
   and BC all survive. Static mirror of the cmp-k path in gen_cmp. */
static int cmpk_imm_shape_ok(const Func *f, const Op *o)
{
    int sgn = (o->kind == IR_CMP_LT || o->kind == IR_CMP_GE);
    if (o->kind != IR_CMP_ULT && o->kind != IR_CMP_UGE
        && !(sgn && cmpk_signed_enabled()))
        return 0;
    if (o->src[0] < 0 || o->src[1] != -1 || o->imm_sym) return 0;
    if (o->src[0] >= f->n_vregs || f->vregs[o->src[0]].width != 2) return 0;
    if (sgn ? (o->imm < -32768 || o->imm > 32767) : (o->imm < 0 || o->imm > 0xffff)) return 0;
    if (sgn && o->imm == 0) return 0;      /* the sign-bit test handles it */
    return cmp_fold_static_class(f, o->src[0]) != 0;
}

static int op_de_clean_static_inner(const Func *f, const BB *bb, int j);

static int op_de_clean_static(const Func *f, const BB *bb, int j)
{
    /* A STATIC proof has no ambient lowering point. It runs before the render
       and walks ops that are not the one being lowered, so `L.ss_cur_g` holds
       whatever the last render left there — and every point query reached from
       here (vreg_in_pr_bc, vreg_in_idx2, and everything op_de_clean calls)
       would answer about that stale op instead of this one.
       Scope the point to "none" for the duration: ir_home_at_op then returns
       the whole-function assignment, which is the honest answer to "can this op
       take the BC form at all". Harmless while homes are whole-function;
       without it, a narrowed home (ADR 0027) makes the proof consult a window
       that has nothing to do with the op under test. */
    int saved_g = L.ss_cur_g;
    L.ss_cur_g = -1;
    int r = op_de_clean_static_inner(f, bb, j);
    L.ss_cur_g = saved_g;
    return r;
}

/* `counter != 0` on a BC word counter, against the constant 0: what countdown
   leaves as a loop test. It lowers to `ld a,b; or c`, or through HL when BC is
   not known to hold it, so only A, HL and the flags change and DE keeps its
   home. The branch on its result is a plain jump. */
static int cmp_ne0_bc_shape_ok(const Func *f, const Op *o)
{
    if (opt_disabled("de-clean-ne0")) return 0;
    if (o->kind != IR_CMP_NE || o->src[1] != -1 || o->imm != 0 || o->imm_sym) return 0;
    if (o->src[0] < 0 || o->src[0] >= f->n_vregs || o->src[0] == g_hc.func_whome)
        return 0;
    if (f->vregs[o->src[0]].width != 2) return 0;
    return vreg_in_pr_bc(f, o->src[0]);
}

/* `b = h` where h is the word DE home and b a frame word: DE is stored straight
   to the slot through HL (`ld hl,off; add hl,sp; ld (hl),e; inc hl; ld (hl),d`),
   the same store word_home_flush emits. DE keeps the home, HL is clobbered. */
static int mov_home_to_slot_ok(const Func *f, const Op *o)
{
    if (opt_disabled("de-clean-homeslot")) return 0;
    if (!g_hc.home_is_word || g_hc.func_whome < 0) return 0;
    if (o->kind != IR_MOV || o->dst < 0 || o->src[0] != g_hc.func_whome) return 0;
    if (o->dst >= f->n_vregs || f->vregs[o->dst].width != 2) return 0;
    if (f->vregs[o->src[0]].width != 2 || fp_active(f)) return 0;
    if (ir_home_assigned(f, o->dst) != IR_PR_SPILL) return 0;
    if (f->vregs[o->dst].flags & (IR_VREG_NO_SLOT | IR_VREG_VOLATILE
                                  | IR_VREG_ADDR_TAKEN))
        return 0;
    /* [de-homeslot-loopread] Only when b is read again inside a loop (fib's
       rotating pair). A b read only after the loop (`j = i` then `return j`,
       m4vcfe) pays a slot store every trip for nothing: without the DE home, BC
       holds the value and b rides HL out of the loop. */
    if (!opt_disabled("de-homeslot-loopread")) {
        int read_in_loop = 0;
        for (int b = 0; b < f->n_bbs && !read_in_loop; b++) {
            const BB *bb = &f->bbs[b];
            if (!bb_in_loop(f, bb)) continue;
            for (int j = 0; j < bb->n_ops && !read_in_loop; j++) {
                int u[16], nu = ir_op_uses(&bb->ops[j], u, 16);
                for (int i = 0; i < nu; i++) if (u[i] == o->dst) read_in_loop = 1;
            }
        }
        if (!read_in_loop) return 0;
    }
    return 1;
}

/* `t = b` where b is a frame word and t is a stack transient (pushed at its def,
   popped at its one use): the slot is read into HL through A and the result is
   pushed. Nothing here touches DE, so a DE home survives it. */
static int mov_slot_to_park_ok(const Func *f, const Op *o)
{
    if (opt_disabled("de-clean-slotpark")) return 0;
    if (o->kind != IR_MOV || o->dst < 0 || o->src[0] < 0) return 0;
    if (o->dst >= f->n_vregs || o->src[0] >= f->n_vregs) return 0;
    if (f->vregs[o->dst].width != 2 || f->vregs[o->src[0]].width != 2) return 0;
    if (o->src[0] == g_hc.func_whome || o->dst == g_hc.func_whome) return 0;
    if (ir_home_assigned(f, o->dst) != IR_PR_STACK) return 0;
    if (ir_home_assigned(f, o->src[0]) != IR_PR_SPILL) return 0;
    return !(f->vregs[o->src[0]].flags & (IR_VREG_NO_SLOT | IR_VREG_VOLATILE));
}

static int op_de_clean_static_inner(const Func *f, const BB *bb, int j)
{
    const Op *o = &bb->ops[j];
    if (bc_inplace_clean(f, o)) return 1;
    if (mov_slot_to_park_ok(f, o)) return 1;
    if (cmp_ne0_bc_shape_ok(f, o) && j + 1 < bb->n_ops) {
        const Op *nxt = &bb->ops[j + 1];
        if ((nxt->kind == IR_BR_ZERO || nxt->kind == IR_BR_COND)
            && nxt->src[0] == o->dst)
            return 1;
    }
    if ((o->kind == IR_BR_ZERO || o->kind == IR_BR_COND) && j > 0
        && bb->ops[j - 1].dst == o->src[0] && cmp_ne0_bc_shape_ok(f, &bb->ops[j - 1]))
        return 1;
    if (cmpk_imm_shape_ok(f, o) && j + 1 < bb->n_ops) {
        const Op *nxt = &bb->ops[j + 1];
        if ((nxt->kind == IR_BR_ZERO || nxt->kind == IR_BR_COND)
            && nxt->src[0] == o->dst)
            return 1;
    }
    if ((o->kind == IR_BR_ZERO || o->kind == IR_BR_COND) && j > 0
        && bb->ops[j - 1].dst == o->src[0] && cmpk_imm_shape_ok(f, &bb->ops[j - 1]))
        return 1;
    if ((o->kind == IR_CMP_ULT || o->kind == IR_CMP_UGE)
        && j + 1 < bb->n_ops) {
        const Op *nxt = &bb->ops[j + 1];
        if ((nxt->kind == IR_BR_ZERO || nxt->kind == IR_BR_COND)
            && nxt->src[0] == o->dst
            && (cmp_bytewise_shape_ok(f, o) || cmp_bytewise_mem_shape_ok(f, o)))
            return 1;
    }
    if (j + 1 < bb->n_ops && cmp_pair_bytewise_shape_ok(f, o)) {
        const Op *nxt = &bb->ops[j + 1];
        if ((nxt->kind == IR_BR_ZERO || nxt->kind == IR_BR_COND)
            && nxt->src[0] == o->dst)
            return 1;
    }
    if (ptr_home_cmp_ok(f, o) && j + 1 < bb->n_ops) {
        const Op *nxt = &bb->ops[j + 1];
        if ((nxt->kind == IR_BR_ZERO || nxt->kind == IR_BR_COND)
            && nxt->src[0] == o->dst)
            return 1;
    }
    /* Word DE-home signed loop test (CMP_LT/GE + the branch on its result):
       both lower to the A/HL-only DE-clean form. cur_branch_test_kind is unset
       here, so match structurally via the shape predicate. */
    if ((o->kind == IR_CMP_LT || o->kind == IR_CMP_GE) && j + 1 < bb->n_ops) {
        const Op *nxt = &bb->ops[j + 1];
        if ((nxt->kind == IR_BR_ZERO || nxt->kind == IR_BR_COND)
            && nxt->src[0] == o->dst
            && word_dehome_signed_test_shape_ok(f, o))
            return 1;
    }
    /* Signed `X REL 0` sign-bit test (CMP_LT/GE vs imm 0 + its branch): the
       fastpath emits `<load top byte>; add a,a; jp` — A/HL only for width<=2,
       so DE survives. Matches the branch-fused shape structurally. */
    if ((o->kind == IR_CMP_LT || o->kind == IR_CMP_GE)
        && o->src[1] == -1 && o->imm == 0 && j + 1 < bb->n_ops) {
        const Op *nxt = &bb->ops[j + 1];
        int sw = (o->src[0] >= 0 && o->src[0] < f->n_vregs)
               ? f->vregs[o->src[0]].width : 4;
        if (sw <= 2 && (nxt->kind == IR_BR_ZERO || nxt->kind == IR_BR_COND)
            && nxt->src[0] == o->dst)
            return 1;
    }
    if ((o->kind == IR_BR_ZERO || o->kind == IR_BR_COND) && j > 0) {
        const Op *prv = &bb->ops[j - 1];
        if ((prv->kind == IR_CMP_ULT || prv->kind == IR_CMP_UGE)
            && prv->dst == o->src[0]
            && (cmp_bytewise_shape_ok(f, prv) || cmp_bytewise_mem_shape_ok(f, prv)))
            return 1;
        if (prv->dst == o->src[0] && cmp_pair_bytewise_shape_ok(f, prv))
            return 1;
        if (prv->dst == o->src[0] && ptr_home_cmp_ok(f, prv))
            return 1;
        if ((prv->kind == IR_CMP_LT || prv->kind == IR_CMP_GE)
            && prv->dst == o->src[0]
            && word_dehome_signed_test_shape_ok(f, prv))
            return 1;
        /* Branch consumed by a fused signed `X REL 0` sign-test (see above):
           the compare emitted the jp and this branch renders nothing. */
        if ((prv->kind == IR_CMP_LT || prv->kind == IR_CMP_GE)
            && prv->src[1] == -1 && prv->imm == 0 && prv->dst == o->src[0]) {
            int sw = (prv->src[0] >= 0 && prv->src[0] < f->n_vregs)
                   ? f->vregs[prv->src[0]].width : 4;
            if (sw <= 2) return 1;
        }
        /* Branch consumed by a general DE-home folded int compare. */
        if ((g_hc.de_home >= 0 || g_hc.home_is_word) && prv->dst == o->src[0]
            && cmp_ixd_fold_de_clean_ok(f, prv))
            return 1;
        /* Branch consumed by the sp reduction loop test (fused compare emitted
           the jp; this branch renders nothing). */
        if (prv->dst == o->src[0] && sp_dehome_loop_cmp_ok(f, prv))
            return 1;
        /* Loop-regalloc pointer DE-home: a branch consuming a byte compare
           (`*a == *b`) that op_de_clean proved clean. The compare/branch
           fuse to `cp`/`sub` + `jp cc` — flags-only, so DE (the resident
           pointer) survives even though the compare's result vreg is a
           width-2 int (which would fail the generic BR width<=1 case). */
        if (g_hc.de_home >= 0 && f->de_home_is_ptr
            && (prv->kind == IR_CMP_EQ || prv->kind == IR_CMP_NE
                || prv->kind == IR_CMP_LT || prv->kind == IR_CMP_ULT)
            && prv->dst == o->src[0] && op_de_clean(f, prv))
            return 1;
    }
    /* Word zero test of the value a POSTSTEP just left in HL (`while (n--)`):
       `ld a,h; or l` touches HL and A only. */
    if (g_hc.de_home >= 0 && j > 0 && !opt_disabled("de-poststep")
        && (o->kind == IR_BR_ZERO || o->kind == IR_BR_COND)
        && bb->ops[j - 1].kind == IR_POSTSTEP
        && bb->ops[j - 1].dst == o->src[0]
        && !(f->vregs[o->src[0]].flags & IR_VREG_CALL_SPLIT))
        return 1;
    /* General DE-home: a branch-fused int compare lowered by try_cmp_ixd_fold
       (recognised structurally — the compare feeds the next branch). */
    if ((g_hc.de_home >= 0 || g_hc.home_is_word) && j + 1 < bb->n_ops
        && cmp_ixd_fold_de_clean_ok(f, o)) {
        const Op *nxt = &bb->ops[j + 1];
        if ((nxt->kind == IR_BR_ZERO || nxt->kind == IR_BR_COND)
            && nxt->src[0] == o->dst)
            return 1;
    }
    /* sp reduction loop test (counter[idx2/BC] REL bound[slot]) + its branch,
       recognised structurally (cur_branch_test_kind unset in the region proof). */
    if (j + 1 < bb->n_ops && sp_dehome_loop_cmp_ok(f, o)) {
        const Op *nxt = &bb->ops[j + 1];
        if ((nxt->kind == IR_BR_ZERO || nxt->kind == IR_BR_COND)
            && nxt->src[0] == o->dst)
            return 1;
    }
    return op_de_clean(f, o);
}

/* Identify a loop the slot-backed byte home stays register-resident across,
   returning its bb-id span [lo,hi] (-1,-1 if none). Conservative — any unmet
   criterion means no region, codegen unchanged:
     - a back-edge defines a loop; span [lo,hi] = union of in-loop BBs;
     - `home` is live-in at the header (lo);
     - EVERY op in [lo..hi] is op_de_clean_static (byte-ALU writes
       re-establish E, all other body ops preserve it).
   The preheader leaves the home in E and no body op clobbers it, so it is in
   E throughout — letting the header ASSERT residency the forward pass can't
   carry in over the back-edge, and suppressing the per-iteration spill. */
/* True iff every op in BBs [lo..hi] is DE-clean and home is live-in at lo. */
static int home_span_valid(const Func *f, int home, int lo, int hi)
{
    const BB *hdr = &f->bbs[lo];
    if (!hdr->live_in || !ir_bitset_get((const BitSet *)hdr->live_in, home)) 
        return 0;
    /* The region must define `home` in-loop: that def re-establishes DE/E =
       home each iteration. A span that merely carries the home through without
       a def (e.g. an outer-loop step block reached from a nested inner loop
       that clobbered DE) is NOT a residency loop — its exit-flush would write
       junk DE, not the home. Require >=1 def of home. */
    int home_def = 0;
    for (int b = lo; b <= hi && !home_def; b++) {
        const BB *bb = &f->bbs[b];
        for (int j = 0; j < bb->n_ops; j++) {
            int defs[8];
            int nd = ir_op_defs(&bb->ops[j], defs, 8);
            for (int k = 0; k < nd; k++)
                if (defs[k] == home) { home_def = 1; break; }
            if (home_def) break;
        }
    }
    if (!home_def) return 0;
    for (int b = lo; b <= hi; b++) {
        const BB *bb = &f->bbs[b];
        for (int j = 0; j < bb->n_ops; j++)
            if (!op_de_clean_static(f, bb, j)) 
                return 0;
    }
    return 1;
}
