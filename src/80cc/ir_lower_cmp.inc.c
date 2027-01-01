/* ir_lower_cmp.inc.c — part of ir_lower.c, #included (single TU). Do not compile standalone. */

/* CPUs whose assembler accepts index-half register access (ld a,iyl / ld a,iyh
   etc.): plain z80, z80n, ez80. NOT z180 (undoc index-half opcodes trap), NOT
   kc160 (z80asm rejects `iyl`/`iyh` as illegal identifiers), Rabbit (no index
   halves), 808x/gbz80 (no index registers). */
/* [cmp-k] Byte-wise width-2 compare against a constant: keeps HL and DE free
   where `sbc hl,de` clobbers both.
   808x/gbz80 already lowered the compare byte-wise but still staged the constant
   into DE via load_binop_operands; the immediate form frees it there too. */

static int cpu_has_index_halves(void)
{
    return (c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N() || IS_EZ80();
}

/* Byte-wise operand fold for an int compare (branch-fused). Reads BOTH operands
   where they already live — register halves, (ix+d) slots, or idx2 halves — and
   subtracts byte-wise through A, so no operand is staged into a pair (`ld
   de,(ix+d); sbc hl,de`) or push/pop'd (idx2). Fires only when at least one
   operand is memory/index (else `sbc hl,de` on two gp pairs is shorter). Gated to
   the 2-op-`ld hl,(ix+d)` CPUs (z80/z80n/z180); ez80/kc160/rabbit load a slot word
   in one instr so gain nothing. idx2-half operands (`sub iyl`) are z80/z80n only
   (z180 traps undocumented index-half ops). Covers LT/LE/GT/GE (all reduced to one
   byte-wise subtract + CF) and EQ/NE. */
static int try_cmp_ixd_fold(FILE *out, const Func *f, const Op *op)
{
    if (g_hc.branch_test_kind == 0) return 0;
    /* The slot-operand forms only gain on the CPUs that load a slot word in two steps; the
       register-pair shape gains everywhere. */
    if (!((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N() || c_cpu == CPU_Z180)
        && !cmp_pair_bytewise_shape_ok(f, op)) return 0;
    /* Fires in BOTH fp and sp mode. In sp there are no (ix+d) slot operands
       (op_is_ixd_slot is fp-gated → cmp_byte_src yields only reg-half / idx-half /
       none), so the fold applies to a compare whose operands are the value/counter
       in idx2 (IX, z80/z80n — z180 excluded by idxhalf_ok) or a gp-pair half:
       `ld a,l; sub ixl; ld a,h; sbc a,ixh` instead of push ix;pop de;sbc hl,de —
       cheaper and DE-clean. A slot operand yields class 0 → the fold defers. */
    /* Reduction word-home (cur_de_home<0) region: word_dehome_signed_test
       handles the i-in-SLOT loop test. For a loop test whose operands are NOT
       the home (e.g. the counter in idx2 / BC vs a slot bound), let the fold
       fire — it reads iyl/iyh/(ix+d)/reg-half through A, never touching DE, so
       the DE-resident accumulator survives. (An operand that IS the home would
       be read from e/d, also DE-clean, but that path is the general DE-home's.) */
    if (g_hc.home_is_word && g_hc.de_home < 0) {
        int hs0 = op->src[0], hs1 = op->src[1];
        if ((hs0 == g_hc.func_whome || hs1 == g_hc.func_whome)
            && !cmp_pair_bytewise_shape_ok(f, op))
            return 0;
    }
    int idxhalf_ok = ((c_cpu == CPU_Z80 || IS_R800()) || IS_Z80N() || IS_EZ80());   /* z180 traps index halves */
    OpKind k = op->kind;
    int s0 = op->src[0], s1 = op->src[1];
    if (s0 < 0 || s1 < 0 || s0 == s1) return 0;
    if (s0 >= f->n_vregs || s1 >= f->n_vregs) return 0;
    if (f->vregs[s0].width != 2 || f->vregs[s1].width != 2) return 0;
    switch (k) {
    case IR_CMP_LT: case IR_CMP_LE: case IR_CMP_GT: case IR_CMP_GE:
    case IR_CMP_ULT: case IR_CMP_ULE: case IR_CMP_UGT: case IR_CMP_UGE:
    case IR_CMP_EQ: case IR_CMP_NE: break;
    default: return 0;
    }
    char s0lo[16], s0hi[16], s1lo[16], s1hi[16];
    int c0 = cmp_byte_src(f, s0, idxhalf_ok, s0lo, s0hi, sizeof s0lo);
    int c1 = cmp_byte_src(f, s1, idxhalf_ok, s1lo, s1hi, sizeof s1lo);
    if (cmp_pair_bytewise_shape_ok(f, op)) {   /* the region proof counted on this form */
        if (c0 == 0 && vreg_in_pr_bc(f, s0)) {
            emit_bc_reload(out, f, s0, 0);
            c0 = cmp_byte_src(f, s0, idxhalf_ok, s0lo, s0hi, sizeof s0lo);
        }
        if (c1 == 0 && vreg_in_pr_bc(f, s1)) {
            emit_bc_reload(out, f, s1, 0);
            c1 = cmp_byte_src(f, s1, idxhalf_ok, s1lo, s1hi, sizeof s1lo);
        }
    }
    if (c0 == 0 || c1 == 0) return 0;          /* an operand not readable in place */
    /* Both in gp pairs: `sbc hl,de` is shorter only when one is already in HL;
       two register pairs would be copied through HL first. */
    if (c0 == 1 && c1 == 1 && !cmp_pair_bytewise_shape_ok(f, op))
        return 0;

    /* Lazy-spill bookkeeping (mirror the load path we replace). Key on how
       cmp_byte_src ACTUALLY read the operand, not on whether it could be a slot:
       a spilled vreg that was cache-served from HL/DE/BC (class 1) is a cacheread,
       NOT a reload — recording it as a reload would keep its (now dead) feeding
       store alive. Only class 2 via a real (ix+d) slot is a genuine reload (idx2
       halves are registers). */
    if (c0 == 2 && op_is_ixd_slot(f, s0)) ss_note_reload(f, s0); else ss_note_cache_read(f, s0);
    if (c1 == 2 && op_is_ixd_slot(f, s1)) ss_note_reload(f, s1); else ss_note_cache_read(f, s1);

    int br_true = (g_hc.branch_test_kind == IR_BR_COND);

    if (k == IR_CMP_EQ || k == IR_CMP_NE) {
        int lbl = L.cmp_label_counter++;
        emit(out, "ld\ta,%s", s0lo);
        emit(out, "sub\t%s", s1lo);
        emit(out, "jr\tnz,L_f%d_cmp_ok_%d", L.func_emit_idx, lbl);   /* low bytes differ */
        emit(out, "ld\ta,%s", s0hi);
        emit(out, "sub\t%s", s1hi);
        fprintf(out, "L_f%d_cmp_ok_%d:\n", L.func_emit_idx, lbl);
        /* Z set iff both bytes equal. */
        int jump_when_eq = (k == IR_CMP_EQ) ? br_true : !br_true;
        emit(out, "jp\t%s,L_f%d_bb_%d", jump_when_eq ? "z" : "nz",
             L.func_emit_idx, L.la.cur_branch_test_label);
        L.rs.a = -1;
        L.la.cur_skip_next_op = 1;
        return 1;
    }

    /* Ordered: reduce all four to one byte-wise subtract M - N; CF = (M < N).
       LT/GE compute src0-src1; GT/LE compute src1-src0 (the `> / <=` forms are
       the strict-less / not-strict-less of the reversed operands). */
    int is_signed  = (k==IR_CMP_LT || k==IR_CMP_LE || k==IR_CMP_GT || k==IR_CMP_GE);
    int swap       = (k==IR_CMP_GT || k==IR_CMP_LE || k==IR_CMP_UGT || k==IR_CMP_ULE);
    int true_on_cf = (k==IR_CMP_LT || k==IR_CMP_GT || k==IR_CMP_ULT || k==IR_CMP_UGT);
    const char *Mlo, *Mhi, *Nlo, *Nhi;
    if (!swap) { Mlo=s0lo; Mhi=s0hi; Nlo=s1lo; Nhi=s1hi; }   /* src0 - src1 */
    else       { Mlo=s1lo; Mhi=s1hi; Nlo=s0lo; Nhi=s0hi; }   /* src1 - src0 */
    emit(out, "ld\ta,%s", Mlo);
    emit(out, "sub\t%s", Nlo);
    emit(out, "ld\ta,%s", Mhi);
    emit(out, "sbc\ta,%s", Nhi);
    if (is_signed) {                            /* S^V → CF = signed (M < N) */
        int lbl = L.cmp_label_counter++;
        emit(out, "jp\tpo,L_f%d_cmp_ok_%d", L.func_emit_idx, lbl);
        emit(out, "xor\t0x80");
        fprintf(out, "L_f%d_cmp_ok_%d:\n", L.func_emit_idx, lbl);
        emit(out, "rla");
    }
    int want_cf = (true_on_cf == br_true);
    emit(out, "jp\t%s,L_f%d_bb_%d", want_cf ? "c" : "nc",
         L.func_emit_idx, L.la.cur_branch_test_label);
    L.rs.a = -1;
    L.la.cur_skip_next_op = 1;
    return 1;
}

/* Read an operand byte into A. An alt-bank byte needs `exx` around the read (A
   and the flags survive exx); a main byte (HL half) reads directly. */
static void exx_read_to_a(FILE *out, int is_alt, const char *half)
{
    if (is_alt) { emit(out, "exx"); emit(out, "ld\ta,%s", half); emit(out, "exx"); }
    else        { emit(out, "ld\ta,%s", half); }
}
/* Apply `sub `/`sbc a,` against an operand byte, exx-wrapped if it is alt. */
static void exx_alu_a(FILE *out, int is_alt, const char *mn, const char *half)
{
    if (is_alt) { emit(out, "exx"); emit(out, "%s%s", mn, half); emit(out, "exx"); }
    else        { emit(out, "%s%s", mn, half); }
}

/* Branch-fused compare with exactly ONE operand in the exx/alt bank (a read-only
   loop-invariant). Bridges through A: read one operand's byte into A (exx-wrapped
   if it is the alt operand), subtract the other's byte (likewise). A and the
   flags survive `exx`, so no operand is materialised and DE/HL/BC stay free.
   Reduces to the (ix+d) fold's M-N model (CF = M<N, S^V for signed). Returns 1
   if it emitted the fused compare + branch. */
static int try_exx_compare(FILE *out, Func *f, const Op *op)
{
    if (g_hc.branch_test_kind == 0 || f->exx_reg == IR_PR_NONE) return 0;
    OpKind k = op->kind;
    switch (k) {
    case IR_CMP_LT: case IR_CMP_LE: case IR_CMP_GT: case IR_CMP_GE:
    case IR_CMP_ULT: case IR_CMP_ULE: case IR_CMP_UGT: case IR_CMP_UGE:
    case IR_CMP_EQ: case IR_CMP_NE: break;
    default: return 0;
    }
    int s0 = op->src[0], s1 = op->src[1];
    if (s0 < 0 || s1 < 0 || s0 == s1) return 0;
    if (s0 >= f->n_vregs || s1 >= f->n_vregs) return 0;
    if (f->vregs[s0].width != 2 || f->vregs[s1].width != 2) return 0;
    int a0 = vreg_in_exx(f, s0), a1 = vreg_in_exx(f, s1);
    if (a0 == a1) return 0;                     /* exactly one operand in the alt bank */
    int mainv = a0 ? s1 : s0;
    load_to_hl(out, f, mainv);                  /* main operand → HL (l/h) */
    const char *altlo = exx_half_lo(f), *althi = exx_half_hi(f);
    const char *s0lo = a0 ? altlo : "l", *s0hi = a0 ? althi : "h";
    const char *s1lo = a1 ? altlo : "l", *s1hi = a1 ? althi : "h";
    int br_true = (g_hc.branch_test_kind == IR_BR_COND);

    if (k == IR_CMP_EQ || k == IR_CMP_NE) {
        int lbl = L.cmp_label_counter++;
        exx_read_to_a(out, a0, s0lo);
        exx_alu_a(out, a1, "sub\t", s1lo);
        emit(out, "jr\tnz,L_f%d_cmp_ok_%d", L.func_emit_idx, lbl);
        exx_read_to_a(out, a0, s0hi);
        exx_alu_a(out, a1, "sub\t", s1hi);
        fprintf(out, "L_f%d_cmp_ok_%d:\n", L.func_emit_idx, lbl);
        int jump_when_eq = (k == IR_CMP_EQ) ? br_true : !br_true;
        emit(out, "jp\t%s,L_f%d_bb_%d", jump_when_eq ? "z" : "nz",
             L.func_emit_idx, L.la.cur_branch_test_label);
        L.rs.a = -1;
        L.la.cur_skip_next_op = 1;
        return 1;
    }
    int is_signed  = (k==IR_CMP_LT || k==IR_CMP_LE || k==IR_CMP_GT || k==IR_CMP_GE);
    int swap       = (k==IR_CMP_GT || k==IR_CMP_LE || k==IR_CMP_UGT || k==IR_CMP_ULE);
    int true_on_cf = (k==IR_CMP_LT || k==IR_CMP_GT || k==IR_CMP_ULT || k==IR_CMP_UGT);
    int mAlt, nAlt; const char *Mlo,*Mhi,*Nlo,*Nhi;
    if (!swap) { mAlt=a0; Mlo=s0lo; Mhi=s0hi; nAlt=a1; Nlo=s1lo; Nhi=s1hi; }
    else       { mAlt=a1; Mlo=s1lo; Mhi=s1hi; nAlt=a0; Nlo=s0lo; Nhi=s0hi; }
    exx_read_to_a(out, mAlt, Mlo);
    exx_alu_a(out, nAlt, "sub\t", Nlo);
    exx_read_to_a(out, mAlt, Mhi);
    exx_alu_a(out, nAlt, "sbc\ta,", Nhi);
    if (is_signed) {
        int lbl = L.cmp_label_counter++;
        emit(out, "jp\tpo,L_f%d_cmp_ok_%d", L.func_emit_idx, lbl);
        emit(out, "xor\t0x80");
        fprintf(out, "L_f%d_cmp_ok_%d:\n", L.func_emit_idx, lbl);
        emit(out, "rla");
    }
    int want_cf = (true_on_cf == br_true);
    emit(out, "jp\t%s,L_f%d_bb_%d", want_cf ? "c" : "nc",
         L.func_emit_idx, L.la.cur_branch_test_label);
    L.rs.a = -1;
    L.la.cur_skip_next_op = 1;
    return 1;
}

/* sp reduction loop test `counter REL bound` where the counter is an index-half
   / BC register and the bound is an sp spill slot (see sp_dehome_loop_cmp_ok).
   Address the bound via HL (`ld hl,off; add hl,sp`) and subtract byte-wise
   through A — HL holds the bound address, A does the arithmetic, IX/BC hold the
   counter — so DE (the reduction sum) survives. Reduces to try_cmp_ixd_fold's
   M-N model (CF = M<N, S^V for signed). Returns 1 if emitted. */
static int try_sp_dehome_loop_cmp(FILE *out, Func *f, const Op *op)
{
    if (g_hc.branch_test_kind == 0) return 0;
    if (!sp_dehome_loop_cmp_ok(f, op)) return 0;
    int s0 = op->src[0], s1 = op->src[1];
    char r_lo[16], r_hi[16];
    int regv, slotv;
    if (sp_cmp_reghalf(f, s0, r_lo, r_hi, sizeof r_lo) && sp_cmp_slot(f, s1)) {
        regv = s0; slotv = s1;
    } else {
        sp_cmp_reghalf(f, s1, r_lo, r_hi, sizeof r_lo);
        regv = s1; slotv = s0;
    }
    OpKind k = op->kind;
    int is_signed  = (k==IR_CMP_LT || k==IR_CMP_LE || k==IR_CMP_GT || k==IR_CMP_GE);
    int swap       = (k==IR_CMP_GT || k==IR_CMP_LE || k==IR_CMP_UGT || k==IR_CMP_ULE);
    int true_on_cf = (k==IR_CMP_LT || k==IR_CMP_GT || k==IR_CMP_ULT || k==IR_CMP_UGT);
    /* M-N: !swap → M=src0,N=src1; swap → M=src1,N=src0. Which side is the reg. */
    int m_is_reg = swap ? (regv == s1) : (regv == s0);
    ss_note_reload(f, slotv);          /* bound read from its slot via (hl) */
    ss_note_cache_read(f, regv);
    emit(out, "ld\thl,%d", slot_off(f, slotv) + L.cur_sp_adjust);
    emit(out, "add\thl,sp");           /* HL = &bound (DE preserved) */
    if (m_is_reg) {                    /* M = counter reg, N = bound slot */
        emit(out, "ld\ta,%s", r_lo);
        emit(out, "sub\t(hl)");
        emit(out, "inc\thl");
        emit(out, "ld\ta,%s", r_hi);
        emit(out, "sbc\ta,(hl)");
    } else {                           /* M = bound slot, N = counter reg */
        emit(out, "ld\ta,(hl)");
        emit(out, "sub\t%s", r_lo);
        emit(out, "inc\thl");
        emit(out, "ld\ta,(hl)");
        emit(out, "sbc\ta,%s", r_hi);
    }
    if (is_signed) {                   /* S^V → CF = signed (M < N) */
        int lbl = L.cmp_label_counter++;
        emit(out, "jp\tpo,L_f%d_cmp_ok_%d", L.func_emit_idx, lbl);
        emit(out, "xor\t0x80");
        fprintf(out, "L_f%d_cmp_ok_%d:\n", L.func_emit_idx, lbl);
        emit(out, "rla");
    }
    int br_true = (g_hc.branch_test_kind == IR_BR_COND);
    int want_cf = (true_on_cf == br_true);
    emit(out, "jp\t%s,L_f%d_bb_%d", want_cf ? "c" : "nc",
         L.func_emit_idx, L.la.cur_branch_test_label);
    invalidate_hl_cache();             /* HL walked to &bound+1 */
    L.rs.a = -1;
    L.la.cur_skip_next_op = 1;
    return 1;
}

static void emit_dsub_jp(FILE *out, const char *cc)
{
    int bc_live = (L.rs.bc >= 0);
    if (bc_live) emit(out, "push\tbc");
    emit(out, "ld\tc,e");
    emit(out, "ld\tb,d");
    emit(out, "sub\thl,bc");
    if (bc_live) emit(out, "pop\tbc");
    emit(out, "jp\t%s,L_f%d_bb_%d", cc, L.func_emit_idx,
         L.la.cur_branch_test_label);
    invalidate_hl_keep_de();
    if (!bc_live) invalidate_bc_cache();
    L.la.cur_skip_next_op = 1;
}

/* [cmp-byte] Unsigned ordered compare of two width-1 vregs: `ld a,x; cp y`, CF =
   x < y. A width-1 operand is zero-extended, so this is exactly the widened
   16-bit compare, without the two widenings and `sbc hl,de`. GT/LE swap the
   operands. Branch-fused or a 0/1 value. IR_OFF=cmp-byte opts out. */
static int try_cmp_byte_rr(FILE *out, const Func *f, const Op *op)
{
    if (opt_disabled("cmp-byte")) return 0;
    switch (op->kind) {
    case IR_CMP_ULT: case IR_CMP_UGE: case IR_CMP_UGT: case IR_CMP_ULE: break;
    default: return 0;
    }
    int s0 = op->src[0], s1 = op->src[1];
    if (s0 < 0 || s1 < 0 || s0 >= f->n_vregs || s1 >= f->n_vregs) return 0;
    if (f->vregs[s0].width != 1 || f->vregs[s1].width != 1) return 0;
    int swap = (op->kind == IR_CMP_UGT || op->kind == IR_CMP_ULE);
    int cf_true = (op->kind == IR_CMP_ULT || op->kind == IR_CMP_UGT);
    int m = swap ? s1 : s0, n = swap ? s0 : s1;    /* CF = m < n */
    /* n already sits in A and m would evict it: n would take a fresh frame slot
       (store, reload, cp mem), no cheaper than the widened compare. A
       rematerialised operand has no slot, so it stays on this path. */
    if (a_has(n) && !a_has(m) && !byte_remat_of(f, n) && !byte_remat_of(f, m)) {
        /* [cmp-byte-de] The widened compare below spends DE on n anyway; park n
           in E, load m into A and `cp e`. IR_OFF=cmp-byte-de opts out. */
        if (opt_disabled("cmp-byte-de")) return 0;
        load_to_de(out, f, n);
    }
    load_byte_to_a(out, f, m);
    byte_alu_operand(out, f, "cp\t", n);
    if (g_hc.branch_test_kind != 0) {
        int br_true = (g_hc.branch_test_kind == IR_BR_COND);
        emit(out, "jp\t%s,L_f%d_bb_%d", (cf_true == br_true) ? "c" : "nc",
             L.func_emit_idx, L.la.cur_branch_test_label);
        L.la.cur_skip_next_op = 1;
        return 1;
    }
    L.rs.a = -1;
    commit_carry_bool(out, f, op->dst, cf_true);
    return 1;
}

static int gen_cmp_lt_ge(FILE *out, Func *f, const Op *op)
{
    if (try_cmp_byte_rr(out, f, op)) return 0;
    if (g_hc.branch_test_kind != 0 && ptr_home_cmp_ok(f, op)) {
        /* Pointer in DE against a word bound: subtract byte-wise. A constant or
           symbol bound is an immediate; any other bound goes through HL. */
        const Op *rd = (g_hc.remat_def && vreg_is_remat(f, op->src[1])
                        && !opt_disabled("cmp-imm-bound"))
                     ? g_hc.remat_def[op->src[1]] : NULL;
        if (rd && rd->kind == IR_LD_SYM && rd->mem.sym) {
            emit(out, "ld\ta,e");
            const char *pfx = ir_sym_prefix(rd->mem.sym), *nm = ir_sym_name(rd->mem.sym);
            emit(out, "sub\t+((%s%s+%d) & 255)", pfx, nm, rd->mem.offset);
            emit(out, "ld\ta,d");
            emit(out, "sbc\ta,+(((%s%s+%d) >> 8) & 255)", pfx, nm, rd->mem.offset);
        } else if (rd && rd->kind == IR_LD_IMM) {
            unsigned k = (unsigned)rd->imm & 0xffff;
            emit(out, "ld\ta,e");
            emit(out, "sub\t%u", k & 0xff);
            emit(out, "ld\ta,d");
            emit(out, "sbc\ta,%u", k >> 8);
        } else {
            load_to_hl(out, f, op->src[1]);
            emit(out, "ld\ta,e");
            emit(out, "sub\tl");
            emit(out, "ld\ta,d");
            emit(out, "sbc\ta,h");
        }
        int br_true = (g_hc.branch_test_kind == IR_BR_COND);
        int want_carry = ((op->kind == IR_CMP_ULT) == br_true);
        emit(out, "jp\t%s,L_f%d_bb_%d", want_carry ? "c" : "nc",
             L.func_emit_idx, L.la.cur_branch_test_label);
        L.rs.a = -1;                      /* A clobbered; DE keeps the pointer */
        L.la.cur_skip_next_op = 1;
        return 0;
    }
    if (try_sp_dehome_loop_cmp(out, f, op)) return 0;
    if (try_cmp_ixd_fold(out, f, op)) return 0;
    if (try_exx_compare(out, f, op)) return 0;
    int is_signed = (op->kind == IR_CMP_LT || op->kind == IR_CMP_GE);
    int cf_true_long = (op->kind == IR_CMP_ULT || op->kind == IR_CMP_LT);
    /* gbz80 lacks jp po/pe so the inline S^V correction can't run — sign-flip
       the operands instead. (808x lacks the overflow flag but has jp po, which
       works for these compares, so it stays on the jp-po path.) */
    int long_signflip = is_signed && IS_GBZ80();
    /* Signed X REL 0 (branch-fused): the result is X's sign bit alone — no
       subtraction needed. Load X's top byte and `add a,a` → CF = top bit =
       (X < 0). Replaces the 16-bit sbc + S^V correction (and, for a byte
       promoted via CONV_SX, the whole sign-extend-then-compare) with a 2-instr
       sign test. Chiefly `signed char b < 0` / `>= 0`. Any width. */
    if (is_signed && op->src[0] >= 0 && op->src[1] == -1 && op->imm == 0
        && g_hc.branch_test_kind != 0) {
        int w = f->vregs[op->src[0]].width;
        if (w == 1) {
            load_byte_to_a(out, f, op->src[0]);
        } else if (w == 4) {
            load_to_dehl(out, f, op->src[0]);
            emit(out, "ld\ta,d");
        } else {
            load_to_hl(out, f, op->src[0]);
            emit(out, "ld\ta,h");
        }
        emit(out, "add\ta,a");            /* CF = top bit = (X < 0) */
        int br_true = (g_hc.branch_test_kind == IR_BR_COND);
        int want_carry = (cf_true_long == br_true);
        emit(out, "jp\t%s,L_f%d_bb_%d",
             want_carry ? "c" : "nc", L.func_emit_idx, L.la.cur_branch_test_label);
        L.rs.a = -1;                      /* A clobbered; HL/DE/BC untouched */
        L.la.cur_skip_next_op = 1;
        return 0;
    }
    /* UNSIGNED width-2 vs a constant whose LOW BYTE IS ZERO (branch-fused):
       compare the HIGH BYTES only. For K = H*256 and i = ih*256 + il,

           ih <  H  =>  i <= ih*256+255 < (ih+1)*256 <= K   so i < K
           ih == H  =>  i  = H*256 + il >= K                so not i < K
           ih >  H  =>  i > K

       so `i < K` is exactly `ih < H`, and `cp H` leaves CF with the same
       meaning the 16-bit form would. Replaces `ld hl,src / ld de,K / and a /
       sbc hl,de` (4 instructions, 9 bytes) with `ld a,<hi> / cp H` (2
       instructions, 3 bytes). Bound checks against a round constant are the
       common case — rle_encode's `i < 1024` runs this every inner iteration.

       Works in BOTH fp and sp: nothing here addresses a frame slot, and the
       high byte is read from wherever the value already lives. Only `<` and
       `>=` narrow — `i <= K` is `i < K+1`, whose low byte is not zero. */
    if ((op->kind == IR_CMP_ULT || op->kind == IR_CMP_UGE)
        && op->src[0] >= 0 && op->src[1] == -1 && op->imm_sym == NULL
        && g_hc.branch_test_kind != 0
        && f->vregs[op->src[0]].width == 2
        && (op->imm & 0xff) == 0
        && op->imm >= 0x100 && op->imm <= 0xff00) {
        int v0 = op->src[0];
        if (vreg_in_pr_bc(f, v0))       emit(out, "ld\ta,b");
        else if (vreg_is_pr_de(f, v0))  emit(out, "ld\ta,d");
        else if (hl_has(v0))            emit(out, "ld\ta,h");
        else { load_to_hl(out, f, v0);  emit(out, "ld\ta,h"); }
        emit(out, "cp\t%u", (unsigned)((op->imm >> 8) & 0xff));
        int br_true = (g_hc.branch_test_kind == IR_BR_COND);
        int want_carry = (cf_true_long == br_true);
        emit(out, "jp\t%s,L_f%d_bb_%d",
             want_carry ? "c" : "nc", L.func_emit_idx,
             L.la.cur_branch_test_label);
        L.rs.a = -1;                      /* A clobbered; HL/DE/BC untouched */
        L.la.cur_skip_next_op = 1;
        return 0;
    }
    /* A word proven in [0,255] has a zero high byte: `i < K` (K <= 255) is the
       byte compare of its low half. --opt-disable=cmp-hi-zero. */
    if ((op->kind == IR_CMP_ULT || op->kind == IR_CMP_UGE)
        && !opt_disabled("cmp-hi-zero")
        && op->src[0] >= 0 && op->src[1] == -1 && op->imm_sym == NULL
        && g_hc.branch_test_kind != 0
        && f->vregs[op->src[0]].width == 2 && f->vregs[op->src[0]].hi_zero
        && op->imm >= 0 && op->imm <= 255) {
        char klo[16], khi[16];
        int cls = cmp_byte_src(f, op->src[0], cpu_has_index_halves(),
                               klo, khi, sizeof klo);
        if (cls) {
            if (cls == 2 && op_is_ixd_slot(f, op->src[0]))
                ss_note_reload(f, op->src[0]);
            else
                ss_note_cache_read(f, op->src[0]);
            emit(out, "ld\ta,%s", klo);
            emit(out, "cp\t%u", (unsigned)op->imm);
            int br_true = (g_hc.branch_test_kind == IR_BR_COND);
            int want_carry = (cf_true_long == br_true);
            emit(out, "jp\t%s,L_f%d_bb_%d", want_carry ? "c" : "nc",
                 L.func_emit_idx, L.la.cur_branch_test_label);
            L.rs.a = -1;
            L.la.cur_skip_next_op = 1;
            return 0;
        }
    }
    /* Width-2 UNSIGNED vs any CONSTANT, branch-fused, byte-wise through A:
       `ld a,lo; sub K_lo; ld a,hi; sbc a,K_hi` lands CF = unsigned borrow
       (x < K) using ONLY A. Same byte count as `ld de,K; and a; sbc hl,de`, but
       that form DESTROYS HL and occupies DE; this one leaves both free, which is
       what lets a loop-invariant stay resident (sieve's inner loop reloaded `i`
       from the stack every iteration purely because DE was the compare's).
       Reads the operand where it already lives (cmp_byte_src). The low-byte-zero
       case above is shorter still, so it goes first. cmp-k. */
    if ((op->kind == IR_CMP_ULT || op->kind == IR_CMP_UGE
         || (is_signed && cmpk_signed_enabled()))
        && op->src[0] >= 0 && op->src[1] == -1 && op->imm_sym == NULL
        && g_hc.branch_test_kind != 0
        && f->vregs[op->src[0]].width == 2
        && (is_signed ? (op->imm >= -32768 && op->imm <= 32767)
                      : (op->imm >= 0 && op->imm <= 0xffff))) {
        char klo[16], khi[16];
        int cls = cmp_byte_src(f, op->src[0], cpu_has_index_halves(),
                               klo, khi, sizeof klo);
        int loaded = 0;
        /* cmp_byte_src is a PRE-check: it reports where the operand ALREADY
           lives, so an operand still in its frame slot reports nothing.
           Without this path, load_binop_operands would stage the constant into
           DE (`ld de,K` + the same byte-wise subtract off e/d). On 808x/gbz80
           there is no `sbc hl,de` to justify that: bring the operand into HL
           (which the fallback does anyway) and subtract the immediate halves
           directly. 6B/22c against 7B/26c, and DE stays free
           for whatever else wanted it. The already-addressable cases above keep
           priority — they need no load at all. */
        if (!cls && (IS_808x() || IS_GBZ80()
                     || (!IS_8085() && g_hc.func_whome < 0 && g_hc.de_home < 0
                         && !opt_disabled("cmp-k-load")))) {
            load_to_hl(out, f, op->src[0]);
            snprintf(klo, sizeof klo, "l");
            snprintf(khi, sizeof khi, "h");
            cls = 1; loaded = 1;
        }
        if (cls) {
            if (loaded)
                ;                      /* load_to_hl did its own accounting */
            else if (cls == 2 && op_is_ixd_slot(f, op->src[0]))
                ss_note_reload(f, op->src[0]);
            else
                ss_note_cache_read(f, op->src[0]);
            emit(out, "ld\ta,%s", klo);
            emit(out, "sub\t%u", (unsigned)(op->imm & 0xff));
            emit(out, "ld\ta,%s", khi);
            if (is_signed) {
                /* Signed x < K is unsigned (x^0x8000) < (K^0x8000). Flip bit 7 of
                   the high byte keeping the borrow: rla puts bit 7 in CF and the
                   borrow in bit 0, ccf inverts CF, rra restores both. */
                emit(out, "rla");
                emit(out, "ccf");
                emit(out, "rra");
                emit(out, "sbc\ta,%u",
                     (unsigned)((((uint16_t)op->imm >> 8) & 0xff) ^ 0x80));
            } else {
                emit(out, "sbc\ta,%u", (unsigned)(((uint16_t)op->imm >> 8) & 0xff));
            }
            int br_true = (g_hc.branch_test_kind == IR_BR_COND);
            int want_carry = (cf_true_long == br_true);
            emit(out, "jp\t%s,L_f%d_bb_%d", want_carry ? "c" : "nc",
                 L.func_emit_idx, L.la.cur_branch_test_label);
            L.rs.a = -1;              /* A clobbered; HL/DE/BC all survive */
            L.la.cur_skip_next_op = 1;
            return 0;
        }
    }
    /* Signed byte vs const: bias both operands by 0x80 to map [-128,127] onto
       [0,255] order-preservingly, then an unsigned `cp`. `c < K` (signed) iff
       (c^0x80) < (K^0x80) (unsigned). Keeps a signed-char relational as
       `xor 0x80; cp K'` instead of sign-extend + 16-bit sbc. Placed before the
       unsigned byte-const path so a signed operand isn't misread as unsigned
       (imm==0 is already handled by the sign test above). */
    if (is_signed && op->src[0] >= 0 && op->src[1] == -1
        && f->vregs[op->src[0]].width == 1
        && op->imm >= -128 && op->imm <= 127) {
        load_byte_to_a(out, f, op->src[0]);
        emit(out, "xor\t0x80");
        emit(out, "cp\t%u", (unsigned)((op->imm ^ 0x80) & 0xff));
        if (g_hc.branch_test_kind != 0) {
            int br_true = (g_hc.branch_test_kind == IR_BR_COND);
            int want_carry = (cf_true_long == br_true);   /* LT → carry */
            emit(out, "jp\t%s,L_f%d_bb_%d",
                 want_carry ? "c" : "nc", L.func_emit_idx, L.la.cur_branch_test_label);
            L.rs.a = -1;
            L.la.cur_skip_next_op = 1;
            return 0;
        }
        L.rs.a = -1;                        /* the cp above clobbered A */
        commit_carry_bool(out, f, op->dst, cf_true_long);
        return 0;
    }
    /* Byte compare vs small const: a width-1 operand loads zero-extended, so
       the widen+16-bit compare is really UNSIGNED [0,255] vs [0,255] — identical
       to a single `cp K`. Emit that directly for the branch-fused `c REL K`
       (CF = c<K unsigned, matching cf_true_long), dropping the 16-bit sbc.
       Chiefly the range-narrowed loop counter (`i < 16`). */
    if (op->src[0] >= 0 && op->src[1] == -1
        && f->vregs[op->src[0]].width == 1
        && op->imm >= 0 && op->imm <= 255
        && g_hc.branch_test_kind != 0) {
        load_byte_to_a(out, f, op->src[0]);
        emit(out, "cp\t%u", (unsigned)(op->imm & 0xff));
        int br_true = (g_hc.branch_test_kind == IR_BR_COND);
        int want_carry = (cf_true_long == br_true);
        emit(out, "jp\t%s,L_f%d_bb_%d",
             want_carry ? "c" : "nc", L.func_emit_idx, L.la.cur_branch_test_label);
        L.rs.a = -1;                     /* A clobbered; HL/DE/BC untouched */
        L.la.cur_skip_next_op = 1;
        return 0;
    }
    /* Long ordered compare: byte-wise sub/sbc chain. Final sbc leaves
       CF = unsigned borrow (a<b) and A = high byte of result. Signed gets
       the S^V correction inline (`jp po ok; xor 0x80; ok: rla`), like
       signed_result_to_carry but A already holds the high byte. */
    int src0w_lt = (op->src[0] >= 0) ? f->vregs[op->src[0]].width : 0;
    if (src0w_lt == 4) {
        if (long_signflip && op->src[1] == -1) {
            /* gbz80 signed vs const: flip bit31 of src0 and K, then the
               unsigned borrow = signed LT (no S^V correction below). */
            uint32_t k = (uint32_t)op->imm;
            load_to_dehl(out, f, op->src[0]);
            emit(out, "ld\ta,d"); emit(out, "xor\t0x80"); emit(out, "ld\td,a");
            emit(out, "ld\ta,l");
            emit(out, "sub\t%u", (unsigned)(k & 0xff));
            emit(out, "ld\ta,h");
            emit(out, "sbc\ta,%u", (unsigned)((k >> 8) & 0xff));
            emit(out, "ld\ta,e");
            emit(out, "sbc\ta,%u", (unsigned)((k >> 16) & 0xff));
            emit(out, "ld\ta,d");
            emit(out, "sbc\ta,%u", (unsigned)(((k >> 24) & 0xff) ^ 0x80));
        } else if (long_signflip) {
            emit_long_signflip_sub(out, f, op->src[0], op->src[1]);
        } else if (op->src[1] == -1) {
            uint32_t k = (uint32_t)op->imm;
            load_to_dehl(out, f, op->src[0]);
            emit(out, "ld\ta,l");
            emit(out, "sub\t%u", (unsigned)(k & 0xff));
            emit(out, "ld\ta,h");
            emit(out, "sbc\ta,%u", (unsigned)((k >> 8) & 0xff));
            emit(out, "ld\ta,e");
            emit(out, "sbc\ta,%u", (unsigned)((k >> 16) & 0xff));
            emit(out, "ld\ta,d");
            emit(out, "sbc\ta,%u", (unsigned)((k >> 24) & 0xff));
        } else if (fp_active(f) && !L.cur_frameless && !dehl_has(op->src[1])
                   && L.la.cur_stack_long_top != op->src[1]
                   && !long_mem_of(f, op->src[1])
                   && !vreg_in_pr_bc(f, op->src[1])
                   && op->src[0] != op->src[1]
                   && vreg_is_spilled(f, op->src[1])
                   && fp_offset_fits(slot_ix_off(f, op->src[1]))
                   && fp_offset_fits(slot_ix_off(f, op->src[1]) + 3)
                   && !opt_disabled("long-cmp-ixd")) {
            /* RHS read from its frame slot a byte at a time. */
            load_to_dehl(out, f, op->src[0]);
            int ix = slot_ix_off(f, op->src[1]);
            ss_note_reload(f, op->src[1]);
            emit(out, "ld\ta,l");
            emit(out, "sub\t(%s%+d)", frame_reg(), ix);
            emit(out, "ld\ta,h");
            emit(out, "sbc\ta,(%s%+d)", frame_reg(), ix + 1);
            emit(out, "ld\ta,e");
            emit(out, "sbc\ta,(%s%+d)", frame_reg(), ix + 2);
            emit(out, "ld\ta,d");
            emit(out, "sbc\ta,(%s%+d)", frame_reg(), ix + 3);
        } else if (!fp_active(f) && !dehl_has(op->src[1])) {
            load_to_dehl(out, f, op->src[0]);
            int off = slot_sp_off(f, op->src[1]);
            emit(out, "ld\thl,%d", off);
            emit(out, "add\thl,sp");
            emit(out, "ld\ta,c");        /* LHS b0 via BC mirror */
            emit(out, "sub\t(hl)");
            emit(out, "inc\thl");
            emit(out, "ld\ta,b");
            emit(out, "sbc\ta,(hl)");
            emit(out, "inc\thl");
            emit(out, "ld\ta,e");
            emit(out, "sbc\ta,(hl)");
            emit(out, "inc\thl");
            emit(out, "ld\ta,d");
            emit(out, "sbc\ta,(hl)");
        } else if (slot_off(f, op->src[0]) < 0) {
            /* src[0] is register-only (no backing slot — e.g. a CONV_SX result
               that rides DEHL): it can't be reloaded, so load and PUSH it FIRST,
               then bring in src[1]. Computes LHS(stack) - RHS(DEHL) — same A and
               flags as the fallback (which loads src[1] first then reloads
               src[0], evicting the unreloadable operand). */
            load_to_dehl(out, f, op->src[0]);   /* LHS → DEHL (cache hit) */
            emit(out, "push\tde");
            emit(out, "push\thl");
            load_to_dehl_adj(out, f, op->src[1], 4);   /* RHS → DEHL (src[1] has a slot) */
            emit(out, "pop\tbc");        /* BC = LHS low */
            emit(out, "ld\ta,c");
            emit(out, "sub\tl");
            emit(out, "ld\ta,b");
            emit(out, "sbc\ta,h");
            emit(out, "pop\tbc");        /* BC = LHS high */
            emit(out, "ld\ta,c");
            emit(out, "sbc\ta,e");
            emit(out, "ld\ta,b");
            emit(out, "sbc\ta,d");
        } else {
            /* Fallback: stage both via push/pop. */
            load_to_dehl(out, f, op->src[1]);
            emit(out, "push\tde");
            emit(out, "push\thl");
            load_to_dehl_adj(out, f, op->src[0], 4);
            emit(out, "pop\tbc");        /* BC = RHS low */
            emit(out, "ld\ta,l");
            emit(out, "sub\tc");
            emit(out, "ld\ta,h");
            emit(out, "sbc\ta,b");
            emit(out, "pop\tbc");        /* BC = RHS high */
            emit(out, "ld\ta,e");
            emit(out, "sbc\ta,c");
            emit(out, "ld\ta,d");
            emit(out, "sbc\ta,b");
        }
        if (is_signed && !long_signflip) {
            /* A = high byte of result, CF = borrow. Apply the S^V correction
               so CF ends up = signed-LT. (gbz80 sign-flipped above already.) */
            int n = L.cmp_label_counter++;
            emit(out, "jp\tpo,L_f%d_cmp_ok_%d", L.func_emit_idx, n);
            emit(out, "xor\t0x80");
            fprintf(out, "L_f%d_cmp_ok_%d:\n", L.func_emit_idx, n);
            emit(out, "rla");
        }
        invalidate_hl_bc();
        if (g_hc.branch_test_kind != 0) {
            int br_true = (g_hc.branch_test_kind == IR_BR_COND);
            int want_carry = (cf_true_long == br_true);
            const char *cc = want_carry ? "c" : "nc";
            emit(out, "jp\t%s,L_f%d_bb_%d",
                 cc, L.func_emit_idx, L.la.cur_branch_test_label);
            L.la.cur_skip_next_op = 1;
            return 0;
        }
        commit_carry_bool(out, f, op->dst, cf_true_long);
        return 0;
    }
    /* Byte-wise unsigned loop test: LHS in BC, RHS in a slot, branch-fused.
       `ld a,c; sub mem_lo; ld a,b; sbc a,mem_hi` lands CF = unsigned borrow
       (src0<src1) using ONLY A — DE and HL survive, vs `ld de,(slot);
       ld hl,bc; sbc hl,de` which clobbers both. Eligibility = cmp_bytewise_ok. */
    if (cmp_bytewise_ok(f, op)) {
        int s0 = op->src[0], s1 = op->src[1];
        /* The bytes are read from c and b. A ranged (CALL_SPLIT) home owns BC
           only inside its span, so on a block boundary where the belief went
           cold (a loop header, whose back edge is not lowered yet) BC holds
           something else and has to be reloaded from the slot first. A
           whole-function home is always there. */
        if ((f->vregs[s0].flags & IR_VREG_CALL_SPLIT) && !bc_has(s0))
            emit_bc_reload(out, f, s0, 0);
        if (fp_active(f)) {
            int ix = slot_ix_off(f, s1);
            emit(out, "ld\ta,c");
            emit(out, "sub\t(%s%+d)", frame_reg(), ix);
            emit(out, "ld\ta,b");
            emit(out, "sbc\ta,(%s%+d)", frame_reg(), ix + 1);
        } else {
            int off = slot_sp_off(f, s1);
            if (hlpin.on && cur_bb && cur_bb->id == hlpin.cmp_bb && cur_op_idx == hlpin.cmp_j
                && s1 == hlpin.bound) {
                /* [hl-pin] the bound is already in HL: the preheader put it there
                   and nothing in the loop writes HL. */
                L.hlpin_exempt = 1;
                emit(out, "ld\ta,c");
                emit(out, "sub\tl");
                emit(out, "ld\ta,b");
                emit(out, "sbc\ta,h");
                L.hlpin_exempt = 0;
                L.hlpin_used = 1;
                invalidate_hl_cache();
            } else if (off == 0 && !opt_disabled("tos-bound-cmp")) {
                /* The bound is the top word of the stack: `pop hl; push hl`
                   puts it in HL, and the subtract is register to register.
                   12 T and 3 bytes under the address walk. */
                emit_sp(out, -2, "pop\thl");
                emit_sp(out, 2, "push\thl");
                emit(out, "ld\ta,c");
                emit(out, "sub\tl");
                emit(out, "ld\ta,b");
                emit(out, "sbc\ta,h");
                invalidate_hl_cache();     /* HL holds the bound, not a vreg */
            } else {
            emit(out, "ld\thl,%d", off);
            emit(out, "add\thl,sp");
            emit(out, "ld\ta,c");
            emit(out, "sub\t(hl)");
            emit(out, "inc\thl");
            emit(out, "ld\ta,b");
            emit(out, "sbc\ta,(hl)");
            invalidate_hl_cache();     /* HL now holds the slot address */
            }
        }
        int br_true = (g_hc.branch_test_kind == IR_BR_COND);
        int want_carry = (cf_true_long == br_true);
        emit(out, "jp\t%s,L_f%d_bb_%d",
             want_carry ? "c" : "nc", L.func_emit_idx, L.la.cur_branch_test_label);
        L.la.cur_skip_next_op = 1;
        return 0;
    }
    /* Slot-vs-slot unsigned loop test, byte-wise through A (fp). CF = unsigned
       borrow (src0 < src1). A-only, so DE/BC/HL all survive — vs two ix
       pair-loads + `sbc hl,de` that clobber DE and HL. = cmp_bytewise_mem_ok. */
    if (cmp_bytewise_mem_ok(f, op)) {
        int s0 = op->src[0], s1 = op->src[1];
        int ix0 = slot_ix_off(f, s0), ix1 = slot_ix_off(f, s1);
        emit(out, "ld\ta,(%s%+d)", frame_reg(), ix0);
        emit(out, "sub\t(%s%+d)", frame_reg(), ix1);
        emit(out, "ld\ta,(%s%+d)", frame_reg(), ix0 + 1);
        emit(out, "sbc\ta,(%s%+d)", frame_reg(), ix1 + 1);
        L.rs.a = -1;                        /* A clobbered; DE/BC/HL untouched */
        int br_true = (g_hc.branch_test_kind == IR_BR_COND);
        int want_carry = (cf_true_long == br_true);
        emit(out, "jp\t%s,L_f%d_bb_%d",
             want_carry ? "c" : "nc", L.func_emit_idx, L.la.cur_branch_test_label);
        L.la.cur_skip_next_op = 1;
        return 0;
    }
    /* Word DE-home DE-clean signed loop test (fp): RHS (n) → HL, then subtract
       LHS (i) byte-wise reading i from its ix-slot. A/HL only, so DE (the
       resident sum) survives — letting compute_home_region admit the loop. */
    if (word_dehome_signed_test_shape_ok(f, op) && g_hc.branch_test_kind != 0) {
        int s0 = op->src[0];
        int ix = slot_ix_off(f, s0);
        load_to_hl(out, f, op->src[1]);          /* HL = n (DE-clean in fp) */
        emit(out, "ld\ta,(%s%+d)", frame_reg(), ix);
        emit(out, "sub\tl");                     /* i_lo - n_lo */
        emit(out, "ld\ta,(%s%+d)", frame_reg(), ix + 1);
        emit(out, "sbc\ta,h");                   /* A=hi(i-n), P/V=ovf, CF=borrow */
        int lbl = L.cmp_label_counter++;
        emit(out, "jp\tpo,L_f%d_cmp_ok_%d", L.func_emit_idx, lbl);
        emit(out, "xor\t0x80");
        fprintf(out, "L_f%d_cmp_ok_%d:\n", L.func_emit_idx, lbl);
        emit(out, "rla");                        /* CF = signed (i < n) */
        int br_true = (g_hc.branch_test_kind == IR_BR_COND);
        int want_carry = (cf_true_long == br_true);
        emit(out, "jp\t%s,L_f%d_bb_%d",
             want_carry ? "c" : "nc", L.func_emit_idx, L.la.cur_branch_test_label);
        L.rs.a = -1;                         /* A clobbered; HL=n, DE=home kept */
        L.la.cur_skip_next_op = 1;
        return 0;
    }
    /* Signed byte-wise compare, LHS in an index register (idx2-resident
       counter), RHS in ix-addressable memory (a slot or PARAM_IN_PLACE param),
       branch-fused. Reads the index halves through A —
       `ld a,iyl; sub (ix+d); ld a,iyh; sbc a,(ix+d+1)` + the S^V correction —
       A-only, so HL/DE/BC and the index reg all survive, replacing the
       `push iy; pop hl; sbc hl,de` materialize-then-subtract (the queen `safe`
       `i < col` shape). z80/z80n/ez80/kc160 only (index halves) + fp mode. */
    if (is_signed && !long_signflip && g_hc.branch_test_kind != 0
        && fp_active(f) && cpu_has_index_halves()
        && op->src[0] >= 0 && op->src[1] >= 0
        && f->vregs[op->src[0]].width == 2 && f->vregs[op->src[1]].width == 2
        && vreg_in_idx2(f, op->src[0])
        && vreg_is_spilled(f, op->src[1])
        && slot_off(f, op->src[1]) >= 0
        && !hl_has(op->src[1]) && !de_has(op->src[1]) && !bc_has(op->src[1])) {
        int ix = slot_ix_off(f, op->src[1]);
        if (fp_offset_fits(ix) && fp_offset_fits(ix + 1)) {
            const char *ir = vreg_idx_name(f, op->src[0]);
            char il[8], ih[8];
            snprintf(il, sizeof il, "%sl", ir);
            snprintf(ih, sizeof ih, "%sh", ir);
            emit(out, "ld\ta,%s", il);
            emit(out, "sub\t(%s%+d)", frame_reg(), ix);
            emit(out, "ld\ta,%s", ih);
            emit(out, "sbc\ta,(%s%+d)", frame_reg(), ix + 1);
            int lbl = L.cmp_label_counter++;
            emit(out, "jp\tpo,L_f%d_cmp_ok_%d", L.func_emit_idx, lbl);
            emit(out, "xor\t0x80");
            fprintf(out, "L_f%d_cmp_ok_%d:\n", L.func_emit_idx, lbl);
            emit(out, "rla");                    /* CF = signed (src0 < src1) */
            int br_true = (g_hc.branch_test_kind == IR_BR_COND);
            int want_carry = (cf_true_long == br_true);
            emit(out, "jp\t%s,L_f%d_bb_%d", want_carry ? "c" : "nc",
                 L.func_emit_idx, L.la.cur_branch_test_label);
            L.rs.a = -1;                 /* A clobbered; HL/DE/BC/idx untouched */
            L.la.cur_skip_next_op = 1;
            return 0;
        }
    }
    /* [dsub-bc] 8085, an operand already in BC: DSUB takes it where it is.
       RHS in BC: HL=src0, `sub hl,bc`, K = src0<src1.
       LHS in BC: HL=src1, `sub hl,bc` gives src1-src0, and src0<src1 is
       false exactly on K or Z; taken only when the branch jumps on that
       side (two jumps, no local label). */
    if (IS_8085() && is_signed && g_hc.branch_test_kind != 0
        && op->src[0] >= 0 && op->src[1] >= 0
        && f->vregs[op->src[0]].width == 2 && f->vregs[op->src[1]].width == 2
        && L.pending_spill_v < 0 && !opt_disabled("dsub-bc")) {
        int br_true = (g_hc.branch_test_kind == IR_BR_COND);
        int want = (cf_true_long == br_true);      /* jump when src0<src1 */
        if (bc_has(op->src[1]) && !bc_has(op->src[0])) {
            ss_note_cache_read(f, op->src[1]);
            load_to_hl(out, f, op->src[0]);
            emit(out, "sub\thl,bc");
            emit(out, "jp\t%s,L_f%d_bb_%d", want ? "k" : "nk",
                 L.func_emit_idx, L.la.cur_branch_test_label);
            invalidate_hl_cache();
            L.la.cur_skip_next_op = 1;
            return 0;
        }
        if (bc_has(op->src[0]) && !bc_has(op->src[1]) && !want) {
            ss_note_cache_read(f, op->src[0]);
            load_to_hl(out, f, op->src[1]);
            emit(out, "sub\thl,bc");
            emit(out, "jp\tk,L_f%d_bb_%d", L.func_emit_idx,
                 L.la.cur_branch_test_label);
            emit(out, "jp\tz,L_f%d_bb_%d", L.func_emit_idx,
                 L.la.cur_branch_test_label);
            invalidate_hl_cache();
            L.la.cur_skip_next_op = 1;
            return 0;
        }
    }
    load_binop_operands(out, f, op);   /* HL=src0, DE=src1 */
    /* 8085 DSUB + jp k/nk: fuse the compare into the branch. `sub hl,bc`
       (BC=src1) sets K=signed(src0<src1) and CF=unsigned borrow in one byte,
       replacing the sign-flip + byte-wise sub. Branch-fused path only: K has
       no register form and is only valid right after DSUB. DSUB needs the RHS
       in BC; when BC is live, push/pop around it — `pop bc` restores BC and
       leaves flags (incl. K) untouched (only `pop af` reloads flags), so the
       jump still sees the DSUB result. 6 bytes (BC free) / 8 (BC live), both
       beating the 15-byte sign-flip + byte-sub. Signed only: unsigned's
       byte-wise sub/sbc is already cheap, so DSUB+push/pop would only add
       stack traffic. */
    if ((IS_8085()) && is_signed
        && g_hc.branch_test_kind != 0) {
        int br_true = (g_hc.branch_test_kind == IR_BR_COND);
        int want = (cf_true_long == br_true);
        const char *cc = want ? "k" : "nk";
        emit_dsub_jp(out, cc);
        return 0;
    }
    int sflip_lt = signed_cmp_signflip(out, f, is_signed);
    int cmp_kept_hl = 0;               /* the compare left HL/A untouched */
    int sbc_hl = 0;                    /* the difference is in HL */
    if (!(IS_808x() || IS_GBZ80())) {
        emit(out, "and\ta");
        emit(out, "sbc\thl,de");
        sbc_hl = 1;
    } else if (CPU_HAS_CP_HL_DE()) {
        /* VM1 DCMP: HL-DE into the flags in ONE byte, landing the same CF
           (unsigned borrow = src0<src1) as the four-instruction byte-wise
           sequence below - and it writes no register at all, where that
           sequence eats A and the z80's `sbc hl,de` eats HL. A sign flip
           rewrote H, so only an unflipped compare may keep the HL belief. */
        emit(out, "cp\thl,de");
        cmp_kept_hl = !sflip_lt;
    } else {
        /* No usable native 16-bit sbc: 8080 expands `sbc hl,de` to a slow
           helper call, gbz80 lacks it. Byte-wise sub/sbc lands the same CF
           (unsigned borrow = src0<src1); signed already sign-flipped above
           (sflip_lt=1), so CF is the signed answer directly, no correction. */
        emit(out, "ld\ta,l");
        emit(out, "sub\te");
        emit(out, "ld\ta,h");
        emit(out, "sbc\ta,d");
    }
    if (is_signed && !sflip_lt) {
        /* No overflow possible: the sign of HL is the answer. */
        if (sbc_hl && ir_cmp_diff_fits(f, op)) emit(out, "add\thl,hl");
        else signed_result_to_carry(out);
    }
    int cf_true = cf_true_long;
    if (g_hc.branch_test_kind != 0) {
        const char *cc;
        int br_true = (g_hc.branch_test_kind == IR_BR_COND);
        int want_carry = (cf_true == br_true);
        cc = want_carry ? "c" : "nc";
        emit(out, "jp\t%s,L_f%d_bb_%d",
             cc, L.func_emit_idx, L.la.cur_branch_test_label);
        /* `sbc hl,de` clobbered HL but preserved DE — keep cache. A VM1 `cp
           hl,de` left HL alone, so a chained compare of the same value
           reloads nothing. */
        if (!cmp_kept_hl) invalidate_hl_keep_de();
        L.la.cur_skip_next_op = 1;
        return 0;
    }
    commit_carry_bool(out, f, op->dst, cf_true);
    return 0;
}

/* Operand load for the GT/LE swap-subtraction: DE = src[0], HL = src[1]
   (mirror of load_binop_operands, which yields HL=src0/DE=src1). The swap
   lets `HL-DE` compute src1-src0 so CF=borrow means src0>src1. Mirrors
   load_binop_operands branch-for-branch with the roles exchanged so every
   cache/spill case is safe — crucially, a DE-resident src[1] must not be
   evicted then reloaded from a slot it never had (slot_off returns the -1
   sentinel → `ld hl,-1; add hl,sp` reads below the frame). Const RHS never
   reaches here (canonicalized to LT/GE), so src[1] is always a real vreg. */
static void load_cmp_swap_operands(FILE *out, const Func *f, const Op *op)
{
    if (hl_has(op->src[1])) {
        /* src1 already in HL (its target). Load src0 into DE, keeping HL. */
        ss_note_cache_read(f, op->src[1]);
        load_to_de_preserve_hl(out, f, op->src[0]);
        cache_de(op->src[0]);
        return;
    }
    if (hl_has(op->src[0])) {
        /* src0 in HL but wanted in DE. If it's the pending spill, flush it
           (store_hl leaves it in DE, the swap's intent). Else ex de,hl. */
        ss_note_cache_read(f, op->src[0]);
        if (L.lazy_spill_on && L.pending_spill_v == op->src[0]) {
            pending_spill_flush();
            cache_de(op->src[0]);
            load_to_hl(out, f, op->src[1]);
            return;
        }
        emit_ex_de_hl(out);
        swap_hl_de_caches();
        load_to_hl(out, f, op->src[1]);
        return;
    }
    if (de_has(op->src[0])) {
        /* src0 already in DE: just bring src1 into HL (preserves DE). */
        ss_note_cache_read(f, op->src[0]);
        load_to_hl(out, f, op->src[1]);
        return;
    }
    if (de_has(op->src[1])) {
        /* src1 in DE but wanted in HL. An unrelated pending spill in HL
           would be clobbered by store_hl's ex de,hl, so resolve and rebuild;
           otherwise swap src1 into HL and load src0 into DE preserving HL. */
        if (L.lazy_spill_on && L.pending_spill_v >= 0) {
            pending_spill_resolve();
            invalidate_de_cache();
            load_to_de(out, f, op->src[0]);
            cache_de(op->src[0]);
            load_to_hl(out, f, op->src[1]);
            return;
        }
        ss_note_cache_read(f, op->src[1]);
        emit_ex_de_hl(out);
        swap_hl_de_caches();
        load_to_de_preserve_hl(out, f, op->src[0]);
        cache_de(op->src[0]);
        return;
    }
    load_to_de(out, f, op->src[0]);    /* DE = src0; trashes HL */
    cache_de(op->src[0]);
    load_to_hl(out, f, op->src[1]);    /* HL = src1; preserves DE */
}

static int gen_cmp_gt_le(FILE *out, Func *f, const Op *op)
{
    if (try_cmp_byte_rr(out, f, op)) return 0;
    if (try_sp_dehome_loop_cmp(out, f, op)) return 0;
    if (try_cmp_ixd_fold(out, f, op)) return 0;
    if (try_exx_compare(out, f, op)) return 0;
    int is_signed = (op->kind == IR_CMP_GT || op->kind == IR_CMP_LE);
    /* After swap-load, CF=true means src1 < src0 = src0 > src1 → GT/UGT. */
    int cf_true_gt = (op->kind == IR_CMP_UGT || op->kind == IR_CMP_GT);
    int long_signflip = is_signed && IS_GBZ80();   /* see gen_cmp_lt_ge */
    /* Long ordered compare, GT/LE: subtract src[0] from src[1] byte-wise —
       CF=borrow iff src1<src0 iff src0>src1. Const RHS canonicalized to
       LT/GE by ast_opt before reaching IR. */
    int src0w_gt = (op->src[0] >= 0) ? f->vregs[op->src[0]].width : 0;
    if (src0w_gt == 4) {
        if (long_signflip) {
            /* gbz80: minuend=src1, subtrahend=src0 (the swap) — CF = signed
               src1<src0 = src0>src1, no S^V correction below. */
            emit_long_signflip_sub(out, f, op->src[1], op->src[0]);
        } else if (op->src[1] == -1) {
            /* width-4 GT/LE const RHS is canonicalized to GE/LT by ir_build;
               reaching here is the degenerate type-max edge — name the bail. */
            fprintf(stderr, "ir_lower: long %s with const RHS unsupported "
                    "(width-4 GT/LE const should be canonicalized to GE/LT)\n",
                    op->kind == IR_CMP_GT ? "a>K" : "a<=K");
            return -1;
        } else if (!fp_active(f) && !dehl_has(op->src[0])) {
            /* Load src[1] (minuend of the swapped subtraction) into DEHL,
               point HL at &src[0], subtract through (hl). */
            load_to_dehl(out, f, op->src[1]);
            int off = slot_sp_off(f, op->src[0]);
            emit(out, "ld\thl,%d", off);
            emit(out, "add\thl,sp");
            emit(out, "ld\ta,c");
            emit(out, "sub\t(hl)");
            emit(out, "inc\thl");
            emit(out, "ld\ta,b");
            emit(out, "sbc\ta,(hl)");
            emit(out, "inc\thl");
            emit(out, "ld\ta,e");
            emit(out, "sbc\ta,(hl)");
            emit(out, "inc\thl");
            emit(out, "ld\ta,d");
            emit(out, "sbc\ta,(hl)");
        } else {
            load_to_dehl(out, f, op->src[0]);
            emit(out, "push\tde");
            emit(out, "push\thl");
            load_to_dehl_adj(out, f, op->src[1], 4);
            emit(out, "pop\tbc");
            emit(out, "ld\ta,l");
            emit(out, "sub\tc");
            emit(out, "ld\ta,h");
            emit(out, "sbc\ta,b");
            emit(out, "pop\tbc");
            emit(out, "ld\ta,e");
            emit(out, "sbc\ta,c");
            emit(out, "ld\ta,d");
            emit(out, "sbc\ta,b");
        }
        if (is_signed && !long_signflip) {
            int n = L.cmp_label_counter++;
            emit(out, "jp\tpo,L_f%d_cmp_ok_%d", L.func_emit_idx, n);
            emit(out, "xor\t0x80");
            fprintf(out, "L_f%d_cmp_ok_%d:\n", L.func_emit_idx, n);
            emit(out, "rla");
        }
        invalidate_hl_bc();
        if (g_hc.branch_test_kind != 0) {
            int br_true = (g_hc.branch_test_kind == IR_BR_COND);
            int want_carry = (cf_true_gt == br_true);
            const char *cc = want_carry ? "c" : "nc";
            emit(out, "jp\t%s,L_f%d_bb_%d",
                 cc, L.func_emit_idx, L.la.cur_branch_test_label);
            L.la.cur_skip_next_op = 1;
            return 0;
        }
        commit_carry_bool(out, f, op->dst, cf_true_gt);
        return 0;
    }
    /* Swap operand load to reuse the ordering arithmetic (DE=src0, HL=src1). */
    load_cmp_swap_operands(out, f, op);
    /* 8085 DSUB + jp k/nk (see gen_cmp_lt_ge). `sub hl,bc` (BC=src0) computes
       src1-src0, so K=signed(src0>src1)=GT, CF=unsigned borrow. Fused-branch,
       signed only; push/pop a live BC around the subtract. */
    if ((IS_8085()) && is_signed
        && g_hc.branch_test_kind != 0) {
        int br_true = (g_hc.branch_test_kind == IR_BR_COND);
        int want = (cf_true_gt == br_true);
        const char *cc = want ? "k" : "nk";
        emit_dsub_jp(out, cc);
        return 0;
    }
    int sflip_gt = signed_cmp_signflip(out, f, is_signed);
    int cmp_kept_hl = 0;               /* the compare left HL/A untouched */
    int sbc_hl = 0;
    if (!(IS_808x() || IS_GBZ80())) {
        emit(out, "and\ta");
        emit(out, "sbc\thl,de");
        sbc_hl = 1;
    } else if (CPU_HAS_CP_HL_DE()) {
        emit(out, "cp\thl,de");       /* VM1 DCMP, see gen_cmp_lt_ge */
        cmp_kept_hl = !sflip_gt;       /* HL holds src1 here (swap-load) */
    } else {
        /* Byte-wise HL-DE (= src1-src0 after swap-load); CF=borrow iff
           src0>src1. sbc-emulation rationale: see gen_cmp_lt_ge. */
        emit(out, "ld\ta,l");
        emit(out, "sub\te");
        emit(out, "ld\ta,h");
        emit(out, "sbc\ta,d");
    }
    if (is_signed && !sflip_gt) {
        if (sbc_hl && ir_cmp_diff_fits(f, op)) emit(out, "add\thl,hl");
        else signed_result_to_carry(out);
    }
    int cf_true = cf_true_gt;
    if (g_hc.branch_test_kind != 0) {
        int br_true = (g_hc.branch_test_kind == IR_BR_COND);
        int want_carry = (cf_true == br_true);
        const char *cc = want_carry ? "c" : "nc";
        emit(out, "jp\t%s,L_f%d_bb_%d",
             cc, L.func_emit_idx, L.la.cur_branch_test_label);
        if (!cmp_kept_hl) invalidate_hl_keep_de();
        L.la.cur_skip_next_op = 1;
        return 0;
    }
    commit_carry_bool(out, f, op->dst, cf_true);
    return 0;
}

static int gen_cmp_eq_ne(FILE *out, Func *f, const Op *op)
{
    if (try_cmp_ixd_fold(out, f, op)) return 0;
    if (try_exx_compare(out, f, op)) return 0;
    /* Long compare: byte-wise XOR-then-OR chain, Z iff all 4 bytes match. */
    int src0w = (op->src[0] >= 0) ? f->vregs[op->src[0]].width : 0;
    if (src0w == 4) {
        int z_true_long = (op->kind == IR_CMP_EQ);
        if (op->src[1] == -1) {
            /* Const RHS: XOR each DEHL byte against the const byte, OR the
               4 results. Z iff equal. */
            uint32_t k = (uint32_t)op->imm;
            uint8_t b0 = (uint8_t)(k & 0xff);
            uint8_t b1 = (uint8_t)((k >> 8) & 0xff);
            uint8_t b2 = (uint8_t)((k >> 16) & 0xff);
            uint8_t b3 = (uint8_t)((k >> 24) & 0xff);
            load_to_dehl(out, f, op->src[0]);
            emit(out, "ld\ta,l");
            if (b0) emit(out, "xor\t%u", (unsigned)b0);
            emit(out, "ld\tc,a");
            emit(out, "ld\ta,h");
            if (b1) emit(out, "xor\t%u", (unsigned)b1);
            emit(out, "or\tc");
            emit(out, "ld\tc,a");
            emit(out, "ld\ta,e");
            if (b2) emit(out, "xor\t%u", (unsigned)b2);
            emit(out, "or\tc");
            emit(out, "ld\tc,a");
            emit(out, "ld\ta,d");
            if (b3) emit(out, "xor\t%u", (unsigned)b3);
            emit(out, "or\tc");
        } else if (!fp_active(f) && !dehl_has(op->src[1])) {
            /* Var RHS sp-rel: point HL at &RHS, XOR through (hl). */
            load_to_dehl(out, f, op->src[0]);
            int off = slot_sp_off(f, op->src[1]);
            emit(out, "ld\thl,%d", off);
            emit(out, "add\thl,sp");
            emit(out, "ld\ta,c");
            emit(out, "xor\t(hl)");
            emit(out, "ld\tc,a");
            emit(out, "inc\thl");
            emit(out, "ld\ta,b");
            emit(out, "xor\t(hl)");
            emit(out, "or\tc");
            emit(out, "ld\tc,a");
            emit(out, "inc\thl");
            emit(out, "ld\ta,e");
            emit(out, "xor\t(hl)");
            emit(out, "or\tc");
            emit(out, "ld\tc,a");
            emit(out, "inc\thl");
            emit(out, "ld\ta,d");
            emit(out, "xor\t(hl)");
            emit(out, "or\tc");
        } else {
            /* Both operands in registers / FP-mode: stage one, load the other,
               XOR through registers. Push the DEHL-cached operand FIRST — a
               register-only operand has no coherent slot, so loading the other
               would clobber it beyond recovery. XOR/OR is symmetric, so order
               is irrelevant. */
            int pushed = dehl_has(op->src[0]) ? op->src[0] : op->src[1];
            int loaded = (pushed == op->src[0]) ? op->src[1] : op->src[0];
            load_to_dehl(out, f, pushed);
            emit(out, "push\tde");
            emit(out, "push\thl");
            load_to_dehl_adj(out, f, loaded, 4);
            emit(out, "pop\tbc");          /* BC = pushed operand low */
            emit(out, "ld\ta,l");
            emit(out, "xor\tc");
            emit(out, "ld\tc,a");
            emit(out, "ld\ta,h");
            emit(out, "xor\tb");
            emit(out, "or\tc");
            emit(out, "ld\tc,a");
            emit_pop_hl(out);          /* HL = RHS high */
            emit(out, "ld\ta,e");
            emit(out, "xor\tl");
            emit(out, "or\tc");
            emit(out, "ld\tc,a");
            emit(out, "ld\ta,d");
            emit(out, "xor\th");
            emit(out, "or\tc");
        }
        invalidate_hl_bc();
        if (g_hc.branch_test_kind != 0) {
            int br_true = (g_hc.branch_test_kind == IR_BR_COND);
            int want_z = (z_true_long == br_true);
            const char *cc = want_z ? "z" : "nz";
            emit(out, "jp\t%s,L_f%d_bb_%d",
                 cc, L.func_emit_idx, L.la.cur_branch_test_label);
            L.la.cur_skip_next_op = 1;
            return 0;
        }
        commit_flag_bool(out, f, op->dst, z_true_long ? "nz" : "z");
        return 0;
    }
    /* Byte == 0 / != 0 (e.g. `!flags[k]`): test the byte with `or a` (via
       emit_test_zero's width-1 path) rather than widening to 16 bits and
       doing `sbc hl,de`. Only the zero-const RHS shape reaches this. */
    if (src0w == 1 && op->src[1] == -1 && op->imm == 0) {
        int z_true_b = (op->kind == IR_CMP_EQ);
        emit_test_zero(out, f, op->src[0]);
        if (g_hc.branch_test_kind != 0) {
            int br_true = (g_hc.branch_test_kind == IR_BR_COND);
            const char *cc = (z_true_b == br_true) ? "z" : "nz";
            emit(out, "jp\t%s,L_f%d_bb_%d",
                 cc, L.func_emit_idx, L.la.cur_branch_test_label);
            L.la.cur_skip_next_op = 1;
            return 0;
        }
        commit_flag_bool(out, f, op->dst, z_true_b ? "nz" : "z");
        return 0;
    }
    /* Byte == byte / byte == const(0..255): compare in A with `cp`, no 16-bit
       widen. EQ/NE compare the ZERO-extended bytes (the width-2 path below
       widens both with `ld h,0`), so a raw-byte `cp` is exactly equivalent —
       at a fraction of the size/cycles. A byte can't equal a const outside
       [0,255], so those fall through to the (correct) widened path. */
    if (src0w == 1
        && ((op->src[1] == -1 && op->imm >= 0 && op->imm <= 255)
            || (op->src[1] >= 0 && op->src[1] < f->n_vregs
                && f->vregs[op->src[1]].width == 1))) {
        int z_true_b = (op->kind == IR_CMP_EQ);
        int s0 = op->src[0], s1 = op->src[1];
        /* Equality is symmetric — put whichever operand already sits in A
           there, so we don't evict it and reload. */
        if (s1 >= 0 && !a_has(s0) && a_has(s1)) { int t = s0; s0 = s1; s1 = t; }
        load_byte_to_a(out, f, s0);
        if (s1 == -1) emit(out, "cp\t%d", (int)(op->imm & 0xff));
        else          byte_alu_operand(out, f, "cp\t", s1);
        if (g_hc.branch_test_kind != 0) {
            int br_true = (g_hc.branch_test_kind == IR_BR_COND);
            const char *cc = (z_true_b == br_true) ? "z" : "nz";
            emit(out, "jp\t%s,L_f%d_bb_%d",
                 cc, L.func_emit_idx, L.la.cur_branch_test_label);
            L.la.cur_skip_next_op = 1;
            return 0;
        }
        commit_flag_bool(out, f, op->dst, z_true_b ? "nz" : "z");
        return 0;
    }
    /* Equality is sign-independent. Real-ALU CPUs: `or a; sbc hl,de` sets
       Z = equal. gbz80/808x: `sbc hl,de` is an emulated helper call, so XOR
       the halves instead (Z = equal, no helper, no DE load for const RHS). */
    int z_true = (op->kind == IR_CMP_EQ);
    int cmp_hl_holds_src0 = 0;   /* compare left src0 intact in HL (no sbc) */
    if (op->src[1] == -1 && !op->imm_sym && src0w == 2
        && (uint16_t)op->imm == 0xffff && !opt_disabled("cmp-minus1")
        && (g_hc.branch_test_kind != 0 || !IS_RABBIT())) {
        /* x == -1 / != -1: both halves are 0xff exactly when their AND is, so
           `inc a` sets Z. No `ld de,-1`, and HL still holds x. Rabbit's value
           form tests HL, not the flags, so only its branch form qualifies. */
        load_to_hl(out, f, op->src[0]);
        emit(out, "ld\ta,h");
        emit(out, "and\tl");
        emit(out, "inc\ta");
        invalidate_a_cache();
        cmp_hl_holds_src0 = 1;
    } else if (!(IS_808x() || IS_GBZ80())) {
        if (op->src[1] == -1 && op->imm == 0 && !op->imm_sym && src0w == 2) {
            /* x == 0 / x != 0: OR the halves — Z iff HL==0. No `ld de,0; sbc
               hl,de` (the DE load is pure overhead against zero). HL is left
               unchanged (== x == x-0), so the branch-fused and value paths
               below are identical to the sbc form; only A is clobbered. */
            if (!IS_RABBIT() && !hl_has(op->src[0]) && bc_has(op->src[0])
                && !opt_disabled("bc-home-zero")) {
                /* BC holds x: OR its two halves where they are. HL is not
                   loaded, so it does not hold x afterwards. The belief is the
                   test, not the home: several vregs share a BC home in turn.
                   Not on the Rabbit: its value form of the compare reads HL. */
                ss_note_cache_read(f, op->src[0]);
                emit(out, "ld\ta,b");
                emit(out, "or\tc");
                invalidate_a_cache();
            } else {
            load_to_hl(out, f, op->src[0]);
            emit(out, "ld\ta,l");
            emit(out, "or\th");
            invalidate_a_cache();
            cmp_hl_holds_src0 = 1;
            }
        } else if (op->src[1] == -1 && !op->imm_sym && src0w == 2
                   && ((uint16_t)op->imm & 0xff00) == 0
                   && g_hc.branch_test_kind != 0) {
            /* x == K / != K where K fits a byte (high half 0) and the compare
               feeds a branch. `ld a,l; sub K; or h` sets Z iff x==K — no
               `ld de,K`, and HL is left holding x (a following compare of the
               same value reloads nothing). Only the Z flag is consumed here
               (branch-fused), so HL = x rather than the sbc form's x-K is fine
               on every CPU, including Rabbit (its bool hl is value-path only). */
            if (!hl_has(op->src[0]) && bc_has(op->src[0])
                && !opt_disabled("bc-home-cmpk")) {
                /* BC holds x: compare its halves where they are, HL untouched. */
                ss_note_cache_read(f, op->src[0]);
                emit(out, "ld\ta,c");
                emit(out, "sub\t%u", (unsigned)((uint16_t)op->imm & 0xff));
                emit(out, "or\tb");
            } else {
            load_to_hl(out, f, op->src[0]);
            emit(out, "ld\ta,l");
            emit(out, "sub\t%u", (unsigned)((uint16_t)op->imm & 0xff));
            emit(out, "or\th");
            cmp_hl_holds_src0 = 1;
            }
            invalidate_a_cache();
        } else {
            load_binop_operands(out, f, op);
            emit(out, "or\ta");
            emit(out, "sbc\thl,de");
        }
    } else if (op->src[1] == -1 && !op->imm_sym && (uint16_t)op->imm == 0
               && src0w == 2 && !hl_has(op->src[0]) && bc_has(op->src[0])
               && !opt_disabled("bc-home-zero")) {
        /* x == 0 / x != 0 with BC holding x: OR its halves where they are, as on
           the Z80 side above. HL is not loaded, so its belief is untouched. */
        ss_note_cache_read(f, op->src[0]);
        emit(out, "ld\ta,b");
        emit(out, "or\tc");
        invalidate_a_cache();
    } else if (op->src[1] == -1 && !op->imm_sym && src0w == 2
               && ((uint16_t)op->imm & 0xff00) == 0 && g_hc.branch_test_kind != 0
               && !hl_has(op->src[0]) && bc_has(op->src[0])
               && !opt_disabled("bc-home-cmpk")) {
        /* x == K (K a byte) feeding a branch, BC holding x: as on the Z80
           side above. */
        ss_note_cache_read(f, op->src[0]);
        emit(out, "ld\ta,c");
        emit(out, "sub\t%u", (unsigned)((uint16_t)op->imm & 0xff));
        emit(out, "or\tb");
        invalidate_a_cache();
    } else if (op->src[1] == -1 && !op->imm_sym) {
        uint16_t k = (uint16_t)op->imm;
        load_to_hl(out, f, op->src[0]);
        if (k == 0) {
            emit(out, "ld\ta,h");
            emit(out, "or\tl");                 /* Z iff HL==0 */
        } else {
            /* H already holds the high byte to OR in; only rewrite it when
               the const's high byte is nonzero (else OR the original H). */
            if ((k >> 8) & 0xff) {
                emit(out, "ld\ta,h");
                emit(out, "xor\t%u", (unsigned)((k >> 8) & 0xff));
                emit(out, "ld\th,a");
            }
            emit(out, "ld\ta,l");
            if (k & 0xff) emit(out, "xor\t%u", (unsigned)(k & 0xff));
            emit(out, "or\th");                 /* Z iff HL==K */
        }
    } else if (CPU_HAS_CP_HL_DE()) {
        /* VM1 DCMP sets Z on equality with HL intact: one byte against the
           six-instruction XOR chain below, which eats A and rewrites H. */
        load_binop_operands(out, f, op);
        emit(out, "cp\thl,de");
        cmp_hl_holds_src0 = 1;
    } else {
        load_binop_operands(out, f, op);
        emit(out, "ld\ta,h");
        emit(out, "xor\td");
        emit(out, "ld\th,a");
        emit(out, "ld\ta,l");
        emit(out, "xor\te");
        emit(out, "or\th");                     /* Z iff HL==DE */
    }
    if (g_hc.branch_test_kind != 0) {
        int br_true = (g_hc.branch_test_kind == IR_BR_COND);
        int want_z = (z_true == br_true);
        const char *cc = want_z ? "z" : "nz";
        emit(out, "jp\t%s,L_f%d_bb_%d",
             cc, L.func_emit_idx, L.la.cur_branch_test_label);
        /* An sbc leaves HL = x-src1 (garbage) — drop the cache. The byte /
           x==0 forms never touch HL, so on the fall-through HL still holds x:
           keep the cache so a chained compare of the same value reloads nothing. */
        if (!cmp_hl_holds_src0)
            invalidate_hl_keep_de();
        L.la.cur_skip_next_op = 1;
        return 0;
    }
    if (IS_RABBIT()) {
        /* Rabbit: HL = src0-src1. bool hl → 0/1 = NE; for EQ,
           bool hl;dec hl;bool hl inverts it (logical NOT). No flag-skip form
           here, so a byte dst takes the boolean out of L rather than the
           `ld a,0 / skip / inc a` shape — the commit still writes one byte. */
        emit(out, "bool\thl");
        if (z_true) {
            emit(out, "dec\thl");
            emit(out, "bool\thl");
        }
        if (op->dst >= 0 && op->dst < f->n_vregs && f->vregs[op->dst].width == 1) {
            emit(out, "ld\ta,l");
            invalidate_hl_keep_de();       /* `bool hl` overwrote HL */
            commit_a_byte(out, f, op->dst);
            return 0;
        }
        commit_hl_word(out, f, op->dst);
        return 0;
    }
    commit_flag_bool(out, f, op->dst, z_true ? "nz" : "z");
    return 0;
}

static int gen_sar16(FILE *out, Func *f, const Op *op);

/* A = (unsigned char)A >> r, r in 1..7. After a `>>8`-class byte move only one
   byte has data; rotate its surviving bits into place with the SHORTER of
   `rrca`×r / `rlca`×(8-r) (both land the bits identically) then mask off the
   rotated-in wrap-around. Beats r zero-filling shifts once r grows, and every
   CPU has rrca/rlca/and-immediate. */
static void emit_byte_lsr_a(FILE *out, int r, int mask_redundant)
{
    if (r <= 4)
        for (int i = 0; i < r; i++)     emit(out, "rrca");
    else
        for (int i = 0; i < 8 - r; i++) emit(out, "rlca");
    /* [IR_SHRMASK] The caller's own AND already clears every bit the rotate
       wrapped round (its mask lies inside 0xff>>r), so this one is dead. */
    if (!mask_redundant)
        emit(out, "and\t%d", 0xff >> r);
}

/* [shr-inline-808x] Is `>> count` (1..14) inline on a CPU with no right shift?
   Under --opt-code-size only where it is no longer than the helper call. */
static int shr16_inline_808x(int count, int arith)
{
    if (opt_disabled("shr-inline-808x")) return 0;
    if (!c_opt_code_size) return 1;
    return arith ? (count == 7 || count == 8) : (count == 1 || count >= 6);
}

/* HL >>= count (1..7) through A. One or two bits rotate right; more are cheaper
   as A:HL << (8-count), whose top 16 bits are the result. */
static void emit_shr16_hl_via_a(FILE *out, int count, int arith)
{
    if (count <= 2) {
        for (int i = 0; i < count; i++) {
            emit(out, "ld\ta,h");
            if (arith) {
                emit(out, "rla");                    /* CY = sign */
                emit(out, "ld\ta,h");
            } else {
                emit(out, "or\ta");
            }
            emit(out, "rra");
            emit(out, "ld\th,a");
            emit(out, "ld\ta,l");
            emit(out, "rra");
            emit(out, "ld\tl,a");
        }
    } else {
        if (arith) {
            emit(out, "ld\ta,h");
            emit(out, "add\ta,a");
            emit(out, "sbc\ta,a");
        } else {
            emit(out, "xor\ta");
        }
        for (int i = 0; i < 8 - count; i++) {
            emit(out, "add\thl,hl");
            emit(out, "rla");
        }
        emit(out, "ld\tl,h");
        emit(out, "ld\th,a");
    }
    invalidate_a_cache();
    invalidate_hl_cache();
}

/* CPUs with CB shifts AND `rra`, where a word right-shift step is 3 bytes
   (`srl h; rra`) instead of 4 (`srl h; rr l`). Those encodings are identical
   across the family, so the SIZE argument is CPU-independent; timings are not.
   Excluded because something better already wins: z80n has the Next barrel
   shifter, Rabbit a native 1-byte 16-bit `rr hl`, and 808x/vm1 have no CB
   shifts at all. */
static int cb_shift_cpu(void)
{
    return ((c_cpu == CPU_Z80 || IS_R800())) || (c_cpu == CPU_Z180)
        || IS_EZ80() || IS_GBZ80() || IS_KC160();
}

/* Is this BB inside a loop? `BB.loop_depth` looks like the field for this but
   is DEAD — ir.c zeroes it and nothing ever assigns it; the allocator builds
   its own private bb_loop_depth[]. So derive it from back edges: bb is in a
   loop when some header h <= bb has a predecessor p >= bb, i.e. a back edge
   spans it. Cheap enough at one call per candidate shift. */
static int bb_in_loop(const Func *f, const BB *bb)
{
    if (!f || !bb) return 0;
    /* Read back edges off succ[], not pred[]: the predecessor arrays are not
       populated at lowering time. A back edge from b to t with t <= bb->id
       <= b spans bb, so bb is inside that loop. */
    for (int b = bb->id; b < f->n_bbs; b++) {
        const BB *sb = &f->bbs[b];
        for (int k = 0; k < 2; k++) {
            int t = sb->succ[k];
            if (t >= 0 && t <= bb->id) return 1;
        }
    }
    return 0;
}

/* This is a deliberate
   bytes-for-ticks trade at count 3 (+4 B to buy -19 T per execution), taken
   because it is loop-gated: it only fires where the cost is paid back every
   iteration. Measured over 15 likely benches it moves two — histbench
   -2.968 % and predbench -0.692 % — for +4 bytes each. */

/* HL = value, DE = count for an arithmetic shift by a variable. The binop
   loader widens a byte with zeros; the shift needs its sign in H. */
static void load_sar_operands(FILE *out, Func *f, const Op *op)
{
    load_binop_operands(out, f, op);
    if (f->vregs[op->src[0]].width != 1) return;
    emit(out, "ld\ta,l");
    emit(out, "rlca");
    emit(out, "sbc\ta,a");
    emit(out, "ld\th,a");
    invalidate_a_cache();
}

/* Common Z80N variable-count 16-bit barrel shift. */
static void emit_z80n_barrel_shift(FILE *out, Func *f, const Op *op,
                                   const char *mnem)
{
    int bc_live;
    /* Constant value: count to B, constant straight into DE. */
    const Op *cd = (g_hc.remat_def && op->src[0] >= 0
                    && op->src[0] < f->n_vregs) ? g_hc.remat_def[op->src[0]]
                                                : NULL;
    if (cd && cd->kind == IR_LD_IMM && !opt_disabled("shift-const-bsxa")) {
        bc_live = (L.rs.bc >= 0) || func_has_bc_byte_home(f);
        int cnt_de = de_has(op->src[1]);
        if (cnt_de) ss_note_cache_read(f, op->src[1]);
        else load_to_hl(out, f, op->src[1]);
        if (bc_live) emit(out, "push\tbc");
        emit(out, cnt_de ? "ld\tb,e" : "ld\tb,l");
        emit(out, "ld\tde,%lld", (long long)cd->imm);
    } else {
        if (!strcmp(mnem, "bsra")) load_sar_operands(out, f, op);
        else load_binop_operands(out, f, op);     /* HL=value, DE=count */
        bc_live = (L.rs.bc >= 0) || func_has_bc_byte_home(f);
        if (bc_live) emit(out, "push\tbc");
        emit(out, "ld\tb,e");
        emit_ex_de_hl(out);                  /* DE=value */
    }
    emit(out, "%s\tde,b", mnem);
    if (bc_live) emit(out, "pop\tbc");
    invalidate_hl_cache();
    invalidate_de_cache();
    if (!bc_live) invalidate_bc_cache();
    if (barrel_push_fuse(out, f, op)) return;
    if (vreg_is_pr_de(f, op->dst)) {
        cache_de(op->dst);
        return;
    }
    if (op->dst >= 0 && f->vregs[op->dst].width == 1) {
        emit(out, "ld\ta,e");
        invalidate_a_cache();
        commit_a_byte(out, f, op->dst);
        return;
    }
    emit_ex_de_hl(out);                      /* HL=result */
    commit_hl_result(out, f, op->dst);
}

/* A long shifted on D,E,B,C keeps the value as BC/DE, so its store is the byte
   walk. Where the CPU has a native long store from HL (Rabbit, kc160, ez80)
   the HL form is the shorter one and stays. */
static int long_bc_shift_ok(void)
{
    return !opt_disabled("long-shr-bc")
        && !IS_RABBIT() && !IS_KC160() && !IS_EZ80();
}

static int gen_shr(FILE *out, Func *f, const Op *op)
{
    if (dh_shl(out, op)) return 0;
    /* Arithmetic (signed) right shift — ir_build sets IR_SHR_ARITH on a `>>`
       whose shifted operand is signed (#289 fix). sra sign-extends where the
       logical srl/l_lsr zero-fills. */
    int arith = (op->imm & IR_SHR_ARITH) != 0;

    if (op->dst >= 0 && f->vregs[op->dst].width == 4 && long_zx_of(f, op->dst)
        && fold_producer_skip(f, op))
        return 0;

    /* Variable-count byte >> on CB-shift CPUs. The promoted source reaches
       width 1 only when narrow_shr_kind proved it is zero-extended (logical)
       or sign-extended (arithmetic) from a byte. Keep 808x on its established
       16-bit/helper path: it has no `srl a` / `sra a`. */
    /* Z80N and Rabbit also retain the word path: measured tick rows regressed. */
    if (op->dst >= 0 && f->vregs[op->dst].width == 1
        && op->src[1] >= 0 && CPU_HAS_CB_SHIFTS()
        && !IS_Z80N() && !IS_RABBIT()) {
        int n = L.cmp_label_counter++;
        int bc_live = (L.rs.bc >= 0) || func_has_bc_byte_home(f);
        int byte_home = L.cur_byte_home_vreg;
        int de_home = L.cur_de_byte_home_vreg;
        int e_home = de_home >= 0
                  && byte_home_phys(f, de_home) == IR_PR_E;
        int use_e = bc_live && L.rs.de < 0 && !e_home;
        int source_b_home = !use_e && byte_home == op->src[0]
                         && byte_home >= 0
                         && byte_home_phys(f, byte_home) == IR_PR_B;
        int save_a = source_b_home
                  || (a_has(op->src[0])
                      && !(hl_has(op->src[1]) || bc_has(op->src[1])
                           || de_has(op->src[1])));
        const char *counter = use_e ? "e" : "b";
        if (!use_e && byte_home >= 0
            && byte_home_phys(f, byte_home) == IR_PR_B)
            bc_live = 1;           /* B is also a persistent byte home */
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
        if (c_opt_code_size) {
            /* Test at the bottom, as in gen_shl's byte loop. */
            emit(out, "inc\t%s", counter);
            emit(out, "jp\tL_f%d_bshr_test_%d", L.func_emit_idx, n);
            fprintf(out, "L_f%d_bshr_loop_%d:\n", L.func_emit_idx, n);
            emit(out, arith ? "sra\ta" : "srl\ta");
            fprintf(out, "L_f%d_bshr_test_%d:\n", L.func_emit_idx, n);
            if (!use_e && shift_djnz_ok()) {
                emit(out, "djnz\tL_f%d_bshr_loop_%d", L.func_emit_idx, n);
            } else {
                emit(out, "dec\t%s", counter);
                emit(out, "jr\tnz,L_f%d_bshr_loop_%d", L.func_emit_idx, n);
            }
        } else {
            emit(out, "inc\t%s", counter);
            emit(out, "dec\t%s", counter);
            emit(out, "jr\tz,L_f%d_bshr_end_%d", L.func_emit_idx, n);
            fprintf(out, "L_f%d_bshr_loop_%d:\n", L.func_emit_idx, n);
            emit(out, arith ? "sra\ta" : "srl\ta");
            if (!use_e && shift_djnz_ok()) {
                emit(out, "djnz\tL_f%d_bshr_loop_%d", L.func_emit_idx, n);
            } else {
                emit(out, "dec\t%s", counter);
                emit(out, "jr\tnz,L_f%d_bshr_loop_%d", L.func_emit_idx, n);
            }
            fprintf(out, "L_f%d_bshr_end_%d:\n", L.func_emit_idx, n);
        }
        if (!use_e) {
            if (bc_live) emit_sp(out, -2, "pop\tbc");
            else         invalidate_bc_cache();
        }
        return finalize_byte_result(out, f, op, 0);
    }

    /* Byte >> const, in A — the mirror of gen_shl's byte path. Only reached
       when ir_opt_narrow_byte proved the shifted value fits a byte (an int
       source would pull bits down out of its high byte), and only on CPUs
       with the CB shifts — except that a natively byte-typed `*p >>= n` lands
       here on EVERY CPU, narrowing or not, so the 808x case is handled inline
       below rather than kept out by narrow_shr_kind. */
    if (op->dst >= 0 && f->vregs[op->dst].width == 1 && op->src[1] < 0) {
        int count = (int)op->imm & 7;
        if (((int)(op->imm & 0xff)) >= 8) {
            /* Logical: every data bit is gone. Arithmetic: the sign fills. */
            if (!arith) {
                emit(out, "xor\ta");
                return finalize_byte_result(out, f, op, 0);
            }
            load_byte_to_a(out, f, op->src[0]);
            emit(out, "add\ta,a");          /* CY = sign bit */
            emit(out, "sbc\ta,a");          /* 0x00 / 0xFF */
            return finalize_byte_result(out, f, op, 0);
        }
        /* [shr-topbyte-achain]
           Counted from a common start (value in a frame slot, so the load's
           `ld l,a` is live for the top-byte route but dies to [shr-dead-l]
           in front of the chain):

             n | top-byte B/T | A-chain B/T | delta
             2 |     8 / 74   |    6 / 24   | -2 B, -50 T   both axes
             3 |     7 / 63   |    9 / 36   | +2 B, -27 T   a TRADE
             4 |     6 / 52   |   12 / 48   | +6 B,  -4 T   not worth it
           5..7|    5..3      |  15..21     | worse on both

           So n==2 is a free win and n==3 is a bytes-for-ticks trade worth
           taking only under loop pressure. n>=4 is left alone: `add hl,hl`
           gets CHEAPER as n grows while the chain gets dearer, so the two
           curves cross and never come back.

           The saving depends on the source arriving through A from a slot. A
           source already in HL has no `ld l,a` to cancel, which costs the
           chain 2 B and turns n==3 into +4 B for -19 T. */
        if (!arith && (op->imm & IR_SHR_TOPBYTE)
            /* Pays on z80/z80n-family and gbz80 only: on ez80 and kc160 `add hl,hl` is about a
               cycle and the CB ops carry prefix cost, so the trade inverts (histbench +2.4% / +4.6%). */
            && (c_cpu == CPU_Z80 || IS_R800() || c_cpu == CPU_Z180 || IS_GBZ80())
            && (count == 2 || (count == 3 && bb_in_loop(f, cur_bb)))) {
            load_to_hl(out, f, op->src[0]);
            emit(out, "ld\ta,l");
            for (int k = 0; k < count; k++) {
                emit(out, "srl\th");
                emit(out, "rra");
            }
            hl_about_to_change(-1);      /* HL is the shifted value, not src */
            cache_a(-1);
            return finalize_byte_result(out, f, op, 0);
        }
        /* [IR_SHRMASK top-byte] The field straddles the byte boundary, so no
           single source byte holds it — but `(x >> n) & M` with M inside one
           byte is just the HIGH byte of `x << (8-n)`. `add hl,hl` is one byte
           on every target here, so aligning the field upward costs (8-n) bytes
           against the (8-n < 4n for n >= 2) four-byte `srl h; rr l` pairs. HL is the
           natural home and no scratch register is needed. */
        if (!arith && (op->imm & IR_SHR_TOPBYTE) && count >= 2 && count <= 7) {
            load_to_hl(out, f, op->src[0]);
            for (int k = 0; k < 8 - count; k++) emit(out, "add\thl,hl");
            emit(out, "ld\ta,h");
            hl_about_to_change(-1);      /* HL is the shifted value, not src */
            return finalize_byte_result(out, f, op, 0);
        }
        load_byte_to_a(out, f, op->src[0]);
        cache_a(op->src[0]);
        /* [IR_SHRMASK] A masked shift is cheaper as a bare rotate on EVERY CPU:
           min(r, 8-r) x 1-byte `rrca`/`rlca` against r x 2-byte `srl a`, and no
           clean-up mask at all. Better on both axes (rrca is 4 cycles to srl
           a's 8), so it is tried BEFORE the gbz80 swap path below, which it
           also beats — swap+and+srl x (r-4) is 6 bytes at r=5 against 3. */
        if (!arith && (op->imm & IR_SHR_MASKED)) {
            emit_byte_lsr_a(out, count, 1);
            return finalize_byte_result(out, f, op, count == 0);
        }
        /* gbz80 `swap a` exchanges the nibbles, so a logical shift of 4 or more
           gets its first four bits for one op: swap, mask the junk that came
           down from the low nibble, then finish with the remainder. Flat saving
           of 4 bytes / 8 cycles at every count in 4..7 (`srl a` is 2 bytes and
           8 cycles, and so are `swap a` and `and n`).
           Right shift only — the LEFT shift has no use for it, because gbz80's
           `add a,a` is 1 byte / 4 cycles and four of them already match
           swap+and. Logical only: swap does not propagate a sign. */
        if ((IS_GBZ80() || IS_Z80N()) && !arith && count >= 4) {
            /* z80n spells the same nibble exchange SWAPNIB (ed 23), also on A
               and also 2 bytes. Its barrel shifts are no use here — they work
               on DE with the count in B, not on a byte in A. */
            emit(out, IS_Z80N() ? "swapnib" : "swap\ta");
            emit(out, "and\t%d", 0x0f);
            for (int k = 4; k < count; k++) emit(out, "srl\ta");
            return finalize_byte_result(out, f, op, 0);
        }
        /* 8080/8085 have no CB prefix, so neither `srl a` nor `sra a` exists
           (8085's undocumented ARHL is the 16-bit `sra hl` only). narrow_shr_kind
           keeps the NARROWED int out of here, but a natively byte-typed `*p >>= n`
           arrives with a width-1 dst anyway, so the CPU test has to be here too.
             logical     rrca/rlca + mask, which every CPU has and which is 1 byte
                         a step against `srl a`'s 2;
             arithmetic  no 808x equivalent, so use the bias identity
                         `sra(a,n) == ((a ^ 0x80) >>_logical n) - (0x80 >> n)`,
                         branchless and clobbering only A. */
        if (arith && count >= 7) {              /* the sign mask: 0 or 0xff */
            emit(out, "add\ta,a");
            emit(out, "sbc\ta,a");
            return finalize_byte_result(out, f, op, 0);
        }
        if (IS_808x()) {
            if (arith) emit(out, "xor\t%d", 0x80);
            emit_byte_lsr_a(out, count, !arith && (op->imm & IR_SHR_MASKED));
            if (arith) emit(out, "sub\t%d", 0x80 >> count);
            return finalize_byte_result(out, f, op, count == 0);
        }
        /* Logical, three or more bits: min(r,8-r) 1-byte rotates and a mask
           beat r 2-byte `srl a`, in bytes and in ticks. */
        if (!arith && count >= 3 && count <= 7 && !opt_disabled("byte-lsr-rot")) {
            emit_byte_lsr_a(out, count, 0);
            return finalize_byte_result(out, f, op, 0);
        }
        for (int k = 0; k < count; k++)
            emit(out, arith ? "sra\ta" : "srl\ta");
        return finalize_byte_result(out, f, op, count == 0);
    }

    if (op->dst >= 0 && f->vregs[op->dst].width == 4) {
        if (arith && op->src[1] < 0 && !IS_808x()
            && !opt_disabled("long-asr-const")) {
            /* Constant arithmetic long `>>`: whole bytes move down with the
               sign byte filling the top, then the residual bits go through
               `sra` on the top surviving byte and `rr` down. 8080-family has no
               CB shifts and keeps the helper. */
            int count = (int)op->imm & 0x1f;
            /* A bit-only shift runs on D,E,B,C: the load leaves BC = low half. */
            int in_bc = (count > 0 && count < 8 && long_bc_shift_ok());
            if (in_bc) L.la.cur_load_to_dehl_no_hl = 1;
            load_to_dehl(out, f, op->src[0]);
            if (in_bc) invalidate_hl_cache();
            if (count == 31) {
                emit(out, "ld	a,d");
                emit(out, "add	a,a");
                emit(out, "sbc	a,a");
                emit(out, "ld	l,a");
                emit(out, "ld	h,a");
                emit(out, "ld	e,a");
                emit(out, "ld	d,a");
                invalidate_a_cache();
            } else if (count > 0) {
                int byte_shift = count / 8, bit_shift = count % 8;
                if (byte_shift) {
                    emit(out, "ld	a,d");
                    emit(out, "add	a,a");
                    emit(out, "sbc	a,a");           /* sign fill: 0 or 0xff */
                    if (byte_shift == 1) {
                        emit(out, "ld	l,h");
                        emit(out, "ld	h,e");
                        emit(out, "ld	e,d");
                        emit(out, "ld	d,a");
                    } else if (byte_shift == 2) {
                        emit(out, "ld	l,e");
                        emit(out, "ld	h,d");
                        emit(out, "ld	e,a");
                        emit(out, "ld	d,a");
                    } else {
                        emit(out, "ld	l,d");
                        emit(out, "ld	h,a");
                        emit(out, "ld	e,a");
                        emit(out, "ld	d,a");
                    }
                    invalidate_a_cache();
                }
                int active = 4 - byte_shift;      /* bytes that still carry data */
                if (bit_shift) {
                    int body_sz = 2 * active;
                    int use_djnz = (bit_shift * body_sz > body_sz + 4);
                    int iters = use_djnz ? 1 : bit_shift;
                    int loop_label = 0;
                    if (use_djnz) {
                        loop_label = L.cmp_label_counter++;
                        emit(out, in_bc ? "ld\ta,%d" : "ld\tb,%d", bit_shift);
                        fprintf(out, "L_f%d_lsar_loop_%d:\n",
                                L.func_emit_idx, loop_label);
                    }
                    for (int i = 0; i < iters; i++) {
                        switch (active) {
                        case 4: emit(out, "sra\td"); emit(out, "rr\te");
                                emit(out, in_bc ? "rr\tb" : "rr\th");
                                emit(out, in_bc ? "rr\tc" : "rr\tl"); break;
                        case 3: emit(out, "sra\te"); emit(out, "rr\th");
                                emit(out, "rr\tl"); break;
                        case 2: emit(out, "sra\th"); emit(out, "rr\tl"); break;
                        default: emit(out, "sra\tl"); break;
                        }
                    }
                    if (use_djnz) {
                        if (in_bc) {
                            emit(out, "dec\ta");
                            emit(out, "jr\tnz,L_f%d_lsar_loop_%d",
                                 L.func_emit_idx, loop_label);
                            invalidate_a_cache();
                        } else {
                            emit(out, "djnz\tL_f%d_lsar_loop_%d",
                                 L.func_emit_idx, loop_label);
                            invalidate_bc_cache();
                        }
                    }
                }
            }
            invalidate_hl_cache();
            if (in_bc) L.la.cur_dehl_bc_is_low = 1;
            store_dehl_finalize(out, f, op->dst);
            return 0;
        }
        if (arith) {
            /* Arithmetic long `>>` → l_asr_dehl (count in A, value in DEHL,
               same ABI as the logical l_lsr_dehl). One correct path for const
               and variable counts; the inline byte-move fast paths below are
               logical-only. */
            if (op->src[1] >= 0) {
                if (!hl_has(op->src[1]))
                    load_to_hl(out, f, op->src[1]);
                else
                    ss_note_cache_read(f, op->src[1]);
                emit(out, "ld\ta,l");
                cache_a(op->src[1]);
                load_to_dehl(out, f, op->src[0]);
            } else {
                load_to_dehl(out, f, op->src[0]);
                emit(out, "ld\ta,%d", (int)op->imm & 0x1f);
            }
            emit(out, "call\tl_asr_dehl");
            invalidate_a_cache();
            invalidate_hl_bc();
            store_dehl_finalize(out, f, op->dst);
            return 0;
        }
        if (op->src[1] >= 0) {
            /* Variable-count long shift → l_lsr_dehl helper (logical;
               IR_SHR is always logical). Same staging as IR_SHL. */
            if (!hl_has(op->src[1]))
                load_to_hl(out, f, op->src[1]);
            else
                ss_note_cache_read(f, op->src[1]);
            emit(out, "ld\ta,l");
            /* Count is in A. Mark A live so load_to_dehl's gbz80 byte-walk
               uses the A-preserving `ld r,(hl); inc hl`, not `ld a,(hl+)`
               (which would clobber the count). The cache is transient (A =
               count, not src[1]'s value) and the helper clobbers A → drop it. */
            cache_a(op->src[1]);
            load_to_dehl(out, f, op->src[0]);
            emit(out, "call\tl_lsr_dehl");
            invalidate_a_cache();
            invalidate_hl_bc();
            store_dehl_finalize(out, f, op->dst);
            return 0;
        }
        int count = (int)op->imm & 0x1f;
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
           inline, only count%8 bits via l_lsr_dehl). */
        if (IS_808x()) {
            gen_808x_long_const_shift(out, f, op, count, 1);
            return 0;
        }
        /* In-place long >> 1 on a stack slot: `srl (hl); rr (hl)...`
           from MSB down. Logical (IR_SHR is always unsigned here). */
        if (count == 1
            && op->dst == op->src[0]
            && !L.la.cur_dst_dead
            && !vreg_in_pr_bc(f, op->dst)
            && !dehl_has(op->src[0])           /* the slot must be the live copy */
            && vreg_is_spilled(f, op->dst)) {
            /* HL = &slot[3] (MSB). [lea-frame-addr] takes the ez80 fp form. */
            ss_note_reload(f, op->dst);
            emit_frame_addr_hl(out, f, slot_off(f, op->dst) + 3);
            emit(out, "srl\t(hl)");          /* byte3: high=0, low→C */
            emit(out, "dec\thl");
            emit(out, "rr\t(hl)");           /* byte2: C→high, low→C */
            emit(out, "dec\thl");
            emit(out, "rr\t(hl)");           /* byte1 */
            emit(out, "dec\thl");
            emit(out, "rr\t(hl)");           /* byte0 */
            invalidate_hl_bc();
            return 0;
        }
        int byte_shift = count / 8;
        int bit_shift  = count % 8;
        /* Bytes of the DEHL value that carry data after the byte shift. The
           low `byte_shift` are discarded, so 4 - byte_shift remain — unless
           [IR_SHRNARROW] proved the result is truncated to W bytes, in which
           case only source bytes up to (count + 8W - 1)/8 matter and the ones
           above may be left ZERO. Everything below is indexed by this count
           rather than by byte_shift, so the untrimmed case is unchanged. */
        int active = 4 - byte_shift;
        int shr_in_bc = 0;
        {
            int W = L.la.cur_shr_trunc_bytes;
            if (W > 0 && W < 4) {
                int hi = (count + 8 * W - 1) / 8;
                if (hi > 3) hi = 3;
                int want = hi - byte_shift + 1;
                if (want >= 1 && want < active && !dehl_has(op->src[0])
                    && partial_load_long_window(out, f, op->src[0],
                                                byte_shift, hi)) {
                    invalidate_hl_cache();
                    active = want;
                    /* DIRECTION FLIP. Shifting a 2-byte window RIGHT by K to
                       keep byte 0 is the same as shifting it LEFT by 8-K and
                       keeping byte 1 — `add hl,hl` is ONE byte against the
                       two-op `srl h; rr l`, so past K=4 the other direction is
                       strictly shorter and fewer iterations. K=5 goes from
                       5x(srl h; rr l) to 3x`add hl,hl` plus `ld l,h`. This is
                       what sdcc does. Only for a single-byte result: a wider
                       one needs two bytes off the top, which `ld l,h` cannot
                       deliver. H is left dirty — permitted by the same
                       single-use guard that lets the high bytes be wrong. */
                    if (W == 1 && active == 2 && bit_shift >= 4) {
                        for (int i = 0; i < 8 - bit_shift; i++)
                            emit(out, "add\thl,hl");
                        emit(out, "ld\tl,h");
                        bit_shift = 0;
                        active = 1;
                    }
                    goto shr_long_bit_shift;
                }
            }
        }
        /* Partial-load fastpath: for byte_shift ≥ 1 the low source bytes
           are discarded, so skip them at load time. */
        if (byte_shift >= 1 && !dehl_has(op->src[0])) {
            partial_load_long_shr(out, f, op->src[0], byte_shift);
            invalidate_hl_cache();
            goto shr_long_bit_shift;
        }
        /* A bit-only right shift of a long runs on D,E,B,C: a long load leaves
           BC = low half and DE = high half in every path, so there is no
           `ld hl,bc` to fetch the low half and no `ld bc,hl` to stash it again,
           and HL is left alone. */
        if (byte_shift == 0 && long_bc_shift_ok()) {
            L.la.cur_load_to_dehl_no_hl = 1;
            load_to_dehl(out, f, op->src[0]);
            invalidate_hl_cache();
            shr_in_bc = 1;
            active = 4;
            goto shr_long_bit_shift;
        }
        load_to_dehl(out, f, op->src[0]);
        {
            int tw = shr_trunc_dehl_moves(out, count, 0);
            if (tw) { active = tw; goto shr_long_bit_shift; }
        }
        /* Byte shift right, strength-reduced. Layout D=byte3 E=byte2
           H=byte1 L=byte0; each byte moves down `byte_shift` and the top
           `byte_shift` bytes zero. One 4-instruction sequence per case. */
        switch (byte_shift) {
        case 0: break;
        case 1:
            emit(out, "ld\tl,h");
            emit(out, "ld\th,e");
            emit(out, "ld\te,d");
            emit(out, "ld\td,0");
            break;
        case 2: /* L=E H=D E=0 D=0; chain the zero through r,r */
            emit_de_to_hl(out);
            emit(out, "ld\te,0");
            emit(out, "ld\td,e");
            break;
        case 3: /* L=D H=0 E=0 D=0; chain the zeros */
            emit(out, "ld\tl,d");
            emit(out, "ld\th,0");
            emit(out, "ld\te,h");
            emit(out, "ld\td,e");
            break;
        default: break;
        }
    shr_long_bit_shift:
        /* After a partial load the high `byte_shift` bytes are zero, so
           shifting them just rotates 0 — trim to the bytes with data. Wrap
           in a djnz loop when it strictly saves bytes (mirror of SHL). */
        {
        int body_sz = 2 * active;
        int use_djnz = (bit_shift * body_sz > body_sz + 4);
        int iters = use_djnz ? 1 : bit_shift;
        int loop_label = 0;
        if (use_djnz) {
            loop_label = L.cmp_label_counter++;
            /* B is half of the low word when the shift runs in BC: count in A. */
            emit(out, shr_in_bc ? "ld\ta,%d" : "ld\tb,%d", bit_shift);
            fprintf(out, "L_f%d_shr_loop_%d:\n",
                    L.func_emit_idx, loop_label);
        }
        for (int i = 0; i < iters; i++) {
            switch (active) {
            case 4: /* all 4 bytes have data */
                emit(out, "srl\td");
                emit(out, "rr\te");
                emit(out, shr_in_bc ? "rr\tb" : "rr\th");
                emit(out, shr_in_bc ? "rr\tc" : "rr\tl");
                break;
            case 3: /* D=0; E,H,L have data */
                emit(out, "srl\te");
                emit(out, "rr\th");
                emit(out, "rr\tl");
                break;
            case 2: /* D=E=0; only H,L have data */
                emit(out, "srl\th");
                emit(out, "rr\tl");
                break;
            case 1: /* D=E=H=0; only L has data */
                emit(out, "srl\tl");
                break;
            }
        }
        if (use_djnz) {
            if (shr_in_bc) {
                emit(out, "dec\ta");
                emit(out, "jr\tnz,L_f%d_shr_loop_%d",
                     L.func_emit_idx, loop_label);
                invalidate_a_cache();
            } else {
                emit(out, "djnz\tL_f%d_shr_loop_%d",
                     L.func_emit_idx, loop_label);
                invalidate_bc_cache();
            }
        }
        }
        if (shr_in_bc) L.la.cur_dehl_bc_is_low = 1;   /* low half is in BC */
        store_dehl_finalize(out, f, op->dst);
        return 0;
    }
    /* Arithmetic 16-bit `>>` has its own path (sra sign-extends); the logical
       paths below stay byte-identical. */
    if (arith)
        return gen_sar16(out, f, op);
    /* 8080/8085: no CB shifts — route 16-bit logical `>>` to l_asr_u
       (DE=value, HL=count, result HL), const and variable counts. */
    if (IS_808x()) {
        /* 8080/8085 have no CB shifts. Const counts inline: `>>8..15` is a byte
           move (high byte → low, zero high) plus a small logical tail on the
           surviving byte; 8085 also inlines `>>1..7` with the native `sra hl`
           (ARHL) + one final mask (what l_asr_u does per bit, but masking once
           and without the call); 8080/VM1 go through A. Everything else → l_asr_u. */
        if (op->src[1] < 0) {
            int count = (int)op->imm & 0x1f;
            int handled = 1;
            if (count == 0) {
                load_to_hl(out, f, op->src[0]);
            } else if (count >= 16) {
                emit(out, "ld\thl,0");               /* unsigned >>16 == 0 */
                invalidate_hl_cache();
            } else if (count == 8) {
                load_to_hl(out, f, op->src[0]);
                emit(out, "ld\tl,h");                /* pure byte move */
                emit(out, "ld\th,0");
                invalidate_hl_cache();
            } else if (count >= 8) {                 /* >>9..15: byte + residual */
                load_byte_half_to_a(out, f, op->src[0], 1); /* surviving byte */
                emit_byte_lsr_a(out, count - 8, 0);
                emit(out, "ld\tl,a");
                emit(out, "ld\th,0");
                invalidate_a_cache();
                invalidate_hl_cache();
            } else if (IS_8085()) {                  /* count 1..7 */
                load_to_hl(out, f, op->src[0]);
                for (int i = 0; i < count; i++)
                    emit(out, "sra\thl");            /* ARHL: arith >>1 */
                emit(out, "ld\ta,%d", 0xff >> count);/* clear the top `count` */
                emit(out, "and\th");                 /* fill bits → logical */
                emit(out, "ld\th,a");
                invalidate_a_cache();
                invalidate_hl_cache();
            } else if (shr16_inline_808x(count, 0)) {
                load_to_hl(out, f, op->src[0]);
                emit_shr16_hl_via_a(out, count, 0);
            } else {
                handled = 0;
            }
            if (handled) {
                if (vreg_is_pr_de(f, op->dst)) {
                    emit_ex_de_hl(out);
                    cache_de(op->dst);
                    return 0;
                }
                commit_hl_word(out, f, op->dst);
                return 0;
            }
        }
        load_binop_operands(out, f, op);   /* HL=value, DE=count */
        emit_ex_de_hl(out);            /* DE=value, HL=count */
        emit_c(out, CLOB_HL, "call\tl_asr_u");
        invalidate_de_cache();
        /* l_asr_u is BC-clean on every non-CB target — do NOT drop a live
           slotless PR_BC resident's belief (would force a bogus reload). */
        if (vreg_is_pr_de(f, op->dst)) {
            emit_ex_de_hl(out);
            cache_de(op->dst);
            return 0;
        }
        commit_hl_word(out, f, op->dst);
        return 0;
    }
    if (op->src[1] < 0) {
        int count = (int)op->imm & 0x1f;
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
        if (try_const_barrel(out, f, op, 1)) return 0;
        /* The word DE home shifted right in place: `srl d; rr e` per bit keeps
           DE = the home and needs no HL round trip. Logical only (arithmetic
           would need `sra d`), small counts only — from 5 up the byte-move /
           A-chain forms below are cheaper. */
        if (count >= 1 && count <= 4 && !(op->imm & IR_SHR_ARITH)
            && g_hc.home_is_word && g_hc.func_whome >= 0
            && op->dst == g_hc.func_whome && op->src[0] == g_hc.func_whome
            && byte_home_holds(op->dst)      /* a parameter may not be loaded yet */
            && !opt_disabled("de-shift-inplace")
            && (cb_shift_cpu() || IS_Z80N())) {
            for (int k = 0; k < count; k++) {
                emit(out, "srl\td");
                emit(out, "rr\te");
            }
            if (hl_has(op->dst)) invalidate_hl_cache();
            if (bc_has(op->dst)) invalidate_bc_cache();
            cache_de(op->dst);
            byte_home_note(op->dst);
            L.cur_de_byte_home_dirty = 1;
            return 0;
        }
        /* SHR >= 8 keeps only the source's high byte (into L): read that
           byte alone. Slot reads only, as for SHL; [frame-byte-trunc] also
           excludes an in-place param (no spill slot) and a BC/DE-cached
           value, and skips sp mode where rabbit/kc160 have `ld hl,(sp+N)`. */
        if (count >= 8 && !hl_has(op->src[0])
            && !bc_has(op->src[0]) && !de_has(op->src[0])
            && !a_has(op->src[0])
            && byte_home_phys(f, op->src[0]) == IR_PR_NONE
            && idxhalf_phys(f, op->src[0]) == IR_PR_NONE
            && ((f->vreg_spill_slot && f->vreg_spill_slot[op->src[0]] >= 0)
                || (f->vregs[op->src[0]].flags & IR_VREG_PARAM_IN_PLACE))) {
            if (fp_active(f)) {
                int ix = slot_ix_off(f, op->src[0]);
                if (fp_offset_fits(ix + 1)) {
                    ss_note_reload(f, op->src[0]);
                    emit(out, "ld\tl,(%s%+d)", frame_reg(), ix + 1);
                    emit(out, "ld\th,0");
                    goto shr_int_bit_remainder;
                }
            } else {
                int off = slot_sp_off(f, op->src[0]);
                if (!(off >= 0 && off <= sp_rel_max(f))) {
                    ss_note_reload(f, op->src[0]);
                    emit(out, "ld\thl,%d", off + 1);
                    emit(out, "add\thl,sp");
                    emit(out, "ld\tl,(hl)");        /* L = byte 1 */
                    emit(out, "ld\th,0");
                    goto shr_int_bit_remainder;
                }
            }
        }
        load_to_hl(out, f, op->src[0]);  /* no-op on HL hit; records cacheread */
        /* Mirror of SHL ≥8: >>8 just moves H→L and zeros H; extra
           `srl l` covers the remainder above 8. */
        if (count >= 8) {
            emit(out, "ld\tl,h");
            emit(out, "ld\th,0");
        shr_int_bit_remainder:
            /* Data is now in L (h=0). Small residual: `srl l` in place. Large
               residual: rotate+mask via A is fewer ops/T (the ld a,l/ld l,a
               round-trip is amortised once r≥5). */
            if (count - 8 >= 5) {
                emit(out, "ld\ta,l");
                emit_byte_lsr_a(out, count - 8, 0);
                emit(out, "ld\tl,a");
                invalidate_a_cache();
            } else {
                for (int k = 8; k < count; k++)
                    emit(out, "srl\tl");
            }
        } else {
            /* A-through-CB word shift: `ld a,l; srl h; rra` carries the
               low byte through A.  Keep the final `ld l,a` because this
               width-2 path still promises HL to its result consumer.  It is
               a net size win from count 2 onward; count 1 remains on the
               existing route.

               The step goes 4 bytes (`srl h; rr l`) to 3 (`srl h; rra`), and
               those encodings are the same on every CB-shift target, so the
               SIZE win does not depend on the CPU. Ticks do — the CB and `rra`
               timings differ per core — so this is justified on bytes and the
               tick effect is reported per CPU, not aggregated.

               Excluded, each because something better already wins: z80n has
               the Next barrel shifter (`bsrl de,b`), Rabbit has a native
               one-byte 16-bit `rr hl`, and the 808x/vm1 cores have no CB
               shifts at all and take a helper. gbz80 is in: its `rra` clears Z
               where the Z80's does not, which is harmless here because the
               chain's flags are dead at the closing `ld l,a`. */
            int use_a_chain = cb_shift_cpu() && count >= 2 && count < 8;
            if ((op->imm & IR_SHR_BYTESRC) && cb_shift_cpu() && count >= 1 && count < 8
                && !opt_disabled("shr-byte-src")) {
                /* H is already zero: shift the low byte alone. */
                if (count < 4) {
                    for (int k = 0; k < count; k++) emit(out, "srl\tl");
                } else {
                    emit(out, "ld\ta,l");
                    emit_byte_lsr_a(out, count, 0);
                    emit(out, "ld\tl,a");
                    invalidate_a_cache();
                }
            } else if (use_a_chain) {
                emit(out, "ld\ta,l");
                for (int k = 0; k < count; k++) {
                    emit(out, "srl\th");
                    emit(out, "rra");
                }
                emit(out, "ld\tl,a");
                invalidate_a_cache();
            } else {
                for (int k = 0; k < count; k++) {
                    if (IS_RABBIT()) {
                        emit(out, "or\ta");      /* clear carry → logical >>1 */
                        emit(out, "rr\thl");
                    } else {
                        emit(out, "srl\th");
                        emit(out, "rr\tl");
                    }
                }
            }
        }
        commit_hl_result(out, f, op->dst);
        return 0;
    }
    /* z80n: variable 16-bit logical `>>` as flat `bsrl de,b`. Sets no
       flags; result is a value, not a branch condition. */
    if (IS_Z80N()) {
        emit_z80n_barrel_shift(out, f, op, "bsrl");
        return 0;
    }
    int n = L.cmp_label_counter++;
    load_binop_operands(out, f, op);
    emit(out, "ld\ta,e");
    emit(out, "or\ta");
    emit(out, "jr\tz,L_f%d_shift_end_%d", L.func_emit_idx, n);
    fprintf(out, "L_f%d_shift_loop_%d:\n", L.func_emit_idx, n);
    if (IS_RABBIT()) {
        emit(out, "or\ta");          /* clear carry → logical >>1 */
        emit(out, "rr\thl");
    } else {
        emit(out, "srl\th");
        emit(out, "rr\tl");
    }
    emit(out, "dec\ta");
    emit(out, "jr\tnz,L_f%d_shift_loop_%d", L.func_emit_idx, n);
    fprintf(out, "L_f%d_shift_end_%d:\n", L.func_emit_idx, n);
    commit_hl_result(out, f, op->dst);
    return 0;
}

/* Arithmetic (signed) 16-bit `>>` — split out so gen_shr's logical paths stay
   byte-identical. `sra` sign-extends; every z80-family CPU (incl rabbit) has
   `sra h`/`rr l`, 8085 has the native `sra hl` (ARHL); 8080 and VM1 lack a
   shift-right: constant counts go through A, variable ones call l_asr. */
static int gen_sar16(FILE *out, Func *f, const Op *op)
{
    /* gbz80 HAS the CB shift set — sra h (cb 2c) / rr l (cb 1d) / sra l
       assemble for it. 8080 genuinely lacks a shift-right; 8085 has the undocumented ARHL (`sra hl`), handled below;
       the KR580VM1 has neither, so it goes the 8080 way. gbz80 was excluded
       here in error, which sent its every arithmetic `>>` to a library call. */
    int has_sra = CPU_HAS_CB_SHIFTS() || CPU_HAS_SRA_HL();

    if (op->src[1] < 0) {                        /* constant count */
        int count = (int)op->imm & 0x1f;
        if (count == 0) {
            load_to_hl(out, f, op->src[0]);
            commit_hl_result(out, f, op->dst);
            return 0;
        }
        if (count > 15) count = 15;              /* >>N (N>=16) == full sign fill */
        if (count == 15) {
            /* Full sign fill: every bit of the result is the sign bit, so both
               bytes are the sign mask. The >=8 path below would reach the same
               value by grinding the surviving byte down with seven `sra l`, and
               8080/gbz80 would call l_asr for it. Needs no shift instruction at
               all, so every CPU takes this. Also the shape the signed
               divide-by-power-of-two reduction leans on for its bias. */
            load_byte_half_to_a(out, f, op->src[0], 1);
            emit(out, "add\ta,a");               /* CY = sign bit */
            emit(out, "sbc\ta,a");               /* a = 0xFF if neg else 0x00 */
            emit(out, "ld\th,a");
            emit(out, "ld\tl,a");
            invalidate_a_cache();
            commit_hl_result(out, f, op->dst);
            return 0;
        }
        int via_a = !has_sra && shr16_inline_808x(count, 1);
        if (via_a && count > 8) {
            /* The high byte shifted in A by the bias identity (see gen_shr's
               byte path), then sign-extended. */
            load_byte_half_to_a(out, f, op->src[0], 1);
            emit(out, "xor\t%d", 0x80);
            emit_byte_lsr_a(out, count - 8, 0);
            emit(out, "sub\t%d", 0x80 >> (count - 8));
            emit(out, "ld\tl,a");
            emit(out, "add\ta,a");
            emit(out, "sbc\ta,a");
            emit(out, "ld\th,a");
            invalidate_a_cache();
            commit_hl_result(out, f, op->dst);
            return 0;
        }
        if (via_a && count < 8) {
            load_to_hl(out, f, op->src[0]);
            emit_shr16_hl_via_a(out, count, 1);
            commit_hl_result(out, f, op->dst);
            return 0;
        }
        if ((has_sra || via_a) && count >= 8) {
            /* `>>8` is a byte move: low = high byte, high = sign extension.
               Any residual (>>9..15) shifts the surviving bytes. */
            load_byte_half_to_a(out, f, op->src[0], 1); /* a = high byte (sign source) */
            emit(out, "ld\tl,a");                /* low = high byte */
            emit(out, "add\ta,a");               /* CY = sign bit */
            emit(out, "sbc\ta,a");               /* a = 0xFF if neg else 0x00 */
            emit(out, "ld\th,a");                /* high = sign extension */
            /* Residual shifts act on L only — H stays the sign, and `sra l`
               keeps L's own sign, so H remains a valid extension. CB machines
               do the byte directly; 8085's ARHL has no byte form (sra hl, but
               H=sign is preserved through it). */
            for (int i = 0; i < count - 8; i++)
                emit(out, IS_8085() ? "sra\thl" : "sra\tl");
            invalidate_a_cache();
            commit_hl_result(out, f, op->dst);
            return 0;
        }
        if (has_sra) {
            load_to_hl(out, f, op->src[0]);
            for (int i = 0; i < count; i++) {
                if (IS_8085()) {
                    emit(out, "sra\thl");        /* ARHL (native) */
                } else {
                    emit(out, "sra\th");
                    emit(out, "rr\tl");
                }
            }
            commit_hl_result(out, f, op->dst);
            return 0;
        }
        /* 8080 only (gbz80 has the CB shifts and takes the inline path above):
           l_asr with a clean small count — never load the raw imm, it carries
           the IR_SHR_ARITH marker bit. commit_hl_RESULT, not commit_hl_word:
           the helper leaves the value in HL, and a PR_DE destination needs it
           moved across. Committing it as a plain word left a DE-homed result
           stranded, and the consumer then read the operand from its absent
           slot — offset -1, i.e. one byte BELOW sp (`signed char >> const`
           accumulated into a byte gave the wrong answer on 8080 alone). */
        load_to_de(out, f, op->src[0]);          /* value -> DE */
        emit(out, "ld\thl,%d", count);           /* count -> HL */
        emit_c(out, CLOB_HL, "call\tl_asr");
        invalidate_de_cache();
        commit_hl_result(out, f, op->dst);
        return 0;
    }

    /* variable count */
    if (IS_Z80N()) {                             /* arithmetic barrel */
        emit_z80n_barrel_shift(out, f, op, "bsra");
        return 0;
    }
    if (has_sra) {                               /* inline sra/rr loop (incl 8085) */
        int n = L.cmp_label_counter++;
        load_sar_operands(out, f, op);           /* HL=value, DE=count */
        emit(out, "ld\ta,e");
        emit(out, "or\ta");
        emit(out, "jr\tz,L_f%d_sar_end_%d", L.func_emit_idx, n);
        fprintf(out, "L_f%d_sar_loop_%d:\n", L.func_emit_idx, n);
        if (IS_8085()) {
            emit(out, "sra\thl");
        } else {
            emit(out, "sra\th");
            emit(out, "rr\tl");
        }
        emit(out, "dec\ta");
        emit(out, "jr\tnz,L_f%d_sar_loop_%d", L.func_emit_idx, n);
        fprintf(out, "L_f%d_sar_end_%d:\n", L.func_emit_idx, n);
        commit_hl_result(out, f, op->dst);
        return 0;
    }
    /* 8080/gbz80 variable → l_asr */
    load_sar_operands(out, f, op);               /* HL=value, DE=count */
    emit_ex_de_hl(out);                      /* DE=value, HL=count */
    emit_c(out, CLOB_HL, "call\tl_asr");
    invalidate_de_cache();
    commit_hl_result(out, f, op->dst);
    return 0;
}
