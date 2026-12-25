/*
 * ir.c — IR constructors, dumpers, validation, op-metadata table.
 *
 * Type definitions in ir.h; rationale in src/80cc/.tmp/IR_DESIGN.md.
 *
 * Logic-light by design: anything that requires the full 80cc type
 * system (Kind enum decode, SYMBOL name resolution, etc.) goes through
 * small helpers that take only what's needed. The IR stays decoupled
 * from the AST machinery.
 */

#include "ir.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ----- Op metadata table -------------------------------------------------
   One row per OpKind, indexed by the enum value. */

typedef struct {
    const char *name;
    int         is_aliased;       /* dst aliases src[0] (z80 two-op rule) */
    int         is_terminator;    /* ends a BB */
} OpInfo;

static const OpInfo op_table[] = {
    /* moves / loads */
    [IR_MOV]                = { "MOV",                  0, 0 },
    [IR_LD_IMM]             = { "LD_IMM",               0, 0 },
    [IR_LD_SYM]             = { "LD_SYM",               0, 0 },
    [IR_LD_STR]             = { "LD_STR",               0, 0 },
    [IR_LEA]                = { "LEA",                  0, 0 },
    [IR_LD_MEM]             = { "LD_MEM",               0, 0 },
    [IR_ST_MEM]             = { "ST_MEM",               0, 0 },

    /* aliased two-op arithmetic */
    [IR_ADD]                = { "ADD",                  1, 0 },
    [IR_SUB]                = { "SUB",                  1, 0 },
    [IR_RSUB]               = { "RSUB",                 1, 0 },
    [IR_AND]                = { "AND",                  1, 0 },
    [IR_OR]                 = { "OR",                   1, 0 },
    [IR_XOR]                = { "XOR",                  1, 0 },
    [IR_SHL]                = { "SHL",                  1, 0 },
    [IR_SHR]                = { "SHR",                  1, 0 },
    [IR_MUL]                = { "MUL",                  0, 0 },

    /* unary */
    [IR_NEG]                = { "NEG",                  1, 0 },
    [IR_NOT]                = { "NOT",                  1, 0 },
    [IR_INC]                = { "INC",                  1, 0 },
    [IR_DEC]                = { "DEC",                  1, 0 },
    [IR_BSWAP]              = { "BSWAP",                1, 0 },
    [IR_BIASNEG]            = { "BIASNEG",              1, 0 },
    [IR_PACK8]              = { "PACK8",                0, 0 },
    [IR_JOIN16]             = { "JOIN16",               0, 0 },

    /* conversions */
    [IR_CONV_ZX]            = { "CONV_ZX",              0, 0 },
    [IR_CONV_SX]            = { "CONV_SX",              0, 0 },
    [IR_CONV_TRUNC]         = { "CONV_TRUNC",           0, 0 },
    [IR_CONV_TRUNC_HI]      = { "CONV_TRUNC_HI",        0, 0 },
    [IR_CONV_BYTE_TO_HIGH]  = { "CONV_BYTE_TO_HIGH",    0, 0 },

    /* rotates */
    [IR_ROTL]               = { "ROTL",                 1, 0 },
    [IR_ROTR]               = { "ROTR",                 1, 0 },
    [IR_SHL_CXOR]           = { "SHL_CXOR",             1, 0 },

    /* shift-into-carry */
    [IR_SHL_INTO_CARRY]     = { "SHL_INTO_CARRY",       1, 0 },
    [IR_SHR_INTO_CARRY]     = { "SHR_INTO_CARRY",       1, 0 },

    /* comparisons */
    [IR_CMP_EQ]             = { "CMP_EQ",               0, 0 },
    [IR_CMP_NE]             = { "CMP_NE",               0, 0 },
    [IR_CMP_LT]             = { "CMP_LT",               0, 0 },
    [IR_CMP_LE]             = { "CMP_LE",               0, 0 },
    [IR_CMP_GT]             = { "CMP_GT",               0, 0 },
    [IR_CMP_GE]             = { "CMP_GE",               0, 0 },
    [IR_CMP_ULT]            = { "CMP_ULT",              0, 0 },
    [IR_CMP_ULE]            = { "CMP_ULE",              0, 0 },
    [IR_CMP_UGT]            = { "CMP_UGT",              0, 0 },
    [IR_CMP_UGE]            = { "CMP_UGE",              0, 0 },

    /* control flow */
    [IR_BR]                 = { "BR",                   0, 1 },
    /* BR_COND / BR_ZERO are NOT terminators — they fall through if the
       condition doesn't match. Each BB ends with an explicit IR_BR (or
       RET) for the fall-through, so correctness doesn't rely on BB
       array-emit order matching fall-through. */
    [IR_BR_COND]            = { "BR_COND",              0, 0 },
    [IR_BR_ZERO]            = { "BR_ZERO",              0, 0 },
    [IR_COPY_STEP_BRZ]      = { "COPY_STEP_BRZ",        0, 0 },
    [IR_DEREF_CMP_BR]       = { "DEREF_CMP_BR",         0, 0 },
    [IR_SWITCH]             = { "SWITCH",               0, 1 },
    [IR_RET]                = { "RET",                  0, 1 },

    /* calls */
    [IR_CALL]               = { "CALL",                 0, 0 },
    [IR_HCALL]              = { "HCALL",                0, 0 },
    [IR_ACC_BINOP]          = { "ACC_BINOP",            0, 0 },
    [IR_ACC_UNOP]           = { "ACC_UNOP",             0, 0 },
    [IR_ACC_CMP]            = { "ACC_CMP",              0, 0 },

    /* I/O */
    [IR_IN]                 = { "IN",                   0, 0 },
    [IR_OUT]                = { "OUT",                  0, 0 },

    /* Far */
    [IR_LD_FAR]             = { "LD_FAR",               0, 0 },
    [IR_ST_FAR]             = { "ST_FAR",               0, 0 },
    [IR_LD_FARSYM]          = { "LD_FARSYM",            0, 0 },

    /* Critical-section markers */
    [IR_CRITICAL_ENTER]     = { "CRITICAL_ENTER",       0, 0 },
    [IR_CRITICAL_LEAVE]     = { "CRITICAL_LEAVE",       0, 0 },

    /* Long stack-save markers — src[0] is the long vreg. PUSH reads
       src[0] (the live long in DEHL); POP defines src[0] (reborn in
       DEHL after the pop). */
    [IR_PUSH_DEHL_LONG]     = { "PUSH_DEHL_LONG",       0, 0 },
    [IR_POP_DEHL_LONG]      = { "POP_DEHL_LONG",        0, 0 },
    [IR_PUSH_ARG]           = { "PUSH_ARG",             0, 0 },

    [IR_POSTSTEP]           = { "POSTSTEP",             0, 0 },
    [IR_EXTRACT_BYTE]       = { "EXTRACT_BYTE",         0, 0 },
    [IR_MEMSET]             = { "MEMSET",               0, 0 },
    [IR_MEMCPY]             = { "MEMCPY",               0, 0 },
    [IR_STRCPY]             = { "STRCPY",               0, 0 },
    [IR_STRCHR]             = { "STRCHR",               0, 0 },
    [IR_SMAX0]              = { "SMAX0",                0, 0 },

    /* misc */
    [IR_NOP]                = { "NOP",                  0, 0 },
    [IR_ASM]                = { "ASM",                  0, 0 },
    [IR_PHI]                = { "PHI",                  0, 0 },
};

int ir_op_is_aliased(OpKind kind)
{
    if (kind < 0 || kind >= IR_OP_COUNT) return 0;
    return op_table[kind].is_aliased;
}

int ir_op_is_terminator(OpKind kind)
{
    if (kind < 0 || kind >= IR_OP_COUNT) return 0;
    return op_table[kind].is_terminator;
}

/* Successor iteration covering IR_SWITCH's multi-way targets. For a
   switch-terminated BB the successors are target_bb[0..n) followed by
   default_bb; otherwise the plain succ[2] pair. */
static const SwitchInfo *bb_switch_term(const BB *bb)
{
    if (bb->n_ops <= 0) return NULL;
    const Op *last = &bb->ops[bb->n_ops - 1];
    return (last->kind == IR_SWITCH) ? last->sw : NULL;
}

int ir_op_writes_mem(const Op *op)
{
    switch (op->kind) {
    case IR_ST_MEM: case IR_ST_FAR: case IR_COPY_STEP_BRZ:
    case IR_MEMSET: case IR_MEMCPY: case IR_STRCPY:
    case IR_CALL: case IR_HCALL: case IR_ASM:
    case IR_OUT:                        /* may page other memory in */
        return 1;
    default:
        return 0;
    }
}

int ir_op_reads_mem(const Op *op)
{
    switch (op->kind) {
    case IR_LD_MEM: case IR_LD_FAR: case IR_COPY_STEP_BRZ: case IR_DEREF_CMP_BR:
    case IR_MEMCPY: case IR_STRCPY: case IR_STRCHR: case IR_PUSH_STRUCT:
    case IR_CALL: case IR_HCALL: case IR_ASM:
        return 1;
    default:
        return 0;
    }
}

int ir_bb_n_succ(const BB *bb)
{
    if (!bb) return 0;
    const SwitchInfo *sw = bb_switch_term(bb);
    if (sw) return sw->n_cases + 1;
    if (bb->succ[0] < 0) return 0;
    return (bb->succ[1] < 0) ? 1 : 2;
}

int ir_bb_succ_at(const BB *bb, int i)
{
    if (!bb || i < 0) return -1;
    const SwitchInfo *sw = bb_switch_term(bb);
    if (sw) {
        if (i < sw->n_cases) return sw->target_bb[i];
        if (i == sw->n_cases) return sw->default_bb;
        return -1;
    }
    return (i < 2) ? bb->succ[i] : -1;
}

const char *ir_op_name(OpKind kind)
{
    if (kind < 0 || kind >= IR_OP_COUNT) return "?op";
    const char *n = op_table[kind].name;
    return n ? n : "?op";
}

const char *ir_phys_name(PhysReg pr)
{
    switch (pr) {
    case IR_PR_NONE:   return "-";
    case IR_PR_A:      return "A";
    case IR_PR_HL:     return "HL";
    case IR_PR_DE:     return "DE";
    case IR_PR_BC:     return "BC";
    case IR_PR_IX:     return "IX";
    case IR_PR_IY:     return "IY";
    case IR_PR_IXL:    return "IXL";
    case IR_PR_IXH:    return "IXH";
    case IR_PR_IYL:    return "IYL";
    case IR_PR_IYH:    return "IYH";
    case IR_PR_DEHL:   return "DEHL";
    case IR_PR_AF_ALT: return "AF'";
    case IR_PR_HL_ALT: return "HL'";
    case IR_PR_DE_ALT: return "DE'";
    case IR_PR_BC_ALT: return "BC'";
    case IR_PR_SPILL:  return "spill";
    default:           return "?phys";
    }
}

/* ----- Constructors ----------------------------------------------------- */

static void *xmalloc(size_t n)
{
    void *p = calloc(1, n);
    if (!p) {
        fputs("ir: out of memory\n", stderr);
        abort();
    }
    return p;
}

static void *xrealloc(void *p, size_t n)
{
    void *q = realloc(p, n);
    if (!q && n != 0) {
        fputs("ir: out of memory (realloc)\n", stderr);
        abort();
    }
    return q;
}

Func *ir_func_new(SYMBOL *fn)
{
    Func *f = xmalloc(sizeof(*f));
    f->fn = fn;
    f->vregs = NULL;     f->n_vregs = 0; f->cap_vregs = 0;
    f->bbs   = NULL;     f->n_bbs   = 0; f->cap_bbs   = 0;
    f->frame_size = 0;
    f->slot_offsets = NULL; f->n_slots = 0;
    f->cpu = 0;
    f->abi = IR_ABI_SMALLC;
    f->is_interrupt = 0;
    f->interrupt_irq = -1;
    f->is_naked = 0;
    f->is_critical = 0;
    f->has_setjmp = 0;
    f->ns = NULL;
    f->word_home_vreg = -1;
    f->de_home_general = 0;
    f->vreg_to_phys = NULL;
    f->vreg_spill_slot = NULL;
    f->home_lo = NULL;
    f->home_hi = NULL;
    f->live_ranges = NULL;
    return f;
}

void ir_func_free(Func *f)
{
    if (!f) return;
    for (int i = 0; i < f->n_bbs; i++) {
        BB *bb = &f->bbs[i];
        for (int j = 0; j < bb->n_ops; j++) {
            Op *o = &bb->ops[j];
            if (o->call) {
                free(o->call->args);
                free(o->call);
            }
            if (o->hcall) {
                free(o->hcall->args);
                free(o->hcall);
            }
            if (o->sw) {
                free(o->sw->values);
                free(o->sw->target_bb);
                free(o->sw);
            }
            if (o->mem.port) free(o->mem.port);
        }
        free(bb->ops);
        free(bb->pred);
        /* live_in/live_out are owned by ir_analysis.c, freed via its
           API (ir_free_liveness). */
    }
    free(f->bbs);
    free(f->vregs);
    free(f->slot_offsets);
    free(f->vreg_to_phys);
    free(f->vreg_spill_slot);
    free(f->home_lo);
    free(f->home_hi);
    free(f->live_ranges);
    free(f);
}

/* Kind → width in bytes. Fallback only: ir_build.c sets each vreg's
   width explicitly from the AST type info. */
static int kind_width(Kind k)
{
    (void)k;
    return 2; /* default to int; ir_build overrides */
}

int ir_vreg_new(Func *f, Kind k, SYMBOL *sym, uint8_t flags)
{
    if (f->n_vregs >= f->cap_vregs) {
        int cap = f->cap_vregs ? f->cap_vregs * 2 : 16;
        f->vregs = xrealloc(f->vregs, cap * sizeof(VReg));
        memset(&f->vregs[f->cap_vregs], 0,
               (cap - f->cap_vregs) * sizeof(VReg));
        f->cap_vregs = cap;
    }
    int id = f->n_vregs++;
    VReg *v = &f->vregs[id];
    v->id = id;
    v->kind = k;
    v->width = kind_width(k);
    v->sym = sym;
    v->flags = flags;
    return id;
}

int ir_bb_new(Func *f)
{
    if (f->n_bbs >= f->cap_bbs) {
        int cap = f->cap_bbs ? f->cap_bbs * 2 : 8;
        f->bbs = xrealloc(f->bbs, cap * sizeof(BB));
        memset(&f->bbs[f->cap_bbs], 0, (cap - f->cap_bbs) * sizeof(BB));
        f->cap_bbs = cap;
    }
    int id = f->n_bbs++;
    BB *bb = &f->bbs[id];
    bb->id = id;
    bb->label = NULL;
    bb->ops = NULL; bb->n_ops = 0; bb->cap_ops = 0;
    bb->succ[0] = -1; bb->succ[1] = -1;
    bb->pred = NULL; bb->n_pred = 0;
    bb->live_in = NULL; bb->live_out = NULL;
    bb->loop_depth = 0; bb->loop_header = 0; bb->trips = 0;
    bb->crit_in = -1;
    return id;
}

/* Source-location stash, stamped onto each emitted op. ir_build sets
   these at each statement boundary. */
static const char *ir_emit_file;
static int         ir_emit_line;
static int         ir_emit_level;
static int         ir_emit_block;

void ir_set_emit_loc(const char *file, int line, int level, int block)
{
    ir_emit_file = file;
    ir_emit_line = line;
    ir_emit_level = level;
    ir_emit_block = block;
}

void ir_get_emit_loc(const char **file, int *line)
{
    if (file) *file = ir_emit_file;
    if (line) *line = ir_emit_line;
}

Op *ir_op_emit(BB *bb, OpKind kind)
{
    if (bb->n_ops >= bb->cap_ops) {
        int cap = bb->cap_ops ? bb->cap_ops * 2 : 8;
        bb->ops = xrealloc(bb->ops, cap * sizeof(Op));
        memset(&bb->ops[bb->cap_ops], 0, (cap - bb->cap_ops) * sizeof(Op));
        bb->cap_ops = cap;
    }
    Op *op = &bb->ops[bb->n_ops++];
    memset(op, 0, sizeof(*op));
    op->kind = kind;
    op->dst = -1;
    op->src[0] = -1; op->src[1] = -1;
    op->label = -1;
    op->file = ir_emit_file;
    op->line = ir_emit_line;
    op->level = ir_emit_level;
    op->block = ir_emit_block;
    return op;
}

Op *ir_emit_mov(BB *bb, int dst, int src)
{
    Op *o = ir_op_emit(bb, IR_MOV);
    o->dst = dst; o->src[0] = src;
    return o;
}

Op *ir_emit_ld_imm(BB *bb, int dst, int64_t imm)
{
    Op *o = ir_op_emit(bb, IR_LD_IMM);
    o->dst = dst; o->imm = imm;
    return o;
}

Op *ir_emit_binop(BB *bb, OpKind kind, int dst, int src0, int src1)
{
    Op *o = ir_op_emit(bb, kind);
    o->dst = dst; o->src[0] = src0; o->src[1] = src1;
    return o;
}

Op *ir_emit_unop(BB *bb, OpKind kind, int dst, int src)
{
    Op *o = ir_op_emit(bb, kind);
    o->dst = dst; o->src[0] = src;
    return o;
}

/* Fill the first free succ slot. Lets a BB ending `BR_ZERO X; BR Y`
   register both targets. Deduplicates: a short-circuit condition emits
   several `BR_ZERO <same false target>` before the final `BR <true target>`
   (build_cond), which must register as the two distinct successors, not fill
   both slots with the false target. A third distinct succ is silently dropped
   — never happens for well-formed IR (max two succs per BB). */
static void bb_add_succ(BB *bb, int target)
{
    if (bb->succ[0] == target || bb->succ[1] == target) return;
    if (bb->succ[0] < 0)      bb->succ[0] = target;
    else if (bb->succ[1] < 0) bb->succ[1] = target;
}

Op *ir_emit_br(BB *bb, int target_bb)
{
    Op *o = ir_op_emit(bb, IR_BR);
    o->label = target_bb;
    bb_add_succ(bb, target_bb);
    return o;
}

Op *ir_emit_br_cond(BB *bb, int src, int target_bb)
{
    Op *o = ir_op_emit(bb, IR_BR_COND);
    o->src[0] = src; o->label = target_bb;
    bb_add_succ(bb, target_bb);
    return o;
}

Op *ir_emit_br_zero(BB *bb, int src, int target_bb)
{
    Op *o = ir_op_emit(bb, IR_BR_ZERO);
    o->src[0] = src; o->label = target_bb;
    bb_add_succ(bb, target_bb);
    return o;
}

Op *ir_emit_ret(BB *bb, int src)
{
    Op *o = ir_op_emit(bb, IR_RET);
    o->src[0] = src;
    /* succ stays -1 — RET is a CFG sink. */
    return o;
}

/* ----- Dumpers ---------------------------------------------------------- */

void ir_dump_vreg(FILE *out, const Func *f, int vreg_id)
{
    if (vreg_id < 0) {
        fputs("-", out);
        return;
    }
    if (!f || vreg_id >= f->n_vregs) {
        fprintf(out, "v?%d", vreg_id);
        return;
    }
    const VReg *v = &f->vregs[vreg_id];
    fprintf(out, "v%d", v->id);
    /* ir.c owns the Func struct and prints it raw; it is below ir_alloc and
       does not ask it questions. This is a dump, not a residency decision. */
    if (f->vreg_to_phys && f->vreg_to_phys[vreg_id] != IR_PR_NONE) {
        fprintf(out, "[%s]", ir_phys_name(f->vreg_to_phys[vreg_id]));
    }
}

static void dump_memop(FILE *out, const Func *f, const MemOp *m)
{
    switch (m->kind) {
    case IR_MEM_FRAME:
        fprintf(out, "frame[slot=%d", m->slot);
        if (m->offset) fprintf(out, "+%d", m->offset);
        fputs("]", out);
        break;
    case IR_MEM_SYM:
        fprintf(out, "sym[%s",
                (m->sym ? "<sym>" : "<null>"));   /* name not resolved:
                                                     ir.c is decoupled
                                                     from SYMBOL */
        if (m->offset) fprintf(out, "+%d", m->offset);
        fputs("]", out);
        break;
    case IR_MEM_VREG:
        fputs("[", out);
        ir_dump_vreg(out, f, m->base);
        if (m->offset) fprintf(out, "+%d", m->offset);
        fputs("]", out);
        break;
    case IR_MEM_PORT:
        if (m->port) {
            fprintf(out, "port[%s,%s]",
                    m->port->kind == IR_PORT_KIND_8 ? "8" : "16",
                    m->port->sym ? "<sym>" : "<imm>");
        } else {
            fputs("port[<null>]", out);
        }
        break;
    case IR_MEM_POOL:
        fprintf(out, "pool[i_%d]", m->offset);
        break;
    default:
        fputs("mem?", out);
    }
}

void ir_dump_op(FILE *out, const Func *f, const Op *op)
{
    fprintf(out, "    %-18s", ir_op_name(op->kind));
    if (op->dst >= 0) {
        ir_dump_vreg(out, f, op->dst);
        fputs(" <- ", out);
    } else {
        fputs("           ", out);
    }
    switch (op->kind) {
    case IR_LD_IMM:
        fprintf(out, "%lld", (long long)op->imm);
        break;
    case IR_LD_MEM:
    case IR_ST_MEM:
    case IR_IN:
    case IR_OUT:
        dump_memop(out, f, &op->mem);
        if (op->kind == IR_ST_MEM || op->kind == IR_OUT) {
            fputs(", ", out);
            ir_dump_vreg(out, f, op->src[0]);
        }
        break;
    case IR_BR:
        fprintf(out, "BB%d", op->label);
        break;
    case IR_BR_COND:
    case IR_BR_ZERO:
        ir_dump_vreg(out, f, op->src[0]);
        fprintf(out, ", BB%d", op->label);
        break;
    case IR_COPY_STEP_BRZ:
        fputs("*", out); ir_dump_vreg(out, f, op->src[1]);      /* dest */
        fputs("=*", out); ir_dump_vreg(out, f, op->src[0]);     /* src  */
        fprintf(out, " step=%lld, BB%d", (long long)op->imm, op->label);
        break;
    case IR_DEREF_CMP_BR:
        fputs("*", out); ir_dump_vreg(out, f, op->src[0]);
        fprintf(out, (op->imm & 1) ? " == *" : " != *");
        ir_dump_vreg(out, f, op->src[1]);
        fprintf(out, " -> BB%d", op->label);
        break;
    case IR_RET:
        ir_dump_vreg(out, f, op->src[0]);
        break;
    case IR_CALL:
        if (op->call) {
            fprintf(out, "<call to %s, %d args>",
                    op->call->target ? "<sym>" : "<indirect>",
                    op->call->n_args);
            for (int a = 0; a < op->call->n_args && op->call->args; a++) {
                fputs(a ? ", " : " (", out);
                ir_dump_vreg(out, f, op->call->args[a]);
            }
            if (op->call->n_args > 0 && op->call->args) fputs(")", out);
        } else {
            fputs("<call ?>", out);
        }
        break;
    case IR_HCALL:
    case IR_ACC_BINOP:
    case IR_ACC_UNOP:
    case IR_ACC_CMP:
        if (op->hcall) {
            fprintf(out, "%s(%d args)",
                    op->hcall->name ? op->hcall->name : "?",
                    op->hcall->n_args);
        } else {
            fputs("<hcall ?>", out);
        }
        break;
    case IR_SWITCH:
        ir_dump_vreg(out, f, op->src[0]);
        if (op->sw) {
            for (int i = 0; i < op->sw->n_cases; i++)
                fprintf(out, "%s %lld→BB%d", i ? "," : "",
                        (long long)op->sw->values[i],
                        op->sw->target_bb[i]);
            fprintf(out, " default→BB%d", op->sw->default_bb);
        }
        break;
    case IR_ASM:
        fprintf(out, "<asm: %.40s...>", op->asm_text ? op->asm_text : "");
        break;
    default:
        if (op->src[0] >= 0) { ir_dump_vreg(out, f, op->src[0]); }
        if (op->src[1] >= 0) { fputs(", ", out); ir_dump_vreg(out, f, op->src[1]); }
        if (op->imm) fprintf(out, " (imm=%lld)", (long long)op->imm);
        break;
    }
    if (op->file && op->line) {
        fprintf(out, "   ; %s:%d", op->file, op->line);
    }
    fputc('\n', out);
}

void ir_dump_bb(FILE *out, const Func *f, const BB *bb)
{
    fprintf(out, "  BB%d", bb->id);
    if (bb->label) fprintf(out, " (.%s)", bb->label);
    if (bb->loop_depth) fprintf(out, " [loop_depth=%d%s]",
                                bb->loop_depth,
                                bb->loop_header ? ",header" : "");
    if (bb->n_pred) {
        fputs(" preds:", out);
        for (int i = 0; i < bb->n_pred; i++) fprintf(out, " BB%d", bb->pred[i]);
    }
    fputc('\n', out);
    for (int i = 0; i < bb->n_ops; i++) {
        ir_dump_op(out, f, &bb->ops[i]);
    }
    if (bb->succ[0] >= 0) {
        fprintf(out, "    ; succ: BB%d", bb->succ[0]);
        if (bb->succ[1] >= 0) fprintf(out, ", BB%d", bb->succ[1]);
        fputc('\n', out);
    }
}

void ir_dump_func(FILE *out, const Func *f)
{
    fprintf(out, "Func (sym=%p) abi=%d vregs=%d bbs=%d frame=%d\n",
            (void *)f->fn, (int)f->abi, f->n_vregs, f->n_bbs, f->frame_size);
    if (f->is_interrupt) fputs("  attrs: __interrupt\n", out);
    if (f->is_naked)     fputs("  attrs: __naked\n", out);
    if (f->is_critical)  fputs("  attrs: __critical\n", out);
    if (f->has_setjmp)   fputs("  attrs: contains setjmp\n", out);
    /* Live ranges: one line per vreg with [start,end] in linearised op
       index. Printed only when ir_compute_live_ranges has populated the
       table (opt-in, run by ir_lower_func). */
    if (f->live_ranges && f->n_vregs > 0) {
        fputs("  live ranges:\n", out);
        const struct { int start, end; } *lr = (const void *)f->live_ranges;
        for (int v = 0; v < f->n_vregs; v++) {
            if (lr[v].start < 0 && lr[v].end < 0) {
                fprintf(out, "    v%d: unused\n", v);
            } else {
                fprintf(out, "    v%d: [%d,%d]\n", v, lr[v].start, lr[v].end);
            }
        }
    }
    for (int i = 0; i < f->n_bbs; i++) {
        ir_dump_bb(out, f, &f->bbs[i]);
    }
}

/* ----- Validator -------------------------------------------------------- */

static int validate_fail(const char *msg, int bb_id, int op_idx)
{
    fprintf(stderr, "ir_validate: BB%d op[%d]: %s\n", bb_id, op_idx, msg);
    return -1;
}

int ir_validate(const Func *f)
{
    if (!f) return validate_fail("null func", -1, -1);
    if (f->n_bbs == 0) return validate_fail("function has no BBs", -1, -1);

    for (int i = 0; i < f->n_bbs; i++) {
        const BB *bb = &f->bbs[i];
        if (bb->id != i) return validate_fail("BB id mismatch", i, -1);
        if (bb->n_ops == 0) return validate_fail("empty BB", i, -1);

        /* Terminator must be the last op. */
        for (int j = 0; j < bb->n_ops; j++) {
            const Op *op = &bb->ops[j];
            int is_term = ir_op_is_terminator(op->kind);
            int is_last = (j == bb->n_ops - 1);
            if (is_term && !is_last)
                return validate_fail("terminator not last", i, j);
            if (!is_term && is_last
                && bb->succ[0] < 0 && op->kind != IR_RET)
                return validate_fail("non-terminator at end of BB with no succ", i, j);

            /* vreg ids in range. */
            if (op->dst >= f->n_vregs)
                return validate_fail("dst vreg out of range", i, j);
            for (int k = 0; k < 2; k++) {
                if (op->src[k] >= f->n_vregs)
                    return validate_fail("src vreg out of range", i, j);
            }

            /* Aliased-two-op rule: dst aliases src[0]. Vreg-id equality
               is the allocator's job, not enforced here; we only check
               that aliased ops have both dst and src[0]. */
            if (ir_op_is_aliased(op->kind)) {
                if (op->dst < 0 || op->src[0] < 0)
                    return validate_fail("aliased op missing dst or src[0]", i, j);
            }
        }

        /* Successor BB ids in range (covers IR_SWITCH targets). */
        int ns = ir_bb_n_succ(bb);
        for (int k = 0; k < ns; k++) {
            int s = ir_bb_succ_at(bb, k);
            if (s < 0 || s >= f->n_bbs)
                return validate_fail("succ BB out of range", i, -1);
        }
    }
    return 0;
}

/* ---- ir_clone_func: deep clone of the pre-backend IR ---------------------
   A pristine deep copy: vregs, BBs, ops (incl. the heap-allocated CallInfo /
   HelperInfo / SwitchInfo and their id arrays). All LEAF pointers are SHARED
   read-only (SYMBOL*, MemOp.port PortInfo*, interned label/name/asm/file
   strings) — the clone never frees them. Backend outputs (vreg_to_phys /
   vreg_spill_slot / slot_offsets / frame_size / analysis BitSets) are NOT
   copied: the clone is lowered from scratch so the backend recomputes them.
   Motivation: lowering MUTATES the tree in place (ir_alloc → vreg_to_phys,
   ir_assign_slots → spill_slot, the lowerer sets IR_VREG_NO_SLOT/DEAD_SPILL,
   deadframe zeroes slots, operand-swaps), so re-lowering the same tree in a
   different frame mode is unsound. Lower a pristine clone instead. First
   client: the frameless-via-sp flip; reusable for inlining a callee's IR. */
static int *ir_dup_ints(const int *a, int n)
{
    if (!a || n <= 0) return NULL;
    int *r = malloc((size_t)n * sizeof(int));
    if (r) memcpy(r, a, (size_t)n * sizeof(int));
    return r;
}
static int64_t *ir_dup_i64s(const int64_t *a, int n)
{
    if (!a || n <= 0) return NULL;
    int64_t *r = malloc((size_t)n * sizeof(int64_t));
    if (r) memcpy(r, a, (size_t)n * sizeof(int64_t));
    return r;
}

Func *ir_clone_func(const Func *s)
{
    if (!s) return NULL;
    Func *d = calloc(1, sizeof *d);
    if (!d) return NULL;
    *d = *s;                          /* scalars + shared leaves (fn, cpu, idx regs) */
    /* Backend outputs are recomputed by the clone's own lowering — never alias
       the source's (which are NULL pre-backend anyway). */
    d->vreg_to_phys = NULL;
    d->vreg_spill_slot = NULL;
    d->slot_offsets = NULL;
    d->n_slots = 0;
    d->frame_size = 0;
    d->vregs = NULL; d->cap_vregs = 0;
    d->bbs = NULL; d->cap_bbs = 0;
    if (s->n_vregs > 0) {             /* VReg is POD (sym shared) */
        d->vregs = malloc((size_t)s->n_vregs * sizeof(VReg));
        if (!d->vregs) { free(d); return NULL; }
        memcpy(d->vregs, s->vregs, (size_t)s->n_vregs * sizeof(VReg));
        d->cap_vregs = s->n_vregs;
    }
    if (s->n_bbs > 0) {
        d->bbs = calloc((size_t)s->n_bbs, sizeof(BB));
        if (!d->bbs) { free(d->vregs); free(d); return NULL; }
        d->cap_bbs = s->n_bbs;
        for (int b = 0; b < s->n_bbs; b++) {
            const BB *sb = &s->bbs[b];
            BB *db = &d->bbs[b];
            *db = *sb;                /* id, label(shared), succ[], loop_*, counts */
            db->live_in = db->live_out = NULL;   /* analysis — recomputed */
            db->live_in_per_op = NULL;
            db->pred = ir_dup_ints(sb->pred, sb->n_pred);
            db->ops = NULL; db->cap_ops = 0;
            if (sb->n_ops > 0) {
                db->ops = malloc((size_t)sb->n_ops * sizeof(Op));
                memcpy(db->ops, sb->ops, (size_t)sb->n_ops * sizeof(Op));
                db->cap_ops = sb->n_ops;
                for (int o = 0; o < sb->n_ops; o++) {
                    Op *op = &db->ops[o];    /* shares call/hcall/sw ptrs — deep-copy */
                    if (op->call) {
                        CallInfo *c = malloc(sizeof *c);
                        if (c) { *c = *op->call;
                                 c->args = ir_dup_ints(op->call->args, op->call->n_args);
                                 c->arg_pushed_bytes =
                                     ir_dup_ints(op->call->arg_pushed_bytes, op->call->n_args);
                                 op->call = c; }
                    }
                    if (op->hcall) {
                        HelperInfo *h = malloc(sizeof *h);
                        if (h) { *h = *op->hcall;
                                 h->args = ir_dup_ints(op->hcall->args, op->hcall->n_args);
                                 op->hcall = h; }
                    }
                    if (op->sw) {
                        SwitchInfo *w = malloc(sizeof *w);
                        if (w) { *w = *op->sw;
                                 w->values = ir_dup_i64s(op->sw->values, op->sw->n_cases);
                                 w->target_bb = ir_dup_ints(op->sw->target_bb, op->sw->n_cases);
                                 op->sw = w; }
                    }
                    /* op->mem (incl. port/sym/bank_fn), imm_sym, asm_text, file:
                       shared leaves, never freed by the clone. */
                }
            }
        }
    }
    return d;
}

/* Bit i is set when the i-th parameter (counting PARAM vregs) is a word nothing
   assigns that is handed to the 16x16->32 multiply helper (or, zero-extended, to
   l_long_mult). A call that passes a
   constant there lets the multiply become shifts once the body is inlined. */
unsigned ir_param_mul_mask(const Func *c)
{
    unsigned mask = 0;
    int k = 0;

    for (int i = 0; i < c->n_vregs && k < 32; i++) {
        if (!(c->vregs[i].flags & IR_VREG_PARAM)) continue;
        int ord = k++, moved = 0, feeds = 0, wide = -1;
        if (c->vregs[i].width != 2) continue;
        for (int b = 0; b < c->n_bbs && !moved; b++)
            for (int j = 0; j < c->bbs[b].n_ops; j++) {
                const Op *o = &c->bbs[b].ops[j];
                if (o->dst == i) { moved = 1; break; }
                /* the 8080 family and gbz80 widen it for l_long_mult(_u) */
                if (o->kind == IR_CONV_ZX && o->src[0] == i) wide = o->dst;
                if (o->kind == IR_HCALL && o->hcall && o->hcall->name)
                    for (int a = 0; a < o->hcall->n_args; a++) {
                        int v = o->hcall->args[a];
                        if (v == i && !strcmp(o->hcall->name, "l_mulu_32_16x16")) feeds = 1;
                        if (v >= 0 && v == wide
                            && (!strcmp(o->hcall->name, "l_long_mult_u")
                                || !strcmp(o->hcall->name, "l_long_mult"))) feeds = 1;
                    }
            }
        if (!moved && feeds) mask |= 1u << ord;
    }
    return mask;
}

/* ---- ir_splice_call: inline a cloned callee body at a call site ----------
   `callee` is a pristine clone (ir_clone_func) of a function built earlier.
   Its PARAM vregs, in declaration order, become `args[]` (private temps the
   caller already filled, so the body may assign to a parameter). Every other
   callee vreg gets a fresh vreg in `f`; BBs are copied and their targets
   renumbered; IR_RET becomes a move into `ret_vreg` and a jump to a
   continuation block. A callee whose reachable body is one block ending in
   RET is merged into the current block with no jump at all.
   Returns the BB id to continue emitting in, or -1 if the body has a shape the
   splice does not know (the caller checks ir_inline_ok first, so this is a
   backstop). Nothing is emitted before the failure points that return -1. */
static int splice_remap(const int *vmap, int v)
{
    return v < 0 ? v : vmap[v];
}

int ir_inline_ok(const Func *c, int max_ops)
{
    int n = 0;

    if (!c || c->n_bbs < 1) return 0;
    for (int b = 0; b < c->n_bbs; b++) {
        const BB *bb = &c->bbs[b];
        if (bb->crit_in > 0) return 0;
        for (int j = 0; j < bb->n_ops; j++) {
            const Op *o = &bb->ops[j];
            n++;
            switch (o->kind) {
            case IR_ASM: case IR_COPY_STEP_BRZ: case IR_DEREF_CMP_BR:
            case IR_CRITICAL_ENTER: case IR_CRITICAL_LEAVE:
                return 0;
            default: break;
            }
            if (o->kind == IR_LD_MEM || o->kind == IR_ST_MEM) {
                if (o->mem.kind == IR_MEM_FRAME) return 0;
            }
            if (o->mem.bank_fn) return 0;     /* __addressmod: keep each page-in */
            if (o->mem.kind == IR_MEM_PORT && o->mem.port
                && o->mem.port->port_vreg >= 0)
                return 0;
            if (o->call && (o->call->target == c->fn || o->call->returns_twice))
                return 0;
        }
    }
    for (int i = 0; i < c->n_vregs; i++)
        if (c->vregs[i].flags & IR_VREG_PARAM) {
            if (c->vregs[i].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_PARAM_IN_PLACE
                                     | IR_VREG_VOLATILE))
                return 0;
            if (c->vregs[i].width < 1 || c->vregs[i].width > 4) return 0;
        }
    return n <= max_ops;
}

/* Bit i is set when the i-th parameter is a pointer that the body only reads
   and writes through, at least `min_uses` times and never moves: no op
   assigns it and none post-steps it. Such a parameter, given the address of a
   global, turns every access into an absolute one (ADR 0149). */
unsigned ir_param_field_base(const Func *c, int min_uses)
{
    unsigned mask = 0;
    int k = 0;

    for (int i = 0; i < c->n_vregs && k < 32; i++) {
        if (!(c->vregs[i].flags & IR_VREG_PARAM)) continue;
        int ord = k++, uses = 0, moved = 0;
        if (c->vregs[i].width != 2) continue;
        for (int b = 0; b < c->n_bbs && !moved; b++)
            for (int j = 0; j < c->bbs[b].n_ops; j++) {
                const Op *o = &c->bbs[b].ops[j];
                if (o->dst == i) { moved = 1; break; }
                if (o->mem.kind == IR_MEM_VREG && o->mem.base == i
                    && o->mem.post_step != 0) { moved = 1; break; }
                if (o->src[0] == i || o->src[1] == i
                    || ((o->kind == IR_LD_MEM || o->kind == IR_ST_MEM)
                        && o->mem.kind == IR_MEM_VREG && o->mem.base == i))
                    uses++;
            }
        if (!moved && uses >= min_uses) mask |= 1u << ord;
    }
    return mask;
}


/* Rough size of a body in bytes-ish units, for deciding whether inlining an
   unmarked function can grow the program: 16-bit and 8-bit operations cost one
   unit, a 32-bit move or conversion three, a 32-bit arithmetic, logic, load or
   store `w4_cost` (eight where the body stays, three where it will be dropped),
   and a 32-bit shift or rotate six (on the 8080 and gbz80 each is a
   run of instructions). A call costs three plus its arguments. The return and
   the jumps cost nothing or one. */
int ir_inline_cost(const Func *c, int w4_cost)
{
    int cost = 0;

    for (int b = 0; b < c->n_bbs; b++)
        for (int j = 0; j < c->bbs[b].n_ops; j++) {
            const Op *o = &c->bbs[b].ops[j];
            int w = 2;

            if (o->dst >= 0) w = c->vregs[o->dst].width;
            else if (o->src[0] >= 0) w = c->vregs[o->src[0]].width;
            switch (o->kind) {
            case IR_RET: case IR_NOP:
                break;
            case IR_BR: case IR_BR_COND: case IR_BR_ZERO:
                cost += 1;
                break;
            case IR_SHL: case IR_SHR: case IR_ROTL: case IR_ROTR: case IR_SHL_CXOR:
                cost += w >= 4 ? 6 : 2;
                break;
            case IR_CALL:
                cost += 3 + (o->call ? o->call->n_args : 0);
                break;
            case IR_HCALL:
                cost += 3 + (o->hcall ? o->hcall->n_args : 0);
                break;
            case IR_MOV: case IR_LD_IMM: case IR_CONV_ZX: case IR_CONV_SX:
            case IR_CONV_TRUNC:
                cost += w >= 4 ? 3 : 1;
                break;
            default:
                /* A 32-bit arithmetic, logic, load or store is a run of byte or
                   word operations on DEHL, about 8 bytes; `s & 0x7000ffff` inlined
                   was 10 bytes a site against 7 for the call it replaced. */
                cost += w >= 4 ? w4_cost : 1;
                break;
            }
        }
    return cost;
}

int ir_splice_call(Func *f, int cur_bb, const Func *c, const int *args,
                   int n_args, int ret_vreg)
{
    int *vmap = NULL, *bmap = NULL, *order = NULL;
    int  n_param = 0, n_reach = 0, k, i, j;
    char *reach = NULL;

    if (!c || c->n_bbs < 1) return -1;
    for (i = 0; i < c->n_vregs; i++)
        if (c->vregs[i].flags & IR_VREG_PARAM) n_param++;
    if (n_param != n_args) return -1;

    /* reachable blocks, entry first */
    reach = calloc(c->n_bbs, 1);
    order = malloc(c->n_bbs * sizeof(int));
    order[n_reach++] = 0; reach[0] = 1;
    for (k = 0; k < n_reach; k++) {
        const BB *bb = &c->bbs[order[k]];
        int ns = ir_bb_n_succ(bb);
        for (j = 0; j < ns; j++) {
            int t = ir_bb_succ_at(bb, j);
            if (t >= 0 && t < c->n_bbs && !reach[t]) {
                reach[t] = 1; order[n_reach++] = t;
            }
        }
    }
    free(reach);

    vmap = malloc((c->n_vregs ? c->n_vregs : 1) * sizeof(int));
    k = 0;
    for (i = 0; i < c->n_vregs; i++) {
        const VReg *v = &c->vregs[i];
        if (v->flags & IR_VREG_PARAM) { vmap[i] = args[k++]; continue; }
        int nv = ir_vreg_new(f, v->kind, NULL, 0);
        f->vregs[nv].width  = v->width;
        f->vregs[nv].hi_zero = v->hi_zero;
        f->vregs[nv].flags  = v->flags & ~(IR_VREG_PARAM | IR_VREG_PARAM_IN_PLACE
                                           | IR_VREG_AUTOPUSH);
        vmap[i] = nv;
    }

    int merge = 0;
    int cont  = cur_bb;
    {
        const BB *eb = &c->bbs[0];
        merge = n_reach == 1 && eb->n_ops > 0
             && eb->ops[eb->n_ops - 1].kind == IR_RET
             && eb->ops[eb->n_ops - 1].imm != IR_RET_UNREACH;
    }
    bmap = malloc(c->n_bbs * sizeof(int));
    for (i = 0; i < c->n_bbs; i++) bmap[i] = -1;
    if (merge) {
        bmap[0] = cur_bb;
    } else {
        for (k = 0; k < n_reach; k++) bmap[order[k]] = ir_bb_new(f);
        cont = ir_bb_new(f);
        f->bbs[cont].crit_in = f->bbs[cur_bb].crit_in;
        for (k = 0; k < n_reach; k++)
            f->bbs[bmap[order[k]]].crit_in = f->bbs[cur_bb].crit_in;
        ir_emit_br(&f->bbs[cur_bb], bmap[0]);
    }

    for (k = 0; k < n_reach; k++) {
        const BB *sb = &c->bbs[order[k]];
        int db = bmap[order[k]];

        for (j = 0; j < sb->n_ops; j++) {
            const Op *so = &sb->ops[j];
            BB *bb = &f->bbs[db];

            if (so->kind == IR_RET) {
                if (so->imm == IR_RET_UNREACH) {
                    Op *o = ir_op_emit(bb, IR_RET);
                    *o = *so;
                    o->src[0] = -1;
                    continue;
                }
                if (so->src[0] >= 0 && ret_vreg >= 0) {
                    int sv = vmap[so->src[0]];
                    int sw = f->vregs[sv].width, dw = f->vregs[ret_vreg].width;
                    Op *o = ir_op_emit(bb, sw > dw ? IR_CONV_TRUNC : IR_MOV);
                    o->dst = ret_vreg; o->src[0] = sv;
                }
                if (!merge) ir_emit_br(&f->bbs[db], cont);
                continue;
            }

            Op *o = ir_op_emit(bb, so->kind);
            *o = *so;
            o->dst    = splice_remap(vmap, so->dst);
            o->src[0] = splice_remap(vmap, so->src[0]);
            o->src[1] = splice_remap(vmap, so->src[1]);
            if (o->mem.kind == IR_MEM_VREG)
                o->mem.base = splice_remap(vmap, so->mem.base);
            if (so->mem.port) {          /* the caller frees its own copy */
                PortInfo *pi = malloc(sizeof *pi);
                *pi = *so->mem.port;
                o->mem.port = pi;
            }
            if (so->kind == IR_BR || so->kind == IR_BR_COND
                || so->kind == IR_BR_ZERO) {
                o->label = bmap[so->label];
                if (bb->succ[0] != o->label && bb->succ[1] != o->label) {
                    if (bb->succ[0] < 0) bb->succ[0] = o->label;
                    else if (bb->succ[1] < 0) bb->succ[1] = o->label;
                }
            }
            if (so->call) {
                CallInfo *ci = malloc(sizeof *ci);
                *ci = *so->call;
                ci->args = ir_dup_ints(so->call->args, so->call->n_args);
                ci->arg_pushed_bytes = ir_dup_ints(so->call->arg_pushed_bytes,
                                                   so->call->n_args);
                for (i = 0; i < ci->n_args; i++)
                    ci->args[i] = splice_remap(vmap, ci->args[i]);
                ci->fnptr_vreg = splice_remap(vmap, ci->fnptr_vreg);
                ci->ret_vreg   = splice_remap(vmap, ci->ret_vreg);
                o->call = ci;
            }
            if (so->hcall) {
                HelperInfo *h = malloc(sizeof *h);
                *h = *so->hcall;
                h->args = ir_dup_ints(so->hcall->args, so->hcall->n_args);
                for (i = 0; i < h->n_args; i++)
                    h->args[i] = splice_remap(vmap, h->args[i]);
                h->ret_vreg = splice_remap(vmap, h->ret_vreg);
                o->hcall = h;
            }
            if (so->sw) {
                SwitchInfo *w = malloc(sizeof *w);
                *w = *so->sw;
                w->values    = ir_dup_i64s(so->sw->values, so->sw->n_cases);
                w->target_bb = ir_dup_ints(so->sw->target_bb, so->sw->n_cases);
                for (i = 0; i < w->n_cases; i++)
                    w->target_bb[i] = bmap[w->target_bb[i]];
                w->default_bb = bmap[w->default_bb];
                o->sw = w;
            }
        }
        /* a block that fell through with no terminator is a sink in the
           callee; give the spliced copy the same jump to the continuation */
        if (!merge && (sb->n_ops == 0
                       || !ir_op_is_terminator(sb->ops[sb->n_ops - 1].kind)))
            ir_emit_br(&f->bbs[db], cont);
    }
    /* succ[] of copied conditional branches: ir_emit_br_cond's fall-through
       edge is set by the builder, not by the op; carry the callee's own */
    for (k = 0; k < n_reach && !merge; k++) {
        const BB *sb = &c->bbs[order[k]];
        BB *db = &f->bbs[bmap[order[k]]];
        if (sb->n_ops && sb->ops[sb->n_ops - 1].kind == IR_RET) continue;
        for (j = 0; j < 2; j++) {
            int t = sb->succ[j];
            if (t < 0 || bmap[t] < 0) continue;
            if (db->succ[0] != bmap[t] && db->succ[1] != bmap[t]) {
                if (db->succ[0] < 0) db->succ[0] = bmap[t];
                else if (db->succ[1] < 0) db->succ[1] = bmap[t];
            }
        }
    }
    free(vmap); free(bmap); free(order);
    return cont;
}

/* Free a clone from ir_clone_func: only the deep-allocated arrays/structs and
   the backend outputs the clone's own lowering produced. Shared leaves (SYMBOL,
   PortInfo, interned strings) are NOT freed. Analysis BitSets were already freed
   by the clone's ir_free_liveness at the end of its lowering. */
void ir_free_cloned_func(Func *d)
{
    if (!d) return;
    for (int b = 0; b < d->n_bbs; b++) {
        BB *db = &d->bbs[b];
        for (int o = 0; o < db->n_ops; o++) {
            Op *op = &db->ops[o];
            if (op->call)  { free(op->call->args); free(op->call->arg_pushed_bytes);
                             free(op->call); }
            if (op->hcall) { free(op->hcall->args); free(op->hcall); }
            if (op->sw)    { free(op->sw->values); free(op->sw->target_bb); free(op->sw); }
        }
        free(db->ops);
        free(db->pred);
    }
    free(d->bbs);
    free(d->vregs);
    free(d->vreg_to_phys);
    free(d->vreg_spill_slot);
    free(d->slot_offsets);
    free(d);
}
