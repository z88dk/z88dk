/* ir_lower.c — IR → asm lowerer. lower_op dispatches each IR op to a gen_<opcode>; the register
   caches (HL/DE/BC/A/DEHL) track which vreg lives where so a result can be consumed in-register.
   ir_alloc fills f->vreg_to_phys; the lowerer honours it and otherwise uses frame slots. */

#define PARK_MAX 8   /* nested IR_PR_STACK parks in one BB */
#include "ccdefs.h"     /* real KIND_* / function-modifier flags / c_banked_style
                           — sets DEFINE_H so ir.h uses the actual enum */
#include "ir_lower.h"
#include "ir_analysis.h"
#include "ir_alloc.h"
#include "ir_opt.h"
#include "ir_match.h"
#include "ticks_model.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

/* Global FRAMEPTR opt-in: -1 disabled, 1 IX, 0 IY. Owned by the
   compiler (data.c) but consulted directly here so the lowerer stays
   decoupled from ccdefs.h. */
extern int c_framepointer_is_ix;
extern int c_reserve_iy;   /* platform reserves IY — no IY residency */
extern int c_reserve_ix;   /* platform reserves IX (sp-mode) — no IX residency */
extern char c_debug_entry_points; /* -debug on a no-IX CPU: maintain a global
                                     __debug_framepointer via l_debug_push_frame
                                     so cdb frame offsets are walkable */

/* Per-TU string-literal queue label number. String literal addresses
   emit as `ld hl,i_<litlab>+<offset>` (IR_LD_STR). */
extern int litlab;

/* Debug-info flags. -cc emits a `; "file":line: source` comment + a
   C_LINE directive per source line transition; -gcline (debug-defc)
   emits the C_LINE only. Owned by data.c; both default off.
   When either is on, the interleaved comments/C_LINE directives stop
   copt rules matching across them, so debug builds give up most
   post-emit peephole wins — the standard tradeoff for line info. */
extern int c_intermix_ccode;
extern int c_cline_directive;

/* Emit helpers reused for the C_LINE / comment format. gen_emit_line
   consults globals (Filename / currfn); gen_comment consults lineno.
   Both are emit-time cursors — by lowerer time they sit at EOF, so we
   save/restore around the emit. */
extern void  gen_emit_line(int line);
extern void  gen_comment(const char *message);
extern const char *get_source_line(const char *filename, int n);
extern int   lineno;
extern int   ncmp;
extern int   current_block;
extern FILE *output;   /* gen_emit_line/gen_comment write here via outfmt */

/* Track the (file, line) and scope (level, block) of the last C_LINE we
   emitted so we can suppress duplicates within a contiguous run on the same
   line; a line holding code of two blocks gets a C_LINE for each.
   Reset at the start of every ir_lower_func. */
static const char *cur_emitted_file;
static int         cur_emitted_line;
static int         cur_emitted_level, cur_emitted_block;

/* Source location of the op currently being lowered (set in lower_op,
   independent of C_LINE emit mode). Used to annotate lowering aborts. */
static const char *lower_cur_file;
static int         lower_cur_line;

struct RegState {
    int hl;     /* HL value cache */
    int de;     /* DE value cache; survives DE-preserving emits (load_to_hl,
                   add/sbc hl,de, byte ops), dropped on load_to_dehl / ex de,hl
                   / pop de / calls */
    int dehl;   /* long vreg split across DE(high)/BC(low) — the layout
                   load_to_dehl/store_dehl leave; on a hit load_to_dehl_adj
                   recovers HL with just `ld l,c; ld h,b`, not a full slot load */
    int dehl_stale; /* rs.dehl's vreg slot was NOT written (dead-store/no-spill
                   publish) — the slot cannot be treated as holding the value */
    int bc;     /* BC value cache */
    int a;      /* byte vreg in A */
    int fa;     /* vreg resident in the float accumulator (FA, math48 alt regs) */
    int i64_acc;/* vreg resident in __i64_acc (long long) — a SEPARATE physical
                   store from FA, so its residency is tracked independently */
    int z_from_v;/* vreg id + 1 whose in-memory byte the LAST emitted instruction
                    left Z set from (`dec (hl)`/`dec (ix+d)`); 0 = none. Cleared
                    on every emit, like z_from_a. */
    int z_from_a;/* 1 when the LAST emitted instruction set Z/S from A's current
                    value (an `and`/`or`/`xor` on A). Invalidate-by-default at
                    the vemit chokepoint, like the `a` tracker above: anything
                    else emitted clears it, so a stale claim is impossible. Lets
                    a following truth-test of that byte skip its `or a` — the
                    mask has already set Z. */
};

/* The lowerer's mutable state, grouped into one struct and accessed as
   L.<field> throughout the spine and all #included fragments (one shared
   instance). (bc_args_save[] and the debug-line cursors stay standalone —
   localized, not part of the register-lowering state.) */
typedef struct {
    struct RegState rs;
    /* HL slot-ADDRESS cache (distinct from rs.hl's value cache): the slot
       offset whose address (sp+off) sits in HL, or -1; spadj pins cur_sp_adjust
       so a moved sp misses. Keyed on offset (not vreg) so a coalesced read/
       write of one C var hits. A cached address implies rs.hl==-1 — value and
       address caches are never both live. */
    int cur_hl_addr_off;
    int join_tos_ok;           /* JOIN16 operand load: a TOS word may be popped into DE */
    /* Data-stack depth in bytes from inline long pushes: the z80 stack doubles
       as an operand stack (DEHL = implicit TOS). ir_opt inserts IR_PUSH/
       POP_DEHL_LONG across DEHL-clobbering long live ranges (+4 each); sp-rel
       slot reads add this to compensate. Reset per BB. Stack-consuming helpers
       (l_long_or/add) pop their RHS with no IR_POP — gen_hcall decrements it. */
    int cur_sp_adjust;
    /* Stack-transient spill (IR_PR_STACK): the vregs whose values are currently
       push-parked, outermost first, each with cur_sp_adjust captured right after
       its `push`. cur_sp_adjust is held +2 per park so intervening sp-relative
       slot accesses stay correct. A park is readable only while it is the top
       entry and nothing else was pushed since (stack_parked()); on mismatch the
       read falls through to require_slot (a loud abort, never a silent wrong
       pop). The allocator guarantees the ranges nest, so reads find their park
       at TOS. Reset per BB alongside cur_sp_adjust. */
    int park_v[PARK_MAX], park_adj[PARK_MAX], park_last[PARK_MAX], park_nreads[PARK_MAX], n_park;
    int park_lo[PARK_MAX];      /* [byte-park] a byte pushed in the low half (`push hl`) */
    /* [IR_PARK_VERIFY] Shadow stack depth counted from the EMITTED TEXT, not
       from cur_sp_adjust. Only ~24 of 218 pushes go through emit_sp, so
       cur_sp_adjust cannot see the lowerings that use push/pop as scratch —
       which is exactly the interleaving that makes a park unsafe. pv_depth
       counts every push/pop vemit renders; pv_park_depth is the depth the
       parked word sits at (-1 = no park). Verifier only; no codegen effect. */
    int pv_depth, pv_pd[PARK_MAX], pv_pv[PARK_MAX], pv_n, pv_next_vreg;
    int pv_expect_push, pv_expect_pop;
    /* NO_SLOT byte emergency spill via AF (replaces the old below-sp `ld
       (ix-(frame+1)),a` / sp-1 write). When a slotless byte in A must survive an
       A-clobber (e.g. a store whose address load uses `ld a,(hl+)`), it is parked
       with `push af` and reloaded with `pop af` — a real, interrupt-safe stack
       slot. LIFO stack (nesting: a byte parked inside another's span). Each entry
       records cur_sp_adjust at park so the pop only fires while still TOS. Reset
       per BB. */
    int af_park_vreg[4], af_park_spadj[4], af_park_depth;
    int func_emit_idx, cmp_label_counter, fc_ret_label_counter;
    /* Phase-0 live-range measurement (IR_SPILL_STATS): a slot-traffic proxy
       counted at the vemit chokepoint. spill_ix = fp frame-slot accesses
       (`(ix`/`(iy` operands); spill_sp = sp-relative slot-address computations
       (`add hl,sp`). Reset per function, reported at function-render end. Pure
       measurement — no codegen effect; output stays byte-identical. */
    int spill_ix, spill_sp;
    int cur_func_uses_params;
    int cur_frameless;   /* fp-eligible but no IX frame (params read off sp) */
    int last_add_sp;     /* the last emitted line was an `add sp,d` chain */
    int k_watch;         /* lowering a DEC whose result the 8085 K flag will test */
    int k_live;          /* the K flag still holds that DEC's result */
    /* [hl-mem-carry] HL holds the word at `_hlm_sym + hlm_off`: set by a
       global word load, cleared by any line that may write HL or memory. */
    int hlm_on, hlm_off;
    SYMBOL *hlm_sym;
    /* HL holds the ADDRESS `_hla_sym + hla_off` (left by a folded constant store
       to a global); dropped by any emitted line that may write HL. */
    int hla_on, hla_off;
    SYMBOL *hla_sym;
    /* [hl-pin] A loop bound held in HL for a whole loop. hlpin_watch is set while
       the blocks of that loop are lowered: any emitted line that may write HL
       (or that the effects model does not know) sets hlpin_viol, and the
       function is rendered again without the pin. hlpin_exempt covers the
       pinned compare's own reads of l and h. */
    int hlpin_watch, hlpin_exempt, hlpin_viol, hlpin_used;
    SYMBOL **bb_hlm_sym; int *bb_hlm_off; char *bb_sw_target;
    /* B/C and D/E byte homes have independent residency. B/C homes are
       slotless and never dirty; D/E homes are slot-backed and may be dirty
       while lazy-spill keeps the value in the byte register. */
    int cur_byte_home_vreg, cur_de_byte_home_vreg;
    int cur_de_byte_home_dirty, cur_func_ehome;
    /* DE-home co-design: the general (non-accumulate) width-2 vreg the
       orchestrator keeps in DE across a loop lives in g_hc.de_home.
       cur_home_region_lo/hi is the proven BB span it stays resident. */
    int cur_home_region_lo, cur_home_region_hi, cur_home_exit_flush_bb;
    int fc1_fast;   /* __z88dk_fastcall(1) entry places each arg with one push or move */
    int cur_home_exit_lazy;   /* word home's exit block returns: its flush is deferred */
    int cur_home_exit_dead;   /* the home is dead at the region's sole exit block */
    int *bb_byte_out;
    /* Per-BB A-cache exit tenant: the vreg A holds at BB exit, or -1. Set only
       when a byte compare (cp/or a) left the tested byte in A — word compares
       clobber A (rs.a=-1). A successor reached from single-source agreeing preds
       inherits it (branches preserve A), eliminating per-arm reloads of a byte
       tested in an if/switch chain. */
    int *bb_a_out;
    /* Per-vreg write count (dst defs + POSTSTEP self-steps). A byte cached in A
       after a slot read is only safe if it never changes behind A's back — i.e.
       written exactly once (its def), read-only after. A counter (i++) is
       written more than once, so caching A for it goes stale on the inc. */
    int *vreg_wc;
    /* Parallel to bb_byte_out: was the slot-backed byte home DIRTY (E holds
       the value, slot stale) at this BB's exit? A successor that carries the
       home in must inherit this dirtiness — else its back-edge/merge flush is
       wrongly suppressed and a slot reload reads a stale value. */
    int *bb_byte_out_dirty;
    /* Rematerialization: for a width-2 vreg defined exactly once by LD_IMM or
       LD_SYM (a compile-time constant / static address), remat_def[v] points at
       that defining op. On a cache-miss load the lowerer re-emits `ld rp,<const>`
       instead of a slot reload (cheaper, and the value is loop-invariant so it
       never needs spilling). NULL = not rematerializable. The table is in
       g_hc.remat_def so the alloc-time proof can see it. */
    int lazy_spill_on, pending_spill_v;
    /* Set by rec_end when the just-rendered function's frame is 100% dead
       (every spill slot went unaccessed). The pass driver reads it to re-lower
       the function frameless (frame_size=0). Gate: IR_DEADFRAME. */
    int frame_fully_dead;
    int ss_phase, *ss_op_store, *ss_op_reload, *ss_op_cacheread;
    const signed char *ss_store_dead; const int *ss_op_base;
    int ss_cur_g, ss_pinned;
    /* "the tower": transient per-op lookahead one-shots — set while lowering
       one op to steer the next emit, then consumed. Grouped so they read as
       one unit (and so a leak past an op boundary is greppable / verifiable).
       Most are same-op transient; cur_skip_next_op and cur_branch_test_* are
       the deliberate op-N→op-N+1 forward signals. */
    struct {
        int cur_load_to_dehl_no_hl, cur_load_to_dehl_no_bc;
        int cur_stack_long_top, cur_dehl_inline_push, cur_dehl_inline_push_base_sp;
        int cur_dehl_push_to_stack, cur_store_dehl_bc_dead, cur_dehl_dst_no_bc_stash;
        int cur_store_dehl_stash_dead;   /* next emitting op is a helper call reading dst first */
        /* Fused byte-chain result: the value is already BC=low / DE=high with HL
           NOT holding the low half. Every sink of store_dehl_finalize opens with
           `ld bc,hl` to establish exactly that, so without this flag the fused
           paths have to spend `ld hl,bc` purely to feed it back — 4 bytes and 16
           cycles of round trip per site. Consumed (and cleared) by the sinks. */
        int cur_dehl_bc_is_low;
        int cur_push_dehl_bc_dead, cur_dehl_push_nostash;
        int cur_dehl_dst_dead_safe, cur_dst_dead;
        int cur_remat_def_dead;  /* remat NO_SLOT def with no same-BB reader → skip it */
        int cur_br_value_dead;   /* BR_ZERO/COND: tested value dead after → test in place */
        int cur_branch_test_label, cur_skip_next_op;
        int shl_skip_n, cur_skip_shl_add_hl, cur_skip_shl_byte, cur_skip_shl_bc;
        int cur_hibyte_byte, cur_hibyte_shl;   /* vreg+1 of a deferred high-byte merge, 0 = none */
        /* [IR_SHRNARROW] Bytes of a width-4 shift result that actually
           survive: set only when the shift's SOLE use is a CONV_TRUNC to that
           width, so the high bytes may be left wrong. 0 = all four. */
        int cur_shr_trunc_bytes;
    } la;
} LowerState;

/* Home-cleanliness proof context (ADR 0017, step 3a). The small set of
   allocator-decision facts the DE/byte-home region proof (compute_home_region →
   home_span_valid → op_de_clean[_static] + the de_clean_* predicates) depends on,
   factored OUT of the lowerer state `L` so step 3b can run the SAME proof at
   alloc-time by populating this from the candidate (where `L` doesn't exist).
   During lowering the render sets these exactly as before — same values, now on
   g_hc — so codegen stays byte-identical. */
typedef struct {
    int de_home;          /* general (non-accumulate) DE-home vreg, or -1 */
    int home_is_word;     /* home is a width-2 DE home (vs a byte E/D home) */
    int func_whome;       /* the word DE-home vreg, or -1 */
    int branch_test_kind; /* lookahead branch kind steering a fused compare (0=none) */
    const Op **remat_def; /* per-vreg rematerialising def (LD_IMM/LD_SYM), or NULL */
    const Op **lea_def;   /* per-vreg IR_LEA def (single-def only), or NULL. Lets a
                             load/store through a frame address reach the same
                             `(ix+d)` form a scalar local uses, instead of
                             materialising the address first. */
    const Op **byte_remat; /* per-vreg: a width-1 single-use LD_MEM from a global
                              (IR_MEM_SYM) with no memory-write between def and use
                              — rematerialise `ld a,(sym)` at the use instead of a
                              slot store+reload. Opt-in IR_BYTE_REMAT. */
    const Op **long_rmw_ld; /* per-vreg: the first load of a `g op= h` long read-modify-write on
                               a global; the op that has v as its right operand walks both */
    const Op **long_rmw_st; /* per-vreg: result vreg of such an op -> its store, which is skipped */
    char *long_zx_keep;   /* per-vreg: that producer's user is an ADD/SUB, so its result keeps a slot
                             and is built the ordinary way when the fold cannot happen */
    const Op **long_zx;   /* per-vreg: a width-4 zero-extend of a frame word/byte whose
                             only use is the next long AND/OR/XOR; the extend is
                             skipped and that op reads the source bytes from the frame */
    const Op **wide_mem;  /* per-vreg: a wide float single-use global load read in place at its use */
    const Op **long_mem;  /* per-vreg: a width-4 single-use global load whose next op
                             is the long ADD/SUB/AND/OR/XOR taking it as its right
                             operand; the load is skipped and read at that op */
    const Op **word_mem;  /* per-vreg: a width-2 single-use global load whose next op
                             is the word ADD/SUB taking it as an operand; the load is
                             skipped and read by `ld de,(sym)` at that op */
} HomeCtx;
static HomeCtx g_hc = { .de_home = -1, .func_whome = -1 };

/* Per-vreg lookup in one of the g_hc op tables; NULL when the table is off or
   v is out of range. */
static const Op *hc_lookup(const Func *f, const Op **tbl, int v)
{
    if (!tbl || v < 0 || v >= f->n_vregs) return NULL;
    return tbl[v];
}

/* [byte-remat] The rematerialising global-load op for byte vreg v, or NULL. A call argument is a
   terminal use, so it may be the single use that qualifies the load: re-issuing `ld a,(sym)` at
   the push costs what the slot reload did and drops the spill store and the slot (adr/0044). */
static const Op *byte_remat_of(const Func *f, int v)
{ return hc_lookup(f, g_hc.byte_remat, v); }

/* The first load of a long read-modify-write for long vreg v, or NULL. */
static const Op *long_rmw_ld_of(const Func *f, int v)
{ return hc_lookup(f, g_hc.long_rmw_ld, v); }

/* The deferred zero-extend for long vreg v, or NULL. */
static const Op *long_zx_of(const Func *f, int v)
{ return hc_lookup(f, g_hc.long_zx, v); }

/* The deferred global load for wide (>4 byte) float vreg v, or NULL. */
static const Op *wide_mem_of(const Func *f, int v)
{ return hc_lookup(f, g_hc.wide_mem, v); }

/* Nothing in ops (from, to) of bb can write memory: only ops that cannot, and a
   float helper (registers in, registers out). w4: a four-byte value is being
   read where it is used, which also admits the float helpers. */
static int wm_span_safe(const BB *bb, int from, int to, int w4)
{
    for (int k = from + 1; k < to; k++) {
        switch (bb->ops[k].kind) {
        case IR_NOP: case IR_MOV: case IR_LD_IMM: case IR_LD_SYM:
        case IR_LD_STR: case IR_LEA: case IR_LD_MEM:
        case IR_ADD: case IR_SUB: case IR_RSUB: case IR_AND: case IR_OR:
        case IR_XOR: case IR_SHL: case IR_SHR: case IR_MUL: case IR_NEG:
        case IR_NOT: case IR_CONV_ZX: case IR_CONV_SX: case IR_CONV_TRUNC:
        case IR_CMP_EQ: case IR_CMP_NE: case IR_CMP_LT: case IR_CMP_LE:
        case IR_CMP_GT: case IR_CMP_GE: case IR_CMP_ULT: case IR_CMP_ULE:
        case IR_CMP_UGT: case IR_CMP_UGE:
        case IR_BR: case IR_BR_COND: case IR_BR_ZERO:
        case IR_PUSH_ARG: case IR_ACC_BINOP: case IR_ACC_CMP: case IR_ACC_UNOP:
            break;
        case IR_HCALL: {
            const HelperInfo *h = bb->ops[k].hcall;
            if (!(w4 && h && h->name
                  && (!strncmp(h->name, "l_f32_", 6) || !strncmp(h->name, "l_f16_", 6))))
                return 0;
            break;
        }
        default:
            return 0;
        }
    }
    return 1;
}

/* May op u read four-byte vreg v in place from memory (see wide-mem)? */
static int wm_reader_ok(const Op *u, int v)
{
    if (u->kind == IR_PUSH_ARG || u->kind == IR_RET || u->kind == IR_CALL)
        return 1;
    if (u->kind == IR_MOV && u->src[0] == v) return 1;
    if (u->kind == IR_ST_MEM && u->src[0] == v && u->mem.base != v) return 1;
    if (u->kind == IR_HCALL && u->hcall
        && u->hcall->n_stacked < u->hcall->n_args
        && u->hcall->args[u->hcall->n_stacked] == v) {
        for (int a = 0; a < u->hcall->n_args; a++)
            if (a != u->hcall->n_stacked && u->hcall->args[a] == v) return 0;
        return 1;
    }
    return 0;
}

/* The deferred global load for long vreg v, or NULL. */
static const Op *long_mem_of(const Func *f, int v)
{ return hc_lookup(f, g_hc.long_mem, v); }

/* The deferred global load for word vreg v, or NULL. */
static const Op *word_mem_of(const Func *f, int v)
{ return hc_lookup(f, g_hc.word_mem, v); }

/* Format the global operand of a byte-remat load into buf as `_sym[+off]`.
   A short buffer must not keep a prefix: the assembler would bind another name. */
static void byte_remat_symstr(char *buf, size_t n, const Op *o)
{
    const char *pfx = ir_sym_prefix(o->mem.sym), *nm = ir_sym_name(o->mem.sym);
    int w = o->mem.offset ? snprintf(buf, n, "%s%s+%d", pfx, nm, o->mem.offset)
                          : snprintf(buf, n, "%s%s", pfx, nm);
    if (w < 0 || (size_t)w >= n) {
        errorfmt("a symbol name is too long", 1);
        buf[0] = 0;
    }
}

/* Materialise a byte-remat source in A. Global byte loads re-issue the
   absolute memory read; constants load their low byte directly. */
static void emit_byte_remat_to_a(FILE *out, const Op *o);
static int rmw_chain_to_store(const Func *f, const BB *bb, int start, int vreg,
                              SYMBOL *sym, int off);
/* Rematerialise compile-time byte values at __z88dk_sdccdecl argument pushes
   instead of assigning them a frame slot. The values are terminal call-only
   uses; dynamic bytes and ordinary smallc arguments are deliberately excluded.
   */
static int byte_call_only_sdccdecl(const Func *f, int v);
static const Op *byte_imm_origin(const Func *f, int v, int depth);

static LowerState L = {
    .rs = { .fa = -1, .i64_acc = -1 },
    .cur_hl_addr_off = -1, .cur_func_uses_params = 1,
    .cur_byte_home_vreg = -1, .cur_de_byte_home_vreg = -1,
    .cur_func_ehome = -1,
    .cur_home_region_lo = -1, .cur_home_region_hi = -1,
    .cur_home_exit_flush_bb = -1, .pending_spill_v = -1,
};



/* Strip the surrounding quotes that op->file carries (from `Filename`). */
static const char *lower_unquote(const char *file, char *buf, size_t n)
{
    if (!file || !*file) return NULL;
    size_t len = strlen(file);
    if (len >= 2 && file[0] == '"' && file[len-1] == '"') { file++; len -= 2; }
    if (len >= n) len = n - 1;
    memcpy(buf, file, len);
    buf[len] = 0;
    return buf;
}

/* Prefix a lowering-abort message with `file:line: ` (when known) and,
   after the message, echo the offending source line. Call as:
     ir_lower_loc(); fprintf(stderr, "ir_lower: ...\n"); ir_lower_src(); */
static void ir_lower_loc(void)
{
    char path[512];
    const char *file = lower_unquote(lower_cur_file, path, sizeof path);
    if (file && lower_cur_line > 0)
        fprintf(stderr, "%s:%d: error: ", file, lower_cur_line);
}
static void ir_lower_src(void)
{
    char path[512];
    const char *file = lower_unquote(lower_cur_file, path, sizeof path);
    if (!file || lower_cur_line <= 0) return;
    FILE *f = fopen(path, "r");
    if (!f) return;
    char buf[512];
    int cur = 0;
    while (fgets(buf, sizeof buf, f)) {
        if (++cur != lower_cur_line) continue;
        size_t len = strlen(buf);
        while (len && (buf[len-1] == '\n' || buf[len-1] == '\r')) buf[--len] = 0;
        const char *p = buf;
        while (*p == ' ' || *p == '\t') p++;
        fprintf(stderr, "    %s\n", p);
        break;
    }
    fclose(f);
}

static void emit_op_cline(FILE *out, const Op *op)
{
    if (!c_intermix_ccode && !c_cline_directive) return;
    if (!op || op->line <= 0) return;
    int same_line = op->line == cur_emitted_line && op->file == cur_emitted_file;
    /* under -debug, a scope change within a line gets a C_LINE of its own */
    if (same_line && (!c_cline_directive
                      || (op->level == cur_emitted_level && op->block == cur_emitted_block)))
        return;
    int saved_lineno = lineno;
    int saved_ncmp = ncmp, saved_block = current_block;
    lineno = op->line;
    ncmp = op->level;           /* gen_emit_line prints the op's own scope */
    current_block = op->block;
    /* gen_comment/gen_emit_line write via outfmt to the global `output`.
       Instructions go to the buffered `out` (a memstream flushed at
       function end), so writing the C_LINE/comment straight to `output`
       would dump them all ahead of the code (and the recording pass's
       too). Redirect `output` to `out` so they interleave correctly and
       the discarded pass-1 render swallows its own. */
    FILE *saved_output = output;
    output = out;
    if (c_intermix_ccode && op->file && !same_line) {
        const char *src = get_source_line(op->file, op->line);
        if (src) gen_comment(src);
    }
    gen_emit_line(op->line);
    output = saved_output;
    lineno = saved_lineno;
    ncmp = saved_ncmp;
    current_block = saved_block;
    cur_emitted_line = op->line;
    cur_emitted_file = op->file;
    cur_emitted_level = op->level;
    cur_emitted_block = op->block;
}

/* ----- Tiny emit helpers ------------------------------------------------ */

/* Clobber mask for emit_c(): declares which register caches an emitted
   instruction destroys, so the invalidation happens at the emit site and
   can't be forgotten. Each bit maps to the matching invalidate_* routine
   (apply_clobbers below). Bits compose: CLOB_HL|CLOB_BC == invalidate_hl_bc(). */
typedef enum {
    CLOB_NONE = 0,
    CLOB_HL   = 1,   /* invalidate_hl_cache(): HL+DE+DEHL+A+FA, flushes pending HL spill */
    CLOB_BC   = 2,   /* invalidate_bc_cache() */
    CLOB_A    = 4,   /* invalidate_a_cache() */
    CLOB_DE   = 8,   /* invalidate_de_cache(): DE+DEHL */
} Clobber;

static void apply_clobbers(Clobber c);
static int wide_acc_result_dead_in_acc(const Func *f, int v);
static void compute_no_slot_wide(Func *f);
/* [acc-prepush] Wide values pushed at their def and not yet consumed by their
   acc op, innermost last (wide_prepush). */
static int wpp_stack[8];
static char wpp_x[8];         /* held in __i64_extra, not on the stack */
static int acc_late_partner(const Func *f, const BB *bb, int j, int dst);
static int wpp_n;
static int wide_prepush(FILE *out, const Func *f, int v);
static int wide_prepush_target(const Func *f, const BB *bb, int j, int v);
/* [f32-prepush] 4-byte helper operands pushed at their def, innermost last,
   with cur_sp_adjust right after each push. */
static int dpp_v[8], dpp_sp[8];
static int dpp_n;
static int dpp_next;   /* set by the lookahead: push this op's DEHL result */
static int f32_stack_v[8], f32_stack_sp[8], f32_stack_n;
/* [IR_ACCDROP_VERIFY] Inert: report a slot read of a wide value whose store
   was dropped earlier in the same render (the consumer lost the accumulator
   before it looked). */
static int accdrop_verify = -1;
static unsigned accdrop_epoch;
static unsigned *accdrop_at;
static int accdrop_cap;
static void accdrop_begin(const Func *f)
{
    if (accdrop_verify < 0) accdrop_verify = getenv("IR_ACCDROP_VERIFY") != NULL;
    if (!accdrop_verify) return;
    accdrop_epoch++;
    if (f->n_vregs > accdrop_cap) {
        unsigned *n = realloc(accdrop_at, (size_t)f->n_vregs * sizeof *n);
        if (!n) return;
        for (int i = accdrop_cap; i < f->n_vregs; i++) n[i] = 0;
        accdrop_at = n; accdrop_cap = f->n_vregs;
    }
}
static void accdrop_mark(int v, int dropped)
{
    if (accdrop_verify > 0 && v >= 0 && v < accdrop_cap)
        accdrop_at[v] = dropped ? accdrop_epoch : 0;
}
static void accdrop_check_read(const Func *f, int v)
{
    if (accdrop_verify > 0 && v >= 0 && v < accdrop_cap
        && accdrop_at[v] == accdrop_epoch)
        fprintf(stderr, "IR_ACCDROP_VERIFY: %s reads v%d's slot after its store was dropped\n",
                f->fn ? ir_sym_name(f->fn) : "?", v);
}

/* IR_SPILL_STATS (Phase-0 measurement): -1 = not yet probed, else 0/1. */
static int spill_stats_on = -1;
/* IR_EMIT_TRACE (copt-audit): log each HL-bus staging emit with the IR op-kind
   being lowered, mapping copt staging-rule fires back to their gen_* path. */
static int emit_trace_on = -1;
static const Op *lower_cur_op;   /* the op currently being lowered */

/* IR_VERIFY (LRA Phase-0): per-op capture of emitted instruction text so the
   op_clobbers model can be cross-checked against what the emitter actually
   writes. Inert (no codegen change); only active under IR_VERIFY. */
static int  verify_on = -1;
static char verify_buf[8192];
static int  verify_len;
/* Lines buffered for the current op, and for HL, DE, BC, A the value of that count
   when the cache belief was last (re)set. A belief set AFTER the last write to its
   register is the lowerer re-establishing it (a reload of the claimed vreg), which
   is not a stale cache. */
static int  verify_nlines;
static int  belief_line[4];

/* IR_CLOB_VERIFY (inert, log-only): flag where an op's emitted code ACTUALLY
   writes a physical reg (per lra_line_writes — the SAME decomposer ir_verify_op
   uses, so no new asm parser) yet the residency cache (rs.hl/de/bc/a) still
   claims the pre-op vreg — i.e. a stale cache the lowering forgot to invalidate.
   Cross-op only (a prior op's belief surviving an op that writes the reg). Reuses
   the IR_VERIFY per-op asm buffering + rs.* snapshot taken at op entry. */
static int  clob_verify_on = -1;
static long clob_verify_count;
static int  clob_snap_hl, clob_snap_de, clob_snap_bc, clob_snap_a;
/* Set by the call lowering when its own `pop bc` restores a BC that an earlier op
   (the first pre-pushed argument) saved. The save and the restore are then in
   different ops, which the per-op push/pop pairing below cannot see. */
static int  clob_call_bc_restored;

/* Unified instruction-effects query (P0 Step 2 — decomposer consolidation).
   ONE query every consumer uses (ir_verify_op, IR_CLOB_VERIFY, the re-renderer's
   park sweep, the a-carry A-invalidator in vemit), COMPOSING the two
   single-responsibility kernels — lra_line_writes (whole-reg WRITE mask) and
   bc_line_effect (sub-register B/C reads/writes + park/control) — plus the
   value-change refinements. So an asm line is decomposed in one place; the
   kernels are its private implementation. Declared here (above vemit) so the
   A-carry invalidator can query the just-emitted line's effect on A. */
typedef struct {
    RegMask writes;     /* whole-reg writes (lra_line_writes) */
    RegMask self_pres;  /* subset of writes whose VALUE is preserved (`or a`,`and a`) */
    RegMask stepped;    /* subset of writes that are an in-place inc/dec */
    RegMask swapped;    /* subset of writes that are a reg-reg exchange */
    int unknown;
    /* sub-register B/C (the park-liveness sweep needs B and C tracked separately) */
    int b_read, c_read, b_write, c_write;
    /* sub-register D/E, for the 8085 slot-load DE park. Tracked apart from the
       pair because that park exists to protect a consumer which may read only
       E — a byte staged there is invisible to the whole-pair residency cache,
       which is exactly what made the cache-based version of this test unsound. */
    int d_read, e_read, d_write, e_write;
    int park;           /* the exact `ld bc,hl` low-half stash */
    int is_boundary;    /* ret/reti/retn — BC dead at exit (result ABI is DE:HL) */
    int is_call;        /* jp/jr/djnz/call/rst — a successor may read BC */
} InstrEffects;
static InstrEffects instr_effects(const char *line);
static void ex_swap_effects(char **lines, int n, const char *drop, int i,
                            InstrEffects *e);

/* The HL/DE tracker may only drop a belief whose value is RECOVERABLE without it: the tenant has a
   spill slot, or is rematerialisable (a NO_SLOT symbol address whose load re-derives via `ld hl,_sym`).
   A NO_SLOT register HOME (PR_HL/PR_DE) is the value's sole home and this per-line tracker cannot see
   multi-line preservation (`push hl;…;pop hl` reads as a clobber on the `pop`), so dropping it would
   strand the value. Register homes are the lowerer's to manage. */
static const Func *cur_lazy_func;   /* fwd; defined below (the func being lowered) */
static int  vreg_is_remat(const Func *f, int vreg);   /* fwd; def in analysis.inc.c */
static int  hlde_belief_droppable(int v)
{
    const Func *f = cur_lazy_func;
    if (!f || v < 0) return 0;
    if (f->vreg_spill_slot && f->vreg_spill_slot[v] >= 0) return 1;
    /* A value homed in BC or an index register is only copied into HL/DE (`ld bc,hl` after the load), so
       the belief is a cache of that home and recoverable from it. Keeping it past an HL write made a
       stacked byte argument's `ld l,a` leave the call target believed to be in HL. */
    if (f->vreg_to_phys
        && (f->vreg_to_phys[v] == IR_PR_BC || f->vreg_to_phys[v] == IR_PR_IX || f->vreg_to_phys[v] == IR_PR_IY))
        return 1;
    /* An IN-PLACE PARAM is recoverable too: its memory home is the caller's frame, reached by slot_off()
       via param_caller_off, though vreg_spill_slot is -1 for it. Missing them kept gen_st_mem's DE-direct
       path off for `p->field = param` (the store went through HL, evicted the base and paid a park).
       A NO_SLOT vreg whose only home is a register is still excluded. */
    if (f->vregs && (f->vregs[v].flags & IR_VREG_PARAM_IN_PLACE)) return 1;
    return vreg_is_remat(f, v);
}
/* A function may be lowered more than once (a throw-away pass 1, then a final pass,
   and some retries after that), and only the last render's code is kept. Hold each
   function's reports and drop them if the same function is rendered again, so a
   report always describes code that is actually emitted. */
static char        clob_pend[16384];
static int         clob_pend_len, clob_pend_n;
static const Func *clob_pend_f;
static void clob_pend_flush(void)
{
    if (clob_pend_len) fputs(clob_pend, stderr);
    clob_verify_count += clob_pend_n;
    clob_pend_len = 0; clob_pend[0] = 0; clob_pend_n = 0; clob_pend_f = NULL;
}
static void clob_render_begin(const Func *f)
{
    if (f == clob_pend_f) { clob_pend_len = 0; clob_pend[0] = 0; clob_pend_n = 0; }
    else clob_pend_flush();
    clob_pend_f = f;
}
static void clob_verify_report(void)
{
    clob_pend_flush();
    fprintf(stderr, "IR_CLOB_VERIFY: %ld cross-op stale-cache site(s)\n",
            clob_verify_count);
}

/* IR_EMIT_TRACE: when the lowerer emits an HL-centric-bus staging instruction
   (ex de,hl / DEHL park / HL<->DE copy / push hl;pop de), log the IR op-kind
   being lowered (-> which gen_* path) + source line. Maps each copt staging-rule
   fire back to its emitting lowerer path. Inert unless IR_EMIT_TRACE is set. */
static void emit_trace_check(const char *buf)
{
    static const char *const stg[] = {
        "ex\tde,hl", "ld\tbc,hl", "ld\tde,hl", "ld\td,h", "ld\te,l",
        "push\thl", "pop\tde", "ld\thl,bc", "ld\tl,c", "ld\th,b", 0 };
    for (int i = 0; stg[i]; i++)
        if (strcmp(buf, stg[i]) == 0) {
            char path[256];
            const char *file = lower_unquote(lower_cur_file, path, sizeof path);
            fprintf(stderr, "EMIT_TRACE\t%s\t%s\t%s:%d\n",
                    buf, lower_cur_op ? ir_op_name(lower_cur_op->kind) : "?",
                    file ? file : "?", lower_cur_line);
            return;
        }
}

/* [IR_FRAMEPROBE] Emit-site frame-access accounting: note_slot_use records which vreg a slot access
   belongs to and whether the read is redundant; vemit sees the instruction that comes out. Counting at
   the emit site makes the numbers convertible to bytes (rec_slotuse overcounts 1.5x-3.6x). Byte model
   for one (ix/iy+d) instruction: 3, 6 when the other operand is a 16-bit pair, 4 for an immediate byte
   store. */
static int  fh_cur_v = -1;      /* vreg of the slot access in progress */
static int  fh_cur_red = 0;     /* ...and whether that read was redundant */
static int  fh_nv;              /* bound for the two arrays below */
static int *rec_fh_bytes;       /* bytes of frame access attributed to v */
static int *rec_fh_redbytes;    /* ...of which, on redundant reads */
static int  frameprobe_on(void);

static int frameprobe_line_bytes(const char *b)
{
    if (!strstr(b, "(ix") && !strstr(b, "(iy")) return 0;
    /* 16-bit pair operand -> two accesses */
    if (strstr(b, ",hl") || strstr(b, ",de") || strstr(b, ",bc")
        || strstr(b, "hl,(") || strstr(b, "de,(") || strstr(b, "bc,("))
        return 6;
    /* `ld (ix+d),<imm>` — DD 36 d n */
    const char *c = strstr(b, "),");
    if (c && (c[2] == '-' || (c[2] >= '0' && c[2] <= '9'))) return 4;
    return 3;
}

/* [IR_PARK_VERIFY] Inert tripwire for the IR_PR_STACK park's TOS invariant. stack_parked() only
   checks that cur_sp_adjust is unchanged, which is not a TOS test: most push/pop sites bypass emit_sp.
   This counts push/pop off the rendered text and reports STEAL (another `pop` takes the parked word,
   see STORE_ORDER_PLAN.md) and DEPTH (the park's own pop fires at the wrong depth). A balanced
   push/pop pair between park and use leaves cur_sp_adjust untouched yet consumes the word. */
static long pv_steal, pv_depth_bad, pv_parks, pv_orphan;
static void park_verify_report(void)
{
    fprintf(stderr, "IR_PARK_VERIFY parks=%ld steal=%ld depth_mismatch=%ld orphan=%ld\n",
            pv_parks, pv_steal, pv_depth_bad, pv_orphan);
}
static int park_verify_on = -1;
/* `push xx` / `pop xx` off the emitted line; +1/-1/0 in words. */
static int pv_line_delta(const char *b)
{
    while (*b == '\t' || *b == ' ') b++;
    if (!strncmp(b, "push", 4)) return 1;
    if (!strncmp(b, "pop", 3))  return -1;
    return 0;
}

static int hlm_enabled(void)
{
    return !opt_disabled("hl-mem-carry");
}

/* [hl-mem-carry] A line keeps "HL holds the global word" only if it has no
   memory operand, is no call/rst/return, and does not write HL. */
static int hlm_line_keeps(const char *line)
{
    char m[16]; size_t k = 0;
    const char *p = line;
    while (*p == ' ' || *p == '\t') p++;
    while (p[k] && p[k] != '\t' && p[k] != ' ' && k + 1 < sizeof m) { m[k] = p[k]; k++; }
    m[k] = 0;
    if (strchr(line, '(')) return 0;
    if (!strcmp(m, "call") || !strcmp(m, "rst") || !strncmp(m, "ret", 3)
        || !strncmp(m, "ex", 2) || (!strncmp(m, "ld", 2) && strstr(line, "hl"))
        || !strcmp(m, "pop") || !strcmp(m, "defw") || !strcmp(m, "defb"))
        return 0;
    if (!strcmp(m, "jp") || !strcmp(m, "jr")) return 1;   /* to a label */
    InstrEffects e = instr_effects(line);
    if (e.unknown || e.is_call || (e.writes & IR_R_HL)) return 0;
    return 1;
}

/* Set while an access to a volatile is lowered. */
static int vol_access;

/* Is the line a load or a store of memory that has no mark yet? */
static int line_wants_vol_mark(const char *l)
{
    const char *comma = strchr(l, ',');

    return !strncmp(l, "ld\t", 3) && (l[3] == '(' || (comma && comma[1] == '('))
        && !strstr(l, ";volatile");
}

static void vemit(FILE *out, const char *fmt, va_list ap)
{
    if (spill_stats_on < 0) spill_stats_on = getenv("IR_SPILL_STATS") ? 1 : 0;
    if (verify_on < 0)      verify_on      = getenv("IR_VERIFY") ? 1 : 0;
    if (clob_verify_on < 0) { clob_verify_on = getenv("IR_CLOB_VERIFY") ? 1 : 0;
                              if (clob_verify_on) atexit(clob_verify_report); }
    if (emit_trace_on < 0)  emit_trace_on  = getenv("IR_EMIT_TRACE") ? 1 : 0;
    if (park_verify_on < 0) { park_verify_on = getenv("IR_PARK_VERIFY") ? 1 : 0;
                              if (park_verify_on) atexit(park_verify_report); }
    /* Fully-expanded instruction text. Buffer only when a probe is on; the
       emitted bytes are unchanged. */
    char buf[256];
    va_list ap2; va_copy(ap2, ap);
    vsnprintf(buf, sizeof buf, fmt, ap2);
    va_end(ap2);
    if (spill_stats_on) {
        if (strstr(buf, "(ix") || strstr(buf, "(iy")) L.spill_ix++;
        if (strstr(buf, "add\thl,sp")) L.spill_sp++;
    }
    if (frameprobe_on() && rec_fh_bytes && fh_cur_v >= 0 && fh_cur_v < fh_nv) {
        int nb = frameprobe_line_bytes(buf);
        if (nb) {
            rec_fh_bytes[fh_cur_v] += nb;
            if (fh_cur_red) rec_fh_redbytes[fh_cur_v] += nb;
        }
    }
    if ((verify_on || clob_verify_on || getenv("IR_HOME_SLOT_VERIFY"))
        && verify_len + (int)strlen(buf) + 2 < (int)sizeof verify_buf)
        { verify_len += snprintf(verify_buf + verify_len,
                               sizeof verify_buf - verify_len, "%s\n", buf);
          verify_nlines++; }
    if (emit_trace_on) emit_trace_check(buf);
    if (park_verify_on) {
        int d = pv_line_delta(buf);
        if (d > 0) {
            L.pv_depth++;
            if (L.pv_expect_push) {          /* this push IS the park */
                if (L.pv_n < PARK_MAX) {
                    L.pv_pd[L.pv_n] = L.pv_depth;
                    L.pv_pv[L.pv_n] = L.pv_next_vreg;
                    L.pv_n++;
                }
                L.pv_expect_push = 0; pv_parks++;
            }
        } else if (d < 0) {
            if (L.pv_expect_pop) {           /* a park's designated pop */
                if (L.pv_n > 0 && L.pv_depth != L.pv_pd[L.pv_n - 1]) {
                    pv_depth_bad++;
                    fprintf(stderr, "PARK_DEPTH fn=%s v%d parked_at=%d popped_at=%d\n",
                            (cur_lazy_func && cur_lazy_func->fn) ? ir_sym_name(cur_lazy_func->fn) : "?",
                            L.pv_pv[L.pv_n - 1], L.pv_pd[L.pv_n - 1], L.pv_depth);
                }
                if (L.pv_n > 0) L.pv_n--;
                L.pv_expect_pop = 0;
            } else {
                for (int k = 0; k < L.pv_n; k++) {
                    if (L.pv_depth != L.pv_pd[k]) continue;
                    pv_steal++;              /* somebody else took the park */
                    fprintf(stderr, "PARK_STEAL fn=%s v%d at_depth=%d by: %s\n",
                            (cur_lazy_func && cur_lazy_func->fn) ? ir_sym_name(cur_lazy_func->fn) : "?",
                            L.pv_pv[k], L.pv_depth, buf);
                    L.pv_n = k;
                    break;
                }
            }
            L.pv_depth--;
        }
        L.pv_expect_push = L.pv_expect_pop = 0;
    }
    /* Invalidate-by-default A tracker: keep rs.a only if this line PROVABLY preserves A (it is
       recognised and either does not write A or self-preserves it, e.g. `or a`). An unknown or
       A-writing line drops the belief, so an incomplete recogniser loses bytes, never
       correctness (adr/0046). cache_a after an establishing `ld a,…` re-sets rs.a. HL and DE
       are tracked the same way below, and `ex de,hl` is not a clobber (swap_hl_de_caches). */
    if (L.rs.a >= 0 || L.rs.hl >= 0 || L.rs.de >= 0) {
        InstrEffects e = instr_effects(buf);
        if (L.rs.a >= 0
            && (e.unknown || ((e.writes & IR_R_A) && !(e.self_pres & IR_R_A))))
            L.rs.a = -1;
        {
            /* HL: respect the lazy word spill — while a spill is pending the
               choke owns HL and flushes before the physical clobber, so the
               belief there is the choke's to manage, not ours. */
            if (L.rs.hl >= 0 && L.pending_spill_v < 0
                && hlde_belief_droppable(L.rs.hl)
                && (e.unknown || ((e.writes & IR_R_HL)
                                  && !(e.self_pres & IR_R_HL)
                                  && !(e.swapped & IR_R_HL))))
                L.rs.hl = -1;
            if (L.rs.de >= 0
                && hlde_belief_droppable(L.rs.de)
                && (e.unknown || ((e.writes & IR_R_DE)
                                  && !(e.self_pres & IR_R_DE)
                                  && !(e.swapped & IR_R_DE))))
                L.rs.de = -1;
        }
    }
    /* Invalidate rs.z_from_a by default: every emitted line clears the claim,
       and the byte-ALU emitter re-asserts it immediately after its own emit.
       The mnemonic cannot be read off `fmt` — the ALU forms pass it as an
       ARGUMENT ("%s%u" with pfx="and\t"), so the format string does not carry
       it. */
    L.rs.z_from_a = 0;
    L.rs.z_from_v = 0;
    L.last_add_sp = 0;
    if (L.k_watch || L.k_live) {
        /* The 8085 K flag is set by `dec rr` and kept by loads, exchanges and
           stack moves; anything else (inc rr, add hl,sp, ...) may change it. */
        char kb[96];
        va_list ap5; va_copy(ap5, ap);
        vsnprintf(kb, sizeof kb, fmt, ap5);
        va_end(ap5);
        if (!strncmp(kb, "dec\t", 4) && (!strncmp(kb + 4, "hl", 2) || !strncmp(kb + 4, "bc", 2)
                                         || !strncmp(kb + 4, "de", 2)))
            L.k_live = 1;
        else if (strncmp(kb, "ld\t", 3) && strncmp(kb, "ex\t", 3)
                 && strncmp(kb, "push\t", 5) && strncmp(kb, "pop\t", 4))
            L.k_live = 0;
    }
    if (L.hlm_on) {
        char hb[128];
        va_list ap3; va_copy(ap3, ap);
        vsnprintf(hb, sizeof hb, fmt, ap3);
        va_end(ap3);
        if (!hlm_line_keeps(hb)) L.hlm_on = 0;
    }
    if (L.hla_on) {
        char hb[128];
        va_list ap4; va_copy(ap4, ap);
        vsnprintf(hb, sizeof hb, fmt, ap4);
        va_end(ap4);
        InstrEffects e = instr_effects(hb);
        if (e.unknown || (e.writes & IR_R_HL)) L.hla_on = 0;
    }
    if (L.hlpin_watch && !L.hlpin_exempt) {
        char hb[128];
        va_list ap6; va_copy(ap6, ap);
        vsnprintf(hb, sizeof hb, fmt, ap6);
        va_end(ap6);
        InstrEffects e = instr_effects(hb);
        if (e.unknown || (e.writes & IR_R_HL)) L.hlpin_viol = 1;
    }
    fputc('\t', out);
    vfprintf(out, fmt, ap);
    /* Marked for copt: see vol_stamp(). A line that only fetches the address gets the
       mark too, which does no harm. */
    if (vol_access && line_wants_vol_mark(buf)) fputs("\t;volatile", out);
    fputc('\n', out);
}

static void emit(FILE *out, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vemit(out, fmt, ap);
    va_end(ap);
}

/* Word copies between HL, DE and BC. `ld de,hl` and friends assemble to the same bytes as
   the 8-bit pair everywhere except Rabbit 4000/6000, where they are one byte against four.
   The copt rules that matched the pair as text match these forms (#G4, #GB1-#GB6, #DE7, #285e). */
static void emit_hl_to_de(FILE *out)
{
    emit(out, "ld\tde,hl");
}

static void emit_de_to_hl(FILE *out)
{
    emit(out, "ld\thl,de");
}

static void emit_hl_to_bc(FILE *out)
{
    emit(out, "ld\tbc,hl");
}
static void emit_bc_to_hl(FILE *out)
{
    emit(out, "ld\thl,bc");
}

/* Emit a clobbering instruction. The declared clobbers apply first, so a pending lazy
   spill is flushed while HL still holds the value. */
static void emit_c(FILE *out, Clobber c, const char *fmt, ...)
{
    apply_clobbers(c);
    va_list ap;
    va_start(ap, fmt);
    vemit(out, fmt, ap);
    va_end(ap);
}

/* Emit an sp-moving instruction and record its delta in cur_sp_adjust (a push shifts
   sp-relative slots +2, a pop -2) so the tracked offset can't desync from the push/pop. */
static void emit_sp(FILE *out, int sp_delta, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vemit(out, fmt, ap);
    va_end(ap);
    L.cur_sp_adjust += sp_delta;
}

/* Labels carry func_emit_idx so they don't collide across functions in a module. */
static void emit_bb_label(FILE *out, int bb_id)
{
    fprintf(out, "L_f%d_bb_%d:\n", L.func_emit_idx, bb_id);
}

/* Jump threading: rewrite the target number of a `\tjp\t[cc,]L_f<idx>_bb_<n>` line per thr[].
   Only `jp` lines change; the prefix, condition and comment are kept. */
static void thread_jp_line(FILE *out, const char *line, const int *thr, int max_bb)
{
    if (strncmp(line, "\tjp\t", 4) != 0) { fputs(line, out); return; }
    char *p = strstr(line, "_bb_");
    if (!p || p[4] < '0' || p[4] > '9') { fputs(line, out); return; }
    int n = 0; const char *q = p + 4;
    while (*q >= '0' && *q <= '9') n = n * 10 + (*q++ - '0');
    if (n > max_bb || thr[n] < 0 || thr[n] == n) { fputs(line, out); return; }
    fwrite(line, 1, (size_t)(p + 4 - line), out);   /* up to and incl `_bb_` */
    fprintf(out, "%d", thr[n]);                      /* threaded target */
    fputs(q, out);                                   /* rest (`:`... no — operand tail/comment) */
}

/* May `s` sit between a dead register copy and the reload that kills it? Only a label,
   blank, comment or C_LINE marker: none touches HL or DE, and a label's extra arrival
   edges all run the same reload. An instruction or other directive ends the lookahead. */
static int hlde_skippable_between(const char *s)
{
    if (s[0] == '\n' || s[0] == '\r' || s[0] == ';') return 1;
    if (strncmp(s, "\tC_LINE", 7) == 0) return 1;
    if (s[0] != '\t' && s[0] != ' ') {           /* label def `NAME:` */
        const char *c = strchr(s, ':');
        if (c && (c[1] == '\n' || c[1] == '\r' || c[1] == '\0')) return 1;
    }
    return 0;
}

/* True when `r` names this pair and nothing more; a primed register (`hl'`) is a different one. */
static int pair_operand_exact(const char *r, const char *pair)
{
    size_t n = strlen(pair);
    if (strncmp(r, pair, n) != 0) return 0;
    char c = r[n];
    return c == '\0' || c == '\n' || c == '\r' || c == ','
        || c == ' ' || c == '\t' || c == ';';
}

/* Does `s` overwrite the whole pair without reading it (`ld <pair>,<x>` with x not (hl),
   or `pop <pair>`)? Then a preceding one-way copy into it is dead. */
static int hlde_full_reload(const char *s, const char *pair)
{
    char pat[12];
    snprintf(pat, sizeof pat, "\tld\t%s,", pair);
    if (strncmp(s, pat, strlen(pat)) == 0 && !strstr(s, "(hl")) return 1;
    if (strncmp(s, "\tpop\t", 5) == 0 && pair_operand_exact(s + 5, pair)) return 1;
    return 0;
}

/* ---- branch relaxation: `jp` -> `jr` for in-range local targets ---------- */
/* Relaxing an UNCONDITIONAL jump is a per-CPU question: it is taken every time, so it
   cannot amortise a slower form, and on z80/z80n `jr` is slower than `jp`. A conditional
   branch can amortise it, so those are relaxed everywhere. Timings: ADR 0033.
   `--opt-jr-uncond` and `--opt-code-size` ask for the shorter form regardless. */
static int relax_uncond_ok(void)
{
    return c_opt_code_size || c_opt_jr_uncond || IS_GBZ80() || IS_EZ80() || IS_KC160() || IS_RABBIT()
        || c_cpu == CPU_Z180;
}

/* 8080/8085 have no `jr` at all; every other CPU has the unconditional and nz/z/nc/c forms. */
/* Exact-enough sizes for register-only forms; 0 = not a register form. */
static int relax_fn_has_asm;      /* set per function by filter_relax_branches */
static int relax_tight_sizes(void)
{
    if (IS_RABBIT4K() || IS_808x()) return 0;
    /* 80cc emits no ADL-suffixed (ez80) or prefixed (kc160) forms itself, but
       an __asm block may. */
    if ((IS_EZ80() || IS_KC160()) && relax_fn_has_asm) return 0;
    return 1;
}

static int relax_is_r8(const char *t, size_t k)
{
    return k == 1 && strchr("abcdehl", t[0]) != NULL;
}

static int relax_is_r16(const char *t, size_t k)
{
    return (k == 2 && (!strncmp(t, "bc", 2) || !strncmp(t, "de", 2)
                       || !strncmp(t, "hl", 2) || !strncmp(t, "sp", 2)
                       || !strncmp(t, "af", 2)));
}

/* `s`/`n` = mnemonic, `arg` = operands. Only the shapes below, all <= 2 bytes
   on every CPU relax_tight_sizes() admits. */
static int relax_reg_form_size(size_t n, const char *s, const char *arg)
{
    #define MN(x) (n == strlen(x) && !strncmp(s, x, n))
    char a[32], *c;
    size_t i = 0;
    while (arg[i] && arg[i] != '\n' && arg[i] != '\r' && arg[i] != ';'
           && arg[i] != '\t' && arg[i] != ' ' && i + 1 < sizeof a) {
        a[i] = arg[i]; i++;
    }
    a[i] = '\0';
    c = strchr(a, ',');
    size_t l1 = c ? (size_t)(c - a) : i;
    const char *o2 = c ? c + 1 : NULL;
    size_t l2 = o2 ? strlen(o2) : 0;
    if (MN("ret") || MN("exx") || MN("rla") || MN("rra") || MN("rlca")
        || MN("rrca") || MN("cpl") || MN("scf") || MN("ccf"))
        return (i == 0) ? 2 : 0;
    if ((MN("inc") || MN("dec")) && !c
        && (relax_is_r8(a, l1) || relax_is_r16(a, l1)))
        return 2;
    if ((MN("push") || MN("pop")) && !c && relax_is_r16(a, l1)) return 2;
    if (MN("ex") && c && ((!strncmp(a, "de,hl", 5) && i == 5)
                          || (!strncmp(a, "af,af'", 6) && i == 6)))
        return 2;
    if (MN("ld") && c && relax_is_r8(a, l1) && relax_is_r8(o2, l2)) return 2;
    if ((MN("add") || MN("adc") || MN("sub") || MN("sbc") || MN("and")
         || MN("or") || MN("xor") || MN("cp"))) {
        if (!c && relax_is_r8(a, l1)) return 2;
        if (c && l1 == 1 && a[0] == 'a' && relax_is_r8(o2, l2)) return 2;
        if (MN("add") && c && l1 == 2 && !strncmp(a, "hl", 2)
            && relax_is_r16(o2, l2) && strncmp(o2, "af", 2)) return 2;
    }
    #undef MN
    return 0;
}

/* Upper bound, in bytes, on what `l` assembles to on ANY target. Data
   directives return a blocker so no branch is measured across a table. */
static int relax_line_size(const char *l)
{
    const char *s = l;
    while (*s == '\t' || *s == ' ') s++;
    if (*s == '\0' || *s == '\n' || *s == '\r' || *s == ';') return 0;
    if (s == l) return 0;                       /* col-0: label def / defc */
    /* Assembler directives emit nothing (EXTERN/GLOBAL/defc/C_LINE/...) except
       the data ones, which we refuse to measure across. */
    if (!strncmp(s, "def", 3)) {
        if (!strncmp(s, "defc", 4)) return 0;
        return 4096;                            /* defb/defw/defm/defs: blocker */
    }
    if (!strncmp(s, "EXTERN", 6) || !strncmp(s, "GLOBAL", 6)
        || !strncmp(s, "PUBLIC", 6) || !strncmp(s, "C_LINE", 6)
        || !strncmp(s, "SECTION", 7) || !strncmp(s, "MODULE", 6)
        || !strncmp(s, "INCLUDE", 7))
        return 0;
    const char *e = s;
    while (*e && *e != '\t' && *e != ' ' && *e != '\n') e++;
    size_t n = (size_t)(e - s);
    const char *arg = e;
    while (*arg == '\t' || *arg == ' ') arg++;
    #define MN(x) (n == strlen(x) && !strncmp(s, x, n))
    /* Plain register forms are at most 2 bytes. Rabbit 4000+ is left on the
       loose bound (its extended ALU and SP-relative forms sit behind a prefix),
       as are ez80 and kc160 in a function with an __asm block. */
    if (relax_tight_sizes()) {
        int t = relax_reg_form_size(n, s, arg);
        if (t) return t;
    }
    /* Index-register addressing: 6 (the z80 synthetic `ld rr,(ix+d)` pair). */
    if (strstr(arg, "(ix") || strstr(arg, "(iy")) return 6;
    /* Rabbit's 16-bit logical ops expand to 8. */
    if ((MN("or") || MN("and") || MN("xor") || MN("bool"))
        && (!strncmp(arg, "hl", 2))) return 8;
    /* A 16-bit load from MEMORY is up to 6 (gbz80 has no `ld hl,(nn)` and the
       arch rules expand it; ez80's `ld hl,(hl)` is 6). A plain `ld rr,imm` is
       <= 4 everywhere (worst: z80n `ld ix,0`), so don't over-charge it. */
    if (MN("ld") && strchr(arg, '(') != NULL) return 6;
    /* `add hl,rr` is 1, but `add hl,<imm>` is a z80n synthetic at up to 6. */
    if (MN("add") && !strncmp(arg, "hl,", 3)) {
        const char *o = arg + 3;
        if (strncmp(o, "de", 2) && strncmp(o, "bc", 2) && strncmp(o, "hl", 2)
            && strncmp(o, "sp", 2))
            return 6;
        return 4;
    }
    /* copt may inline a call (see the header comment): charge its worst case. */
    if (MN("call")) return 8;
    /* Everything else in the emitted repertoire is <= 4 on every target; an
       unrecognised mnemonic is charged 8 so a future lowering cannot silently
       invalidate the bound. */
    if (MN("ld") || MN("jp") || MN("jr") || MN("djnz") || MN("push")
        || MN("pop") || MN("inc") || MN("dec") || MN("add") || MN("adc")
        || MN("sub") || MN("sbc") || MN("and") || MN("or") || MN("xor")
        || MN("cp") || MN("ex") || MN("exx") || MN("ret") || MN("reti")
        || MN("retn") || MN("nop") || MN("halt") || MN("di") || MN("ei")
        || MN("neg") || MN("cpl") || MN("scf") || MN("ccf") || MN("rst")
        || MN("im") || MN("rlca") || MN("rrca") || MN("rla") || MN("rra")
        || MN("sla") || MN("sra") || MN("srl") || MN("rl") || MN("rr")
        || MN("rlc") || MN("rrc") || MN("bit") || MN("set") || MN("res")
        || MN("in") || MN("out") || MN("lea") || MN("mlt") || MN("bool")
        || MN("mul") || MN("muls") || MN("muluw")
        || MN("ldi") || MN("ldir") || MN("ldd") || MN("lddr") || MN("swap")
        || MN("daa") || MN("slp"))
        return 4;
    #undef MN
    return 8;
}

/* A label DEFINITION line (`L_f1_bb_3:` at column 0). `defc` aliases are NOT
   definitions at this position — they name a label that lives elsewhere — and
   are excluded by the column-0 identifier test below. */
static int relax_label_name(const char *l, char *buf, size_t bufsz)
{
    if (l[0] == '\t' || l[0] == ' ' || l[0] == ';' || l[0] == '\n') return 0;
    if (!((l[0] >= 'A' && l[0] <= 'Z') || (l[0] >= 'a' && l[0] <= 'z')
          || l[0] == '_')) return 0;
    const char *c = strchr(l, ':');
    if (!c) return 0;
    const char *t = c + 1;
    while (*t == '\r') t++;
    if (*t != '\n' && *t != '\0') return 0;      /* `L:` must end the line */
    size_t n = (size_t)(c - l);
    if (n == 0 || n >= bufsz) return 0;
    memcpy(buf, l, n); buf[n] = '\0';
    return 1;
}

/* `\tjp\t[cc,]TARGET\n` -> condition (or "" when unconditional) + target, but
   only for conditions that HAVE a `jr` form (nz/z/nc/c — po/pe/p/m do not). */
static int relax_jp_parts(const char *l, char *cc, size_t ccsz,
                          char *tgt, size_t tgtsz)
{
    if (strncmp(l, "\tjp\t", 4) != 0) return 0;
    const char *p = l + 4;
    const char *comma = strchr(p, ',');
    cc[0] = '\0';
    if (comma) {
        size_t n = (size_t)(comma - p);
        if (n >= ccsz) return 0;
        memcpy(cc, p, n); cc[n] = '\0';
        if (strcmp(cc, "nz") && strcmp(cc, "z") && strcmp(cc, "nc")
            && strcmp(cc, "c"))
            return 0;                            /* po/pe/p/m: no jr form */
        p = comma + 1;
    }
    size_t i = 0;
    while (p[i] && p[i] != '\n' && p[i] != '\r' && p[i] != '\t'
           && p[i] != ' ' && p[i] != ';') {
        if (i + 1 >= tgtsz) return 0;
        tgt[i] = p[i]; i++;
    }
    if (i == 0) return 0;
    tgt[i] = '\0';
    /* Anything trailing other than a comment means we don't understand it. */
    while (p[i] == ' ' || p[i] == '\t') i++;
    if (p[i] != '\n' && p[i] != '\0' && p[i] != '\r' && p[i] != ';') return 0;
    return 1;
}

/* copt's #JI inverts `jp cc,L / jp M / L:` into `jp !cc,M / L:` (-3b). It needs
   BOTH jumps to still be `jp`, and -3b beats the -2b we would get by relaxing
   the pair, so leave that window alone and let copt have it. Returns 1 when
   line `i` is either jump of such a window. (The `jr`-conditional variants of
   #JI in 80cc_rules.1 still need their second line to be `jp`, so the test
   covers a relaxed conditional too.) */
static int relax_in_ji_window(char **lines, int n, int i)
{
    for (int base = (i > 0 ? i - 1 : 0); base <= i && base + 1 < n; base++) {
        const char *a = lines[base], *b = lines[base + 1];
        int a_cond = (!strncmp(a, "\tjp\t", 4) || !strncmp(a, "\tjr\t", 4))
                     && strchr(a, ',');
        if (!a_cond) continue;
        if (strncmp(b, "\tjp\t", 4) != 0 || strchr(b, ',')) continue;
        /* the conditional's target must be the label that follows the pair */
        char tgt[256], lbl[256];
        const char *p = strchr(a, ',');
        if (!p) continue;
        size_t k = 0;
        p++;
        while (p[k] && p[k] != '\n' && p[k] != '\r' && p[k] != '\t'
               && p[k] != ' ' && p[k] != ';' && k + 1 < sizeof tgt) {
            tgt[k] = p[k]; k++;
        }
        tgt[k] = '\0';
        if (k == 0) continue;
        int j = base + 2;
        while (j < n && (lines[j][0] == '\n' || lines[j][0] == ';'
                         || !strncmp(lines[j], "\tC_LINE", 7))) j++;
        if (j < n && relax_label_name(lines[j], lbl, sizeof lbl)
            && !strcmp(lbl, tgt))
            return 1;
    }
    return 0;
}

/* Read a function's rendered assembly for the whole-function text filters.
   On allocation failure, rewind so the caller can copy the input verbatim. */
static int slurp_lower_lines(FILE *src, char ***lines_out, int *count_out)
{
    char buf[1024];
    char **lines = NULL;
    int n = 0, cap = 0;
    while (fgets(buf, sizeof buf, src)) {
        if (n == cap) {
            cap = cap ? cap * 2 : 256;
            char **nl = realloc(lines, (size_t)cap * sizeof *lines);
            if (!nl) {
                for (int i = 0; i < n; i++) free(lines[i]);
                free(lines);
                rewind(src);
                return 0;
            }
            lines = nl;
        }
        char *line = strdup(buf);
        if (!line) {
            for (int i = 0; i < n; i++) free(lines[i]);
            free(lines);
            rewind(src);
            return 0;
        }
        lines[n++] = line;
    }
    *lines_out = lines;
    *count_out = n;
    return 1;
}

static void copy_lower_stream(FILE *out, FILE *src)
{
    char buf[1024];
    while (fgets(buf, sizeof buf, src)) fputs(buf, out);
}

static void relax_note_fn(const Func *f)
{
    relax_fn_has_asm = 0;
    for (int b = 0; f && b < f->n_bbs; b++)
        for (int o = 0; o < f->bbs[b].n_ops; o++)
            if (f->bbs[b].ops[o].kind == IR_ASM) relax_fn_has_asm = 1;
}

static unsigned char *relax_back;   /* [jr-back-cond] back edge p -> h, n*n */
static int relax_back_n;

/* [jr-back-cond] Single-latch loop headers of f: blocks h with exactly one
   edge p -> h where h dominates p. hdr[] is n_bbs long; returns 0 when it
   cannot tell (then no branch is treated as a back edge). */
static int relax_loop_headers(const Func *f, char *hdr)
{
    int n = f ? f->n_bbs : 0;
    if (n < 1 || n > 400) return 0;
    for (int i = 0; i < n; i++) if (f->bbs[i].id != i) return 0;
    unsigned char *dom = malloc((size_t)n * (size_t)n), *nd = malloc((size_t)n);
    char *reach = calloc((size_t)n, 1);
    int *work = malloc((size_t)n * sizeof(int));
    int ok = dom && nd && reach && work;
    if (ok) {
        int sp = 0; reach[0] = 1; work[sp++] = 0;
        while (sp) {
            int x = work[--sp], ns = ir_bb_n_succ(&f->bbs[x]);
            for (int k = 0; k < ns; k++) {
                int t = ir_bb_succ_at(&f->bbs[x], k);
                if (t >= 0 && t < n && !reach[t]) { reach[t] = 1; work[sp++] = t; }
            }
        }
        memset(dom, 1, (size_t)n * (size_t)n);
        for (int d = 1; d < n; d++) dom[d] = 0;
        for (int again = 1, it = 0; again && it < 64; it++) {
            again = 0;
            for (int b = 1; b < n; b++) {
                if (!reach[b]) continue;
                memset(nd, 1, (size_t)n);
                int np = 0;
                for (int p = 0; p < n; p++) {
                    if (!reach[p]) continue;
                    int ns = ir_bb_n_succ(&f->bbs[p]), e = 0;
                    for (int k = 0; k < ns; k++) if (ir_bb_succ_at(&f->bbs[p], k) == b) e = 1;
                    if (!e) continue;
                    np++;
                    for (int d = 0; d < n; d++) nd[d] &= dom[p * n + d];
                }
                if (!np) memset(nd, 0, (size_t)n);
                nd[b] = 1;
                if (memcmp(nd, &dom[b * n], (size_t)n)) { memcpy(&dom[b * n], nd, (size_t)n); again = 1; }
            }
        }
        /* Count the back edges into each header: a loop with one latch is a
           counting loop whose bottom test is taken on almost every trip; a head
           reached back from many places (an interpreter's dispatch, every
           handler continuing to it) has branches back that are rarely taken. */
        for (int p = 0; p < n; p++) {
            if (!reach[p]) continue;
            int ns = ir_bb_n_succ(&f->bbs[p]);
            for (int k = 0; k < ns; k++) {
                int h = ir_bb_succ_at(&f->bbs[p], k);
                if (h >= 0 && h < n && dom[p * n + h] && hdr[h] < 2) hdr[h]++;
            }
        }
        for (int h = 0; h < n; h++) hdr[h] = hdr[h] == 1;
        /* keep which edges are back edges, for relax_is_back_edge */
        free(relax_back); relax_back = calloc((size_t)n * (size_t)n, 1);
        relax_back_n = relax_back ? n : 0;
        for (int p = 0; relax_back && p < n; p++) {
            if (!reach[p]) continue;
            int ns = ir_bb_n_succ(&f->bbs[p]);
            for (int k = 0; k < ns; k++) {
                int h = ir_bb_succ_at(&f->bbs[p], k);
                if (h >= 0 && h < n && dom[p * n + h]) relax_back[(size_t)p * n + h] = 1;
            }
        }
    }
    free(dom); free(nd); free(reach); free(work);
    return ok;
}

/* The block id of a label `L_fN_bb_K` (exactly), or -1. */
static long relax_bb_id(const char *lbl)
{
    const char *b = strstr(lbl, "_bb_");
    if (!b || strncmp(lbl, "L_f", 3)) return -1;
    char *e; long id = strtol(b + 4, &e, 10);
    return *e == '\0' ? id : -1;
}

/* Is the branch at line i to `tgt` a loop's bottom test: back to a rotated body
   label, or from a block P to the head H of a one-latch loop over an IR back
   edge P -> H (P = the nearest block label above the branch)? A branch back that
   is not on such an edge (a switch's range check threaded to the head) is not. */
static int relax_is_back_edge(char **lines, int i, const char *tgt,
                              const char *hdr, int n)
{
    size_t l = strlen(tgt);
    if (l > 3 && !strcmp(tgt + l - 3, "_rb")) return 1;
    long h = relax_bb_id(tgt);
    if (!hdr || h < 0 || h >= n || !hdr[h] || !relax_back || relax_back_n != n) return 0;
    for (int k = i - 1; k >= 0; k--) {
        char lbl[256];
        if (!relax_label_name(lines[k], lbl, sizeof lbl)) continue;
        long p = relax_bb_id(lbl);
        if (p < 0) continue;              /* a tail-merge or other label: keep looking */
        return p < n && relax_back[(size_t)p * n + h];
    }
    return 0;
}

/* Branch relaxation: every CFG branch is rendered as a 3-byte `jp` (the displacement is unknown at
   render time and z80asm only ever widens); this converts the in-range ones to `jr`. The span model
   is one upper-bound table with no per-CPU branches (z88dk synthetics differ per CPU, r4k moves
   much of the main page behind a prefix): over-estimating costs a conversion, under-estimating
   would be a loud assembler error. `call` is charged 8 because copt runs after us and its only
   growing rules are call substitutions. Regression: test/suites/long_ir/jrelax.c. */
static void filter_relax_branches(FILE *out, FILE *src, const Func *f)
{
    char **lines;
    int n;
    if (!slurp_lower_lines(src, &lines, &n)) {
        copy_lower_stream(out, src);
        return;
    }
    relax_note_fn(f);
    char *hdr = (f && f->n_bbs > 0) ? calloc((size_t)f->n_bbs, 1) : NULL;
    if (hdr && !relax_loop_headers(f, hdr)) { free(hdr); hdr = NULL; }
    int *size = malloc((size_t)(n > 0 ? n : 1) * sizeof(int));
    if (size) {
        for (int i = 0; i < n; i++) size[i] = relax_line_size(lines[i]);
        /* Converting shrinks the span, which can bring further branches into
           range, so iterate to a fixpoint (bounded — each round converts at
           least one line or stops). */
        for (int round = 0; round < 4; round++) {
            int changed = 0;
            for (int i = 0; i < n; i++) {
                char cc[8], tgt[256], lbl[256];
                if (!relax_jp_parts(lines[i], cc, sizeof cc, tgt, sizeof tgt))
                    continue;
                if (relax_in_ji_window(lines, n, i)) continue;
                /* Never relax an UNCONDITIONAL jump on a CPU where `jr` is
                   the dearer encoding: it is taken every time it is reached, so
                   the +2 T is unconditional too, whereas a CONDITIONAL at the
                   same spot still wins whenever it falls through (7 T vs
                   `jp cc`'s flat 10 T). This one rule is what turns the tick
                   picture around — see the header comment. */
                if (!cc[0] && !relax_uncond_ok()) continue;
                int t = -1;
                for (int j = 0; j < n; j++)
                    if (relax_label_name(lines[j], lbl, sizeof lbl)
                        && !strcmp(lbl, tgt)) { t = j; break; }
                if (t < 0) continue;             /* not a local label */
                /* Span EXCLUDES the branch itself; `jr` measures from the byte
                   after its 2-byte encoding, so both directions fit when the
                   in-between bytes are <= 126. */
                int lo = (t > i) ? i + 1 : t, hi = (t > i) ? t : i;
                long span = 0;
                for (int k = lo; k < hi && span <= 126; k++) span += size[k];
                if (span > 126) continue;
                char nl2[1024];
                /* A counter loop's `dec b` + in-range `jp nz` is `djnz`. */
                if (!strcmp(cc, "nz") && i > 0
                    && !strcmp(lines[i - 1], "\tdec\tb\t;cdcnt\n")) {
                    snprintf(nl2, sizeof nl2, "\tdjnz\t%s\n", tgt);
                    char *rep = strdup(nl2), *blank = strdup("");
                    if (rep && blank) {
                        free(lines[i]); lines[i] = rep;
                        free(lines[i - 1]); lines[i - 1] = blank;
                        size[i] = 2; size[i - 1] = 0;
                        changed = 1;
                        continue;
                    }
                    free(rep); free(blank);
                }
                /* [jr-back-cond] A conditional branch back to a loop head is the
                   loop's bottom test, taken on every trip but the last, so it is
                   priced like an unconditional jump: on z80 / z80n `jr cc` taken
                   is 12 T against `jp cc`'s 10 T (m4vcfe, three 10,000-trip
                   loops). Not on the R800, where a taken `jr cc` is no slower
                   (r800 strbench). A branch back to any other label (an inner loop's exit
                   into the outer latch, listbench) is relaxed as before. */
                if (cc[0] && t < i && !relax_uncond_ok() && !IS_R800()
                    && !opt_disabled("jr-back-cond")
                    && relax_is_back_edge(lines, i, tgt, hdr, f ? f->n_bbs : 0))
                    continue;
                if (cc[0]) snprintf(nl2, sizeof nl2, "\tjr\t%s,%s\n", cc, tgt);
                else       snprintf(nl2, sizeof nl2, "\tjr\t%s\n", tgt);
                char *rep = strdup(nl2);
                if (!rep) continue;
                free(lines[i]); lines[i] = rep;
                size[i] = 2;
                changed = 1;
            }
            if (!changed) break;
        }
    }
    for (int i = 0; i < n; i++) { fputs(lines[i], out); free(lines[i]); }
    free(lines); free(size); free(hdr);
}

/* [regcopy-flow] A GBZ80 store often restores HL from DE just before a loop
   back-edge. If only BC is stepped before an unconditional local jump, and the
   target's first instruction replaces HL, the restore has no reader. Keep this
   deliberately narrow: other instructions may read either half of HL, and a
   conditional jump has a second successor. */
static int hlde_dead_at_jump(char **lines, int n, int at)
{
    if (!IS_GBZ80()) return 0;
    int j = at;
    while (j < n && (hlde_skippable_between(lines[j])
                     || !strcmp(lines[j], "\tinc\tbc\n")
                     || !strcmp(lines[j], "\tdec\tbc\n"))) j++;
    if (j == n) return 0;
    const char *p = lines[j];
    if (!strncmp(p, "\tjp\t", 4) || !strncmp(p, "\tjr\t", 4)) p += 4;
    else return 0;
    if (strncmp(p, "L_f", 3)) return 0; /* intra-function labels only */
    char target[64]; size_t k = 0;
    while (p[k] && p[k] != '\n' && p[k] != '\r' && k + 1 < sizeof target) {
        if (p[k] == ',' || p[k] == ' ' || p[k] == '\t' || p[k] == ';') return 0;
        target[k] = p[k]; k++;
    }
    if (!k || (p[k] != '\n' && p[k] != '\r' && p[k] != '\0')) return 0;
    target[k] = '\0';
    for (int t = 0; t < n; t++) {
        char name[64];
        if (!relax_label_name(lines[t], name, sizeof name)
            || strcmp(name, target)) continue;
        do { t++; } while (t < n && hlde_skippable_between(lines[t]));
        return t < n && hlde_full_reload(lines[t], "hl");
    }
    return 0;
}

/* [shr-dead-l] The A-through-CB constant word right shift (ADR 0090) is reached with the word load's
   `ld l,a` in front and opens with `ld a,l`; A already holds the byte, and neither `srl h` nor `rra`
   reads L, which the chain rewrites at the end. So the pair is dead: drop BOTH (dropping only one
   strands the other). Narrow by construction: only the chain's own two mnemonics may sit between the
   pair and the closing store, so there is no label or branch. The `ld a,l` is optional in the match.
   Returns the number of lines to drop. Runs BEFORE copt, where the `ld a,l` would otherwise die. */
static int shr_dead_l_store(char **lines, int n, int at)
{
    if (strcmp(lines[at], "\tld\tl,a\n")) return 0;
    int j = at + 1, drop = 1;
    if (j < n && !strcmp(lines[j], "\tld\ta,l\n")) { j++; drop = 2; }
    int chain = 0;
    while (j < n && (!strcmp(lines[j], "\tsrl\th\n")
                     || !strcmp(lines[j], "\trra\n"))) { chain++; j++; }
    if (chain < 2) return 0;              /* at least one srl/rra pair */
    if (j >= n || strcmp(lines[j], "\tld\tl,a\n")) return 0;
    return drop;
}

/* Post-render peephole: drop a dead one-way register copy (`ld hl,de` / `ld de,hl`) when the
   destination pair is fully reloaded before any use on EVERY path leaving the copy. The ordinary case
   checks the next real instruction; [regcopy-flow] proves one GBZ80 back-edge. The two-line spellings
   (`ld h,d; ld l,e`) are still matched. The copy's spelling has three consumers (the emitters, the copt
   rules in lib/80cc_rules.1, and this), so change all three together or a fold silently stops firing.
   In practice only gbz80 emits the one-way form. Sees across a live label, which copt's 3-line
   window cannot. */
static void filter_dead_reg_copies(FILE *out, FILE *src)
{
    char **lines;
    int n;
    if (!slurp_lower_lines(src, &lines, &n)) {
        copy_lower_stream(out, src);
        return;
    }
    char *drop = calloc((size_t)(n > 0 ? n : 1), 1);
    if (drop) {
        for (int i = 0; i < n; i++) {
            const char *pair; int len;
            int sdl = shr_dead_l_store(lines, n, i);
            if (sdl) { for (int k = 0; k < sdl; k++) drop[i + k] = 1;
                       i += sdl - 1; continue; }
            if (strcmp(lines[i], "\tld\thl,de\n") == 0)      { pair = "hl"; len = 1; }
            else if (strcmp(lines[i], "\tld\tde,hl\n") == 0) { pair = "de"; len = 1; }
            else if (i + 1 < n && strcmp(lines[i], "\tld\th,d\n") == 0
                     && strcmp(lines[i + 1], "\tld\tl,e\n") == 0) { pair = "hl"; len = 2; }
            else if (i + 1 < n && strcmp(lines[i], "\tld\td,h\n") == 0
                     && strcmp(lines[i + 1], "\tld\te,l\n") == 0) { pair = "de"; len = 2; }
            else continue;
            int j = i + len;
            while (j < n && hlde_skippable_between(lines[j])) j++;
            if ((j < n && hlde_full_reload(lines[j], pair))
                || (len == 1 && !strcmp(pair, "hl")
                    && hlde_dead_at_jump(lines, n, j))) {
                for (int k = 0; k < len; k++) drop[i + k] = 1;
                i += len - 1;                        /* consume the copy */
            }
        }
    }
    for (int i = 0; i < n; i++) {
        if (!drop || !drop[i]) fputs(lines[i], out);
        free(lines[i]);
    }
    free(lines); free(drop);
}

/* ---- bc-live: drop dead DE:BC parks (`ld bc,hl`) ------------------------- */
/* A width-4 low-half park has no cross-BB carry (the DEHL cache is invalidated at every BB boundary),
   so BC-liveness is straight-line: a `ld bc,hl` is dead iff nothing reads B or C before BC is fully
   rewritten, down to the next unconditional control transfer. A backward scan over the emitted stream
   removes the dead ones, beyond copt's fixed window. Reads are OVER-estimated and writes UNDER-estimated,
   so a mis-classified line only leaves a park, never drops a live one. */
static int bc_ident_ch(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
        || (c >= '0' && c <= '9') || c == '_';
}

/* Does operand text `ops` mention `reg` (\"b\"/\"c\"/\"bc\") as a standalone
   register token (not inside a symbol/hex, not a substring of another reg)? */
static int bc_tok(const char *ops, const char *reg)
{
    if (!ops) return 0;
    size_t rl = strlen(reg);
    for (const char *p = ops; *p; p++) {
        if (strncmp(p, reg, rl) != 0) continue;
        char before = (p == ops) ? ',' : p[-1];
        char after  = p[rl];
        if (!bc_ident_ch(before) && !bc_ident_ch(after)) return 1;
    }
    return 0;
}

/* ---- the 8085 slot-load DE park ----------------------------------------
   `load_slot_to_hl` reads a frame word with LDSI+LHLX, which needs the slot address in DE, but
   load_to_hl must hand DE back, so it parks it (`push de / ld de,sp+N+2 / ld hl,(de) / pop de`, 5B/42c
   against 3B/20c unparked). Whether the park is needed depends on the FUTURE, which the residency cache
   cannot answer (adr/0048), so it is decided on the rendered function by the same backward liveness
   sweep as the dead `ld bc,hl` parks. The BC rules do not transfer wholesale: `ret` READS DE (the long
   result ABI is DE:HL). IR_DEPARK_SWEEP=1 runs the forward cross-check below; =3 dumps disagreements. */
static long dpk_total, dpk_dead, dpk_funcs;
static long dpk_agree, dpk_conserv, dpk_viol;   /* forward-walk cross-check */
static void dpk_report(void)
{
    if (!dpk_total) return;
    fprintf(stderr, "DEPARKSWEEP funcs=%ld parks=%ld dead=%ld (%.1f%%)"
            " | vs forward walk: agree=%ld backward-more-precise=%ld VIOLATIONS=%ld\n",
            dpk_funcs, dpk_total, dpk_dead,
            100.0 * (double)dpk_dead / (double)dpk_total,
            dpk_agree, dpk_conserv, dpk_viol);
}
static int de_sweep_on(void)
{
    static int v = -1;
    if (v < 0) { const char *e = getenv("IR_DEPARK_SWEEP");
                 v = e ? atoi(e) : 0;
                 if (v) atexit(dpk_report); }
    return v;
}

/* The four lines above, ending at `pop de` (index i). *offp gets the unparked
   offset, i.e. the emitted one less the +2 it carries for the in-flight push.
   Matched by exact re-render, so a comment or any other form is rejected; the
   idiom is 8085-only by construction (LDSI + LHLX), so no CPU gate is needed. */
static int de_park_group(char **lines, int i, int *offp)
{
    if (i < 3) return 0;
    if (strcmp(lines[i],     "\tpop\tde\n"))     return 0;
    if (strcmp(lines[i - 1], "\tld\thl,(de)\n")) return 0;
    if (strcmp(lines[i - 3], "\tpush\tde\n"))    return 0;
    int off = 0;
    if (sscanf(lines[i - 2], "\tld\tde,sp+%d", &off) != 1) return 0;
    if (off < 2) return 0;
    char want[40];
    snprintf(want, sizeof want, "\tld\tde,sp+%d\n", off);
    if (strcmp(lines[i - 2], want)) return 0;
    *offp = off - 2;
    return 1;
}

/* VERIFIER (IR_DEPARK_SWEEP=1): an independent forward search of the same buffer for the same question
   from the other side: from the park, does ANY path read the old DE before both halves are overwritten?
   Backward=dead with forward=NEEDED is a miscompile and is reported as a VIOLATION; the opposite just
   means the backward pass is more precise. The walk follows both arms of a branch ([de-flow]); a call
   and a `ret` still answer READER (__sdcccall(1) argument, DE:HL result). `seen` memoises (line, state)
   so a loop terminates. */
static int xline_label(const char *l, char *out, size_t n);
static int xline_branch_target(const char *l, char *out, size_t n);

static int de_label_line(char **lines, int n, const char *name)
{
    char nm[64];
    for (int i = 0; i < n; i++)
        if (xline_label(lines[i], nm, sizeof nm) && !strcmp(nm, name)) return i;
    return -1;
}

static int de_fwd_walk(char **lines, int n, int start, int d_live, int e_live,
                       unsigned char *seen, int depth, int *readerp)
{
    if (depth > 64) return 2;
    for (int j = start; j < n; j++) {
        int st = (d_live ? 2 : 0) | (e_live ? 1 : 0);
        if (!st) return 0;                       /* fully overwritten unread */
        if (seen[j] & (1u << st)) return 0;      /* already explored this state */
        seen[j] |= (unsigned char)(1u << st);
        if (lines[j][0] != '\t') continue;       /* label: just falls through */
        /* A LATER park is transparent to this one: its `push de` does read DE,
           but its `pop de` puts the same value back, so the walk must step over
           the whole group rather than call it a read. (Found by this verifier
           disagreeing with the backward sweep on 9 corpus sites — every one a
           park followed by another park.) */
        int poff2;
        if (j + 3 < n && !strcmp(lines[j], "\tpush\tde\n")
            && de_park_group(lines, j + 3, &poff2)) { j += 3; continue; }
        InstrEffects e = instr_effects(lines[j]);
        ex_swap_effects(lines, n, NULL, j, &e);
        char tgt[64];
        int is_br = !e.is_boundary && xline_branch_target(lines[j], tgt, sizeof tgt);
        if (is_br) {
            int t = de_label_line(lines, n, tgt);
            if (t < 0) return 2;                 /* target outside this buffer */
            int r = de_fwd_walk(lines, n, t, d_live, e_live, seen, depth + 1,
                                readerp);
            if (r) return r;                     /* reader, or unknown */
            if (!strchr(lines[j], ','))          /* unconditional: no fall-through */
                return 0;
            continue;                            /* conditional: try the other arm */
        }
        /* Only a read of a half that is STILL LIVE counts: a staged `ld e,a`
           kills the parked E, so the later `ld (hl),e` reads the new byte, not
           the one the park was protecting. (The verifier's own second bug —
           found by dumping the window at a disagreement, and the reason the
           park@23 site in bitfieldbench is genuinely dead.) */
        if ((e.d_read && d_live) || (e.e_read && e_live)) {
            if (readerp) *readerp = j;
            return 1;
        }
        /* [de-ret] A return that does not read DE ends this path with the
           value unread — the walk must agree with the backward sweep, or it
           reports a violation on every site the sweep legitimately wins.
           [de-call] The same for a call the emitter proved DE-clean: it takes
           no argument there and clobbers the pair, so the parked value is
           gone unread either way. */
        if ((e.is_boundary || e.is_call) && !e.d_read && !e.e_read) return 0;
        if (e.is_call || e.is_boundary) return 2;
        if (e.d_write) d_live = 0;
        if (e.e_write) e_live = 0;
    }
    return 2;
}

static int de_forward_needed(char **lines, int n, int start, int *readerp)
{
    unsigned char *seen = calloc((size_t)(n > 0 ? n : 1), 1);
    if (!seen) return 2;
    int r = de_fwd_walk(lines, n, start, 1, 1, seen, 0, readerp);
    free(seen);
    return r;
}

static int xline_c_call(const char *line);

/* [de-ret] Does a `ret` in the function being lowered READ DE? The DE:HL result ABI applies only to a
   function returning 4 bytes; an int-, char- or void-returning one leaves DE dead at its exit (this
   unblocks 15 of [z80n-add-a]'s 20 sites). The claim is per function, latched at the top of
   ir_lower_func. The answer stays YES for: a 3+-byte return; a __sdcccall(1) function (2-byte return in
   DE); __interrupt / __naked; a raw __asm{} block; and a function with the indirect-fastcall `ret`
   DISPATCH, where the `ret` jumps to a callee whose argument is in DE (latched by the emitter as
   xf_ret_dispatch, from ir_lower_call.inc.c). adr/0084. */
static int xf_ret_de_static = 1;    /* per-function, read off the Func */
static int xf_ret_dispatch  = 0;    /* set by the fc_ret dispatch emitter */
static int xf_ret_a_static  = 1;    /* per-function: does a `ret` read A? */

static int xline_ret_reads_de(void)
{
    return xf_ret_de_static || xf_ret_dispatch;
}

/* [de-call] Does a `call _sym` READ DE? instr_effects answers YES (the `__sdcccall(1)` argument ABI),
   but that depends on the CALLEE's convention, which the text does not show, so the EMITTER answers at
   the one site that renders a direct call, keyed by symbol. PROVE-CLEAN, like [gwiden]: a symbol is
   DE-clean only if every direct call to it in this function placed nothing in DE (a stacked ABI, or a
   fastcall whose last argument is 1-2 bytes or wider than 4). A `__sdcccall(1)` target, a 4-byte fastcall
   argument or a full table marks it dirty; anything never recorded reads DE. adr/0084. */
#define DECALL_MAX 96
static struct { char name[56]; unsigned char dirty, bc_dirty, a_dirty; } xf_decall[DECALL_MAX];
static int xf_decall_n;
static int xf_decall_full;
static const char *xline_call_operand(const char *line);
static int xline_plain_call(const char *line);

static void decall_note(const char *sym, int clean, int bc_clean, int a_clean)
{
    if (!sym || !*sym) return;
    for (int i = 0; i < xf_decall_n; i++)
        if (!strcmp(xf_decall[i].name, sym)) {
            if (!clean) xf_decall[i].dirty = 1;
            if (!bc_clean) xf_decall[i].bc_dirty = 1;
            if (!a_clean) xf_decall[i].a_dirty = 1;
            return;
        }
    if (xf_decall_n >= DECALL_MAX || strlen(sym) + 1 > sizeof xf_decall[0].name) {
        xf_decall_full = 1;              /* unrecorded targets exist: give up */
        return;
    }
    strcpy(xf_decall[xf_decall_n].name, sym);
    xf_decall[xf_decall_n].dirty = (unsigned char)!clean;
    xf_decall[xf_decall_n].bc_dirty = (unsigned char)!bc_clean;
    xf_decall[xf_decall_n].a_dirty = (unsigned char)!a_clean;
    xf_decall_n++;
}

/* Direct calls emitted by gen_call have no BC argument.  A BC value can be
   live across one only when the callee was declared to preserve it.  Unlike
   xline_c_call, this also covers asm-linkage names such as printf and
   floor_fastcall. Return -1 for unknown calls, 0 for BC-preserving calls,
   and 1 when BC is dead into this call. */
static int xline_call_bc_fact(const char *line)
{
    if (xf_decall_full
        || opt_disabled("bc-call-meta") || !xline_plain_call(line))
        return -1;
    const char *p = xline_call_operand(line);
    if (!p) return -1;
    char sym[56]; size_t k = 0;
    while (p[k] && p[k] != '\n' && p[k] != '\r' && p[k] != ' '
           && p[k] != '\t' && p[k] != ';' && k + 1 < sizeof sym) {
        sym[k] = p[k]; k++;
    }
    if (p[k] && p[k] != '\n' && p[k] != '\r') return -1;
    sym[k] = '\0';
    for (int i = 0; i < xf_decall_n; i++)
        if (!strcmp(xf_decall[i].name, sym)) return !xf_decall[i].bc_dirty;
    return -1;
}

/* [inc-mem-call] Is THIS line a direct call whose target the emitter proved
   not to read A? An `__sdcccall(1)` target passes a byte in A, and
   `__preserves_regs(a)` makes A matter after the call; neither is recorded as
   clean. A clean call also clobbers A, so a value held there is dead. */
static int xline_call_a_clean(const char *line)
{
    if (xf_decall_full || opt_disabled("inc-mem-call") || !xline_plain_call(line))
        return 0;
    const char *p = xline_call_operand(line);
    if (!p) return 0;
    char sym[56]; size_t k = 0;
    while (p[k] && p[k] != '\n' && p[k] != '\r' && p[k] != ' '
           && p[k] != '\t' && p[k] != ';' && k + 1 < sizeof sym) {
        sym[k] = p[k]; k++;
    }
    if (p[k] && p[k] != '\n' && p[k] != '\r') return 0;
    sym[k] = '\0';
    for (int i = 0; i < xf_decall_n; i++)
        if (!strcmp(xf_decall[i].name, sym)) return !xf_decall[i].a_dirty;
    return 0;
}

/* 0: not an unconditional `call name`; 2: a call to l_case / l_setjmp;
   1: any other plain call. */
static const char *xline_call_operand(const char *line)
{
    const char *p = line;
    if (*p != ' ' && *p != '\t') return NULL;
    while (*p == ' ' || *p == '\t') p++;
    if (strncmp(p, "call", 4) || (p[4] != '\t' && p[4] != ' ')) return NULL;
    p += 4;
    while (*p == ' ' || *p == '\t') p++;
    return p;
}

static int xline_plain_call(const char *line)
{
    const char *p = xline_call_operand(line);
    if (!p) return 0;
    if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || *p == '_'))
        return 0;
    if (strchr(p, ',') || strchr(p, '(')) return 0;
    size_t k = strcspn(p, " \t\r\n;");
    if ((k == 6 && !strncmp(p, "l_case", 6)) || (k == 8 && !strncmp(p, "l_setjmp", 8)))
        return 2;
    return 1;
}

/* The rendered-text question: is THIS line a direct call whose target the
   emitter proved DE-clean? Shares xline_c_call's `_sym` discriminator, so an
   asm-linkage or double-underscored target is never even looked up. */
static int xline_call_de_clean(const char *line)
{
    if (xf_decall_full) return 0;
    if (!xline_c_call(line)) {
        /* [de-call-asm] An asm-linkage target: the emitter's record answers
           for it too, and two runtime helpers are clean by audit — l_case
           and l_setjmp write DE before reading it. */
        if (opt_disabled("de-call-asm") || !xline_plain_call(line)) return 0;
        if (xline_plain_call(line) == 2) return 1;
    }
    const char *p = line;
    while (*p == ' ' || *p == '\t') p++;
    p += 4;                                     /* past "call" */
    while (*p == ' ' || *p == '\t') p++;
    char sym[56]; size_t k = 0;
    while (p[k] && p[k] != '\n' && p[k] != '\r' && p[k] != ' ' && p[k] != '\t'
           && p[k] != ';' && k + 1 < sizeof sym) { sym[k] = p[k]; k++; }
    if (p[k] && p[k] != '\n' && p[k] != '\r') return 0;   /* operand too long */
    sym[k] = '\0';
    for (int i = 0; i < xf_decall_n; i++)
        if (!strcmp(xf_decall[i].name, sym)) return !xf_decall[i].dirty;
    return 0;
}

/* [inc-mem-ret] Does a `ret` of this function read A? Only an __sdcccall(1)
   return (a byte comes back in A), an interrupt or naked body, a banked
   function or a raw asm block can; the default convention returns a byte in L. */
static int func_ret_reads_a(const Func *f)
{
    if (!f || opt_disabled("inc-mem-ret")) return 1;
    if (f->flags & (SDCCCALL1 | BANKED)) return 1;
    if (f->is_interrupt || f->is_naked) return 1;
    for (int b = 0; b < f->n_bbs; b++)
        for (int o = 0; o < f->bbs[b].n_ops; o++)
            if (f->bbs[b].ops[o].kind == IR_ASM) return 1;
    return 0;
}

static int func_ret_reads_de(const Func *f)
{
    if (!f) return 1;
    if (f->ret_width > 2)             return 1;   /* DE:HL, or unmodelled */
    if (f->flags & SDCCCALL1)         return 1;   /* 2-byte return is in DE */
    if (f->is_interrupt || f->is_naked) return 1;
    for (int b = 0; b < f->n_bbs; b++)
        for (int o = 0; o < f->bbs[b].n_ops; o++)
            if (f->bbs[b].ops[o].kind == IR_ASM) return 1;
    return 0;
}

/* A cached DE value can help a compare immediately, while a word arithmetic
   operation may need DE as the slot-load scratch register. The carry therefore
   starts at compare-first consumers. */
static int bb_de_carry_compare_first(const BB *bb, int v)
{
    for (int i = 0; i < bb->n_ops; i++) {
        const Op *op = &bb->ops[i];
        int uses = op->src[0] == v || op->src[1] == v;
        if (!uses) continue;
        switch (op->kind) {
        case IR_CMP_EQ: case IR_CMP_NE:
        case IR_CMP_LT: case IR_CMP_LE: case IR_CMP_GT: case IR_CMP_GE:
        case IR_CMP_ULT: case IR_CMP_ULE: case IR_CMP_UGT: case IR_CMP_UGE:
            return 1;
        default:
            return 0;
        }
    }
    return 0;
}




/* [xor-a] `ld a,0` (2 B, 7 T) becomes `xor a` (1 B, 4 T) when F is dead. The lowerer models registers,
   not F, so this rides the backward park sweep on the rendered text. Does a line READ the flags?
   Anything not recognised as flag-transparent answers yes; a branch or call answers yes (its successor
   is outside this walk); a CONDITIONLESS `ret` answers no (F is dead at exit). adr/0045. */

static int xora_line_reads_f(const char *line)
{
    const char *p = line;
    if (*p != ' ' && *p != '\t') return 0;      /* label / defc: no code */
    while (*p == ' ' || *p == '\t') p++;
    if (!*p || *p == ';' || *p == '\n' || *p == '\r') return 0;
    char m[16] = {0}; int mi = 0;
    while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r'
           && *p != ';' && mi < 15) m[mi++] = *p++;
    while (*p == ' ' || *p == '\t') p++;
    static const char *const transparent[] = {
        "ld", "ldh", "inc", "dec", "and", "or", "xor", "cp", "add", "sub",
        "neg", "cpl", "scf", "rlca", "rrca", "sla", "sra", "srl", "sll",
        "bit", "set", "res", "nop", "halt", "di", "ei", "in", "out",
        "ldi", "ldir", "ldd", "lddr", "exx", "pop", "mlt", "swap",
        "nextreg", "bsla", "bsra", "bsrl", "bsrf", "brlc", "ipset", "defc",
        "C_LINE", "MODULE", "GLOBAL", "SECTION", "EXTERN", "PUBLIC",
        NULL
    };
    /* `ex af,af'` reads F; `ex de,hl` / `ex (sp),hl` do not. `push af` reads F;
       every other push does not. */
    if (!strcmp(m, "ex"))   return !strncmp(p, "af", 2);
    if (!strcmp(m, "push")) return !strncmp(p, "af", 2);
    if (!strcmp(m, "ret"))  return *p != 0 && *p != '\n' && *p != '\r';
    for (int i = 0; transparent[i]; i++)
        if (!strcmp(m, transparent[i])) return 0;
    return 1;   /* adc/sbc/rl/rr/rla/rra/daa/ccf, every branch, anything unknown */
}

/* [bc-call] Is this line a call to a COMPILED C function (`call _sym`)? No z88dk convention passes an
   argument in BC, so BC is dead going INTO such a call and the `ld bc,hl` DEHL stash before it is dead
   when written. The single leading underscore is the C-symbol prefix, which excludes every asm-linkage
   target and the one helper that takes BC (`l_i64_store`, via emit_acc_store_hl). A conditional
   `call cc,_sym` and anything double-underscored are excluded too. */
static int xline_c_call(const char *line)
{
    const char *p = line;
    if (*p != ' ' && *p != '\t') return 0;
    while (*p == ' ' || *p == '\t') p++;
    if (strncmp(p, "call", 4)) return 0;
    p += 4;
    if (*p != ' ' && *p != '\t') return 0;
    while (*p == ' ' || *p == '\t') p++;
    return p[0] == '_' && p[1] != '_' && p[1] != 0;
}

static int xline_call_bc_kills(const char *line)
{
    int fact = xline_call_bc_fact(line);
    if (fact >= 0) return fact;
    /* A full table may hide a BC-preserving direct call.  Keep the older
       `_sym` fallback only when the metadata extension is opted out. */
    if (xf_decall_full && !opt_disabled("bc-call-meta")) return 0;
    return xline_c_call(line);
}

/* [l-call-flags] Is this an unconditional call to a runtime helper
   (`call l_sym`)? None of the l_* helpers 80cc emits reads the flags on entry:
   an audit of every one it emits, on every CPU, found only reads whose value
   is discarded (`ld a,h; rla` keeps the carry OUT) or `push af` saving A. So
   the call kills F like a call to C code. BC is not covered: `l_i64_store`
   takes its address there. `--opt-disable=l-call-flags` opts out. */
static int xline_l_call(const char *line)
{
    const char *p = xline_call_operand(line);
    if (!p) return 0;
    return p[0] == 'l' && p[1] == '_' && p[2] != 0 && !strchr(p, ',')
        && !opt_disabled("l-call-flags");
}

/* ---- [gwiden] byte-global widen: fold `ld l,a` into the word load ----------
   `ld a,(_g); ld l,a; ld h,0` is one byte longer than `ld hl,(_g); ld h,0`, which leaves HL identical.
   THE FOLD DESTROYS A (it deletes the only instruction that puts the byte in A), so it is legal only
   where A is dead afterwards; copt did it as a text rule and could not tell, a silent wrong-answer bug
   (test/suites/long_ir/copta.c). Deliberately INVALIDATE-BY-DEFAULT, the opposite polarity to the
   A-carry tracker: there an unrecognised line costs bytes, here it would cost correctness. So
   a_dead_after() answers "dead" only by reaching a proven killer across proven no-read lines; any
   branch, call or unrecognised line answers LIVE and the fold does not happen. */

/* mnemonic + operand split, shared by the two tables below. Returns 0 for a
   label, directive, comment or blank — none of which is code. */
static int gw_split(const char *line, char *m, size_t msz, const char **ops)
{
    const char *p = line;
    if (*p != ' ' && *p != '\t') return 0;         /* label / defc: not code */
    while (*p == ' ' || *p == '\t') p++;
    if (!*p || *p == ';' || *p == '\n' || *p == '\r') return 0;
    size_t i = 0;
    while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r'
           && *p != ';' && i + 1 < msz) m[i++] = *p++;
    m[i] = '\0';
    while (*p == ' ' || *p == '\t') p++;
    *ops = p;
    return 1;
}

/* Does the operand text mention A as a register? Catches `a`, `a,...`, `...,a`
   and `af`, but not a symbol that merely starts with the letter. */
static int gw_ops_touch_a(const char *o)
{
    for (const char *p = o; *p && *p != ';' && *p != '\n' && *p != '\r'; p++) {
        if (*p != 'a') continue;
        int lb = (p == o) || !(isalnum((unsigned char)p[-1]) || p[-1] == '_');
        int rb = !(isalnum((unsigned char)p[1]) || p[1] == '_');
        if (lb && rb) return 1;                    /* a bare `a` operand */
        if (lb && p[1] == 'f' && !(isalnum((unsigned char)p[2]) || p[2] == '_'))
            return 1;                              /* `af` / `af'` */
    }
    return 0;
}

/* PROVEN to write A without reading it — reaching one of these means the byte
   in A was never consumed. `ld a,<x>` qualifies unless x mentions A itself. */
static int gw_kills_a(const char *line)
{
    char m[16]; const char *o;
    if (!gw_split(line, m, sizeof m, &o)) return 0;
    if (!strcmp(m, "ld") || !strcmp(m, "ldh")) {
        if (o[0] != 'a' || o[1] != ',') return 0;  /* not `ld a,...` */
        return !gw_ops_touch_a(o + 2);             /* `ld a,a` reads A */
    }
    if (!strcmp(m, "pop"))  return !strncmp(o, "af", 2);
    if (!strcmp(m, "xor")) {
        /* `xor a` and `xor a,a` zero A; `xor a,(sp+2)` (the Rabbit spelling of
           a read-modify) reads it. */
        if (o[0] != 'a') return 0;
        if (o[1] == ',') return o[2] == 'a' && !isalnum((unsigned char)o[3]);
        return !isalnum((unsigned char)o[1]);
    }
    return 0;
}

/* PROVEN not to read A, and not a control transfer. Everything absent from this
   table answers "may read A" — including every branch, call and return, the
   whole rotate/carry family (rla/rra/daa read A), and anything unrecognised. */
static int gw_no_a_read(const char *line)
{
    char m[16]; const char *o;
    if (!gw_split(line, m, sizeof m, &o)) return 1;   /* comment/blank/C_LINE */
    /* A label is a join point: a predecessor we have not scanned may leave A
       live, so stop rather than skip. gw_split already rejected it (no leading
       whitespace), so guard the directive spellings that DO indent. */
    if (!strcmp(m, "C_LINE") || !strcmp(m, "SECTION") || !strcmp(m, "GLOBAL")
        || !strcmp(m, "EXTERN") || !strcmp(m, "PUBLIC") || !strcmp(m, "MODULE")
        || !strcmp(m, "defc"))
        return 1;
    static const char *const never_reads_a[] = {
        /* pair/8-bit moves and arithmetic that cannot name A implicitly */
        "ld", "inc", "dec", "push", "pop", "ex", "add", "adc", "sbc",
        "bit", "set", "res", "sla", "sra", "srl", "sll", "rlc", "rrc",
        "rl", "rr", "swap", "nop", "mlt", "nextreg", "bsla", "bsra",
        "bsrl", "bsrf", "brlc",
        NULL
    };
    int known = 0;
    for (int i = 0; never_reads_a[i]; i++)
        if (!strcmp(m, never_reads_a[i])) { known = 1; break; }
    if (!known) return 0;                          /* unknown mnemonic: assume it reads A */
    /* `ex af,af'` and `push af` read A; `rl a` / `sla a` etc. read A; a memory
       store through (hl) is fine, but `ld (hl),a` reads A. One operand test
       covers all of them. */
    return !gw_ops_touch_a(o);
}

/* Is A dead immediately after line `start`? Bounded forward walk: skip lines
   proven not to read A, and answer YES only on reaching a proven killer. */
static int gw_a_dead_after(char **lines, int n, int start)
{
    int budget = 48;                               /* cheap; sites resolve in a few lines */
    for (int j = start; j < n && budget-- > 0; j++) {
        if (gw_kills_a(lines[j])) return 1;
        if (!gw_no_a_read(lines[j])) return 0;
    }
    return 0;                                      /* ran out of rope: assume live */
}

/* [inc-mem] Is A dead from line `start` on EVERY path? Non-zero means live or unknown. Unlike
   `gw_a_dead_after` (which stops at the first branch and so misses a loop counter followed by its
   back-edge) this follows branches, memoising visited lines so a loop terminates. A `ret`, a `call` and
   a branch out of the buffer answer LIVE (A is a return and fastcall-byte register). Kept separate from
   `gw_a_dead_after` because that one is shared with [gwiden]. */
static int im_a_live_walk(char **lines, int n, int start,
                          unsigned char *seen, int depth)
{
    if (depth > 32) return 1;
    for (int j = start; j < n; j++) {
        if (seen[j]) return 0;                     /* already explored: no read */
        seen[j] = 1;
        if (lines[j][0] != '\t') continue;         /* label: falls through */
        if (gw_kills_a(lines[j])) return 0;        /* overwritten unread */
        char tgt[64];
        if (xline_branch_target(lines[j], tgt, sizeof tgt)) {
            int t = de_label_line(lines, n, tgt);
            if (t < 0) return 1;                   /* a call, or out of buffer */
            if (im_a_live_walk(lines, n, t, seen, depth + 1)) return 1;
            /* `djnz` carries no comma but IS conditional — it falls through
               when B reaches zero — so only a comma-less jp/jr ends the path. */
            if (!strchr(lines[j], ',') && strncmp(lines[j] + 1, "djnz", 4))
                return 0;                          /* unconditional: no fall-through */
            continue;                              /* conditional: also fall through */
        }
        if (xline_call_a_clean(lines[j])) return 0;       /* callee ignores A, then clobbers it */
        if (!xf_ret_a_static && !xf_ret_dispatch) {
            if (!strcmp(lines[j], "\tret\n")) return 0;   /* A is not a return register */
            if (!strncmp(lines[j], "\tret\t", 5)) continue;   /* ret cc falls through */
        }
        if (!gw_no_a_read(lines[j])) return 1;     /* reads A, or unrecognised */
    }
    return 1;                                      /* ran off the end: assume live */
}

/* [inc-mem] `ld a,MEM; inc a; ld MEM,a` is one instruction, `inc MEM`. Returns "inc"/"dec" and fills
   `mem`, or NULL. Only (hl), (ix±d) and (iy±d) qualify: there is no `inc (nn)`. Flags need no guard (the
   same 8-bit INC sets the same bits); only the copy of the value left in A is lost. */
static const char *im_rmw_triple(char **lines, int at, const char *drop,
                                 char *mem, size_t memsz)
{
    if (at < 2 || drop[at] || drop[at - 1] || drop[at - 2]) return NULL;
    const char *op;
    if (!strcmp(lines[at - 1], "\tinc\ta\n"))      op = "inc";
    else if (!strcmp(lines[at - 1], "\tdec\ta\n")) op = "dec";
    else return NULL;
    /* load: `\tld\ta,(...)\n` — capture the parenthesised operand */
    if (strncmp(lines[at - 2], "\tld\ta,(", 7)) return NULL;
    const char *p = lines[at - 2] + 6;                    /* at '(' */
    const char *e = strchr(p, ')');
    if (!e || e[1] != '\n') return NULL;                  /* volatile stamp etc. */
    size_t len = (size_t)(e - p) + 1;
    if (len + 1 > memsz) return NULL;
    memcpy(mem, p, len); mem[len] = '\0';
    if (strcmp(mem, "(hl)") && strncmp(mem, "(ix", 3) && strncmp(mem, "(iy", 3))
        return NULL;
    /* store: the SAME operand, and nothing else on the line */
    char want[64];
    if ((size_t)snprintf(want, sizeof want, "\tld\t%s,a\n", mem) >= sizeof want)
        return NULL;
    if (strcmp(lines[at], want)) return NULL;
    return op;
}

/* [de-widen] Is `ld e,<op>` safe to respell as `ld l,<op>`? Not every operand
   is: `ld e,ixh` assembles and `ld l,ixh` does NOT exist — an index half cannot
   share an instruction with H or L — and `opcodes.dat` carries 49 such
   asymmetries (`ld e,ixh`/`ld e,iyl` on every index-half CPU, `ld e,(hl')` and
   `ld e,h'` on the KR580VM1). So this is an ALLOWLIST, not a rejection list:
   a plain 8-bit register, `(hl)`, an `(ix+d)`/`(iy+d)` displacement, or a
   decimal immediate. For each of those `ld l,<op>` is real on exactly the same
   CPUs and is a synthetic on none. The line arrives with its newline. */
static int dw_operand_ok(const char *op)
{
    size_t n = strlen(op);
    while (n && (op[n - 1] == '\n' || op[n - 1] == '\r')) n--;
    if (!n) return 0;
    if (n == 1 && strchr("abcdehl", op[0])) return 1;
    if (n == 4 && !strncmp(op, "(hl)", 4)) return 1;
    if (n >= 6 && op[0] == '(' && op[n - 1] == ')'
        && (!strncmp(op + 1, "ix", 2) || !strncmp(op + 1, "iy", 2))
        && (op[3] == '+' || op[3] == '-')) {
        for (size_t k = 4; k < n - 1; k++)
            if (op[k] < '0' || op[k] > '9') return 0;
        return n > 5;
    }
    { size_t k = (op[0] == '-') ? 1 : 0;
      if (k == n) return 0;
      for (; k < n; k++) if (op[k] < '0' || op[k] > '9') return 0;
      return 1; }
}

/* [z80n-add-a] Find the zero-extend pair (`ld e,a` + `ld d,0`, either order) that feeds `add hl,de`
   at line `at`, so the add can become `add hl,a`. Returns the index of the pair's first line, or -1.
   It is usually not adjacent (`ld e,a; ld d,0; pop hl; add hl,de` is 14 of 19 corpus sites), so a
   bounded window is walked where every line preserves A and does not read D or E. A label, branch,
   call or unrecognised line ends the window: losing a site costs bytes, guessing costs correctness. */
static int zn_widen_pair_for(char **lines, int at, const char *drop)
{
    for (int i = at - 1, budget = 10; i >= 1 && budget-- > 0; i--) {
        if (drop[i] || drop[i - 1]) return -1;
        if (lines[i][0] != '\t') return -1;                   /* label */
        if ((!strcmp(lines[i], "\tld\te,a\n") && !strcmp(lines[i - 1], "\tld\td,0\n"))
         || (!strcmp(lines[i], "\tld\td,0\n") && !strcmp(lines[i - 1], "\tld\te,a\n")))
            return i - 1;
        InstrEffects e = instr_effects(lines[i]);
        if (e.unknown || e.is_call || e.is_boundary) return -1;
        if (e.d_read || e.e_read) return -1;
        if ((e.writes & IR_R_A) && !(e.self_pres & IR_R_A)) return -1;
    }
    return -1;
}

/* `\tld\ta,(_sym)\n` — the symbol form only. A register or index indirect
   (`ld a,(hl)`, `ld a,(ix-2)`) has no `ld hl,(...)` counterpart, and a volatile
   access carries a trailing `;volatile` stamp so it fails the exact-shape test
   below and keeps the width the program asked for. */
static int gw_byte_global_load(const char *line, char *sym, size_t symsz)
{
    if (strncmp(line, "\tld\ta,(_", 8)) return 0;
    const char *p = line + 6;                      /* at '(' */
    const char *e = strchr(p, ')');
    if (!e || e[1] != '\n') return 0;              /* trailing text (;volatile): decline */
    size_t len = (size_t)(e - p) + 1;              /* include '(' and ')' */
    if (len + 1 > symsz) return 0;
    memcpy(sym, p, len); sym[len] = '\0';
    return 1;
}

/* The rewrite itself. Runs before the park sweep so the shorter form is what
   the liveness scan below sees. */
static void gw_fold_byte_global_widens(char **lines, int n, char *drop)
{
    /* gbz80 has no `ld hl,(nn)`; z80asm would synthesise one, which is longer
       AND goes through A — the very register this fold is spending. */
    if (IS_GBZ80()) return;
    for (int i = 0; i + 2 < n; i++) {
        char sym[128];
        if (!gw_byte_global_load(lines[i], sym, sizeof sym)) continue;
        if (strcmp(lines[i + 1], "\tld\tl,a\n")) continue;
        if (strcmp(lines[i + 2], "\tld\th,0\n")) continue;
        if (drop[i] || drop[i + 1] || drop[i + 2]) continue;
        if (!gw_a_dead_after(lines, n, i + 3)) continue;
        char *nl = malloc(strlen(sym) + 10);
        if (!nl) continue;
        sprintf(nl, "\tld\thl,%s\n", sym);
        free(lines[i]); lines[i] = nl;
        drop[i + 1] = 1;                           /* the `ld l,a` is now dead */
        i += 2;
    }
}

/* `\tld\ta,(hl)\n`, `\tld\ta,(ix+4)\n`, `\tld\ta,(iy-2)\n` and nothing else. */
static int ld_direct_src(const char *line)
{
    if (strncmp(line, "\tld\ta,(", 7)) return 0;
    const char *p = line + 7;                      /* just past '(' */
    if (!strncmp(p, "hl)\n", 4)) return 1;
    if (strncmp(p, "ix", 2) && strncmp(p, "iy", 2)) return 0;
    if (p[2] != '+' && p[2] != '-') return 0;
    const char *q = p + 3;
    if (!isdigit((unsigned char)*q)) return 0;
    while (isdigit((unsigned char)*q)) q++;
    return q[0] == ')' && q[1] == '\n';
}

/* `\tld\tr,a\n` for r in b c d e h l. */
static int ld_direct_dst(const char *line)
{
    if (strncmp(line, "\tld\t", 4)) return 0;
    char r = line[4];
    return strchr("bcdehl", r) && r && !strcmp(line + 5, ",a\n");
}

/* [ld-direct] `ld a,(hl|ix+d|iy+d); ld r,a` becomes `ld r,(...)` when A is dead afterwards. Same
   obligation as [gwiden]: the fold deletes the only instruction that puts the byte in A, so it needs
   gw_a_dead_after. `(bc)`, `(de)` and `(nn)` have no `ld r,(...)` form, and a trailing `;volatile`
   stamp fails the shape test. */
static void gw_fold_byte_ld_direct(char **lines, int n, char *drop)
{
    if (opt_disabled("ld-direct")) return;
    for (int i = 0; i + 1 < n; i++) {
        if (!ld_direct_src(lines[i]) || !ld_direct_dst(lines[i + 1])) continue;
        if (drop[i] || drop[i + 1]) continue;
        if (!gw_a_dead_after(lines, n, i + 2)) continue;
        char *nl = malloc(strlen(lines[i]) + 4);
        if (!nl) continue;
        sprintf(nl, "\tld\t%c,%s", lines[i + 1][4], lines[i] + 6);   /* "(...)\n" */
        free(lines[i]); lines[i] = nl;
        drop[i + 1] = 1;                           /* the `ld r,a` is now dead */
        i++;
    }
}

/* [bc-flow] Is this line a label of the form `name:` at column 0? */
static int xline_label(const char *l, char *out, size_t n)
{
    if (*l == '\t' || *l == ' ' || *l == ';' || *l == '.' || *l == '\n') return 0;
    size_t i = 0;
    while (l[i] && l[i] != ':' && l[i] != '\n' && l[i] != ' ' && l[i] != '\t') i++;
    if (l[i] != ':' || i == 0 || i >= n) return 0;
    memcpy(out, l, i); out[i] = 0;
    return 1;
}

/* [bc-flow] The branch target of `l`, or NULL. Handles `jp L`, `jr cc,L` and
   `djnz L`; an indirect `jp (hl)` has no static target and answers NULL, which
   the caller must treat as "unknown, assume live". */
static int xline_branch_target(const char *l, char *out, size_t n)
{
    const char *p = l;
    if (*p != '\t') return 0;
    p++;
    int is_jp = !strncmp(p, "jp", 2) && (p[2] == '\t' || p[2] == ' ');
    int is_jr = !strncmp(p, "jr", 2) && (p[2] == '\t' || p[2] == ' ');
    int is_dj = !strncmp(p, "djnz", 4) && (p[4] == '\t' || p[4] == ' ');
    if (!is_jp && !is_jr && !is_dj) return 0;
    p += is_dj ? 4 : 2;
    while (*p == '\t' || *p == ' ') p++;
    const char *comma = strchr(p, ',');
    if (comma) { p = comma + 1; while (*p == '\t' || *p == ' ') p++; }
    if (*p == '(') return 0;                  /* jp (hl) / (ix) / (iy) */
    size_t i = 0;
    while (p[i] && p[i] != '\n' && p[i] != '\r' && p[i] != ' ' && p[i] != '\t'
           && p[i] != ';' && i + 1 < n) { out[i] = p[i]; i++; }
    out[i] = 0;
    return i > 0;
}

/* bc-flow / de-flow: follow intra-function branches when deciding BC and DE liveness in the park sweep.
   Without it every branch "may read" the register, which keeps stashes alive that the target never
   reads (64 of the 151 `ld bc,hl` on emu.c reach a LOCAL label). DE cannot just ride the BC rules: a
   `ret` reads DE (DE:HL result ABI) and a call reads it (__sdcccall(1)), so only the branch assumption
   is lifted. BC (and DE) liveness at every label is the backward transfer iterated to a fixpoint,
   starting optimistic (dead) and only adding liveness; the iteration cap answers "live" for anything
   unsettled. The transfer mirrors the sweep's own, so change them together. adr/0047, adr/0049. */
static void bc_live_at_labels(char **lines, int n, char **lbl,
                              int nlbl, char *lb, char *lc, char *lf,
                              char *ldl, char *lel)
{
    for (int iter = 0; iter < 8; iter++) {
        int changed = 0;
        int b_live = 0, c_live = 0, f_live = 0;
        /* [de-flow] DE starts DEAD like the rest, and is only tracked when
           the caller asked for it (ldl/lel non-NULL). */
        int d_live = 0, e_live = 0;
        for (int i = n - 1; i >= 0; i--) {
            char nm[64];
            if (xline_label(lines[i], nm, sizeof nm)) {
                for (int k = 0; k < nlbl; k++)
                    if (!strcmp(lbl[k], nm)) {
                        if ((lb[k] | b_live) != lb[k]) { lb[k] |= (char)b_live; changed = 1; }
                        if ((lc[k] | c_live) != lc[k]) { lc[k] |= (char)c_live; changed = 1; }
                        if ((lf[k] | f_live) != lf[k]) { lf[k] |= (char)f_live; changed = 1; }
                        if (ldl && (ldl[k] | d_live) != ldl[k]) { ldl[k] |= (char)d_live; changed = 1; }
                        if (lel && (lel[k] | e_live) != lel[k]) { lel[k] |= (char)e_live; changed = 1; }
                        break;
                    }
                continue;
            }
            /* [de-flow] A park is transparent to DE -- parked, the pair is
               restored; unparked, it was dead on both sides -- so step over the
               whole group rather than let its own push/pop decide. This mirrors
               what the sweep does with `i -= 3`, and the group carries no B/C or
               F effect, so skipping it changes nothing for them. */
            int poff;
            if (ldl && de_park_group(lines, i, &poff)) { i -= 3; continue; }
            InstrEffects e = instr_effects(lines[i]);
            if (ldl) ex_swap_effects(lines, n, NULL, i, &e);
            char tgt[64];
            int has_tgt = xline_branch_target(lines[i], tgt, sizeof tgt);
            if (e.is_boundary) { b_live = c_live = f_live = 0;
                                 /* [de-ret] DE is live at a return only when
                                    the result rides it. */
                                 d_live = e_live = e.d_read;
                                 continue; }
            if (has_tgt) {
                int tb = 1, tc = 1, tf = 1, td = 1, te = 1, found = 0;
                for (int k = 0; k < nlbl; k++)
                    if (!strcmp(lbl[k], tgt)) { tb = lb[k]; tc = lc[k]; tf = lf[k];
                                                if (ldl) td = ldl[k];
                                                if (lel) te = lel[k];
                                                found = 1; break; }
                if (!found) { tb = tc = tf = 1; td = te = 1; }  /* outside this buffer */
                /* A conditional branch also falls through; djnz READS B; a
                   conditional branch READS F. */
                int cond = strchr(lines[i], ',') != NULL;
                int dj   = !strncmp(lines[i] + 1, "djnz", 4);
                b_live = (cond || dj) ? (tb | b_live) : tb;
                c_live = cond ? (tc | c_live) : tc;
                f_live = cond ? 1 : tf;
                if (dj) b_live = 1;
                d_live = cond ? (td | d_live) : td;
                e_live = cond ? (te | e_live) : te;
                continue;
            }
            if (e.is_call) {   /* call/rst, or an indirect jump */
                if (xline_c_call(lines[i]))
                     { b_live = c_live = f_live = 0; }
                else if (xline_l_call(lines[i]))
                     { b_live = c_live = 1; f_live = 0; }
                else { b_live = c_live = f_live = 1; }
                /* [de-call] DE is live into a call only where the argument ABI
                   put something there — e.d_read carries the emitter's answer. */
                d_live = e_live = e.d_read;
                continue;
            }
            if (xora_line_reads_f(lines[i]))   f_live = 1;
            else if (e.writes & IR_R_F)        f_live = 0;
            d_live = e.d_read ? 1 : (e.d_write ? 0 : d_live);
            e_live = e.e_read ? 1 : (e.e_write ? 0 : e_live);
            if (e.park) { b_live = c_live = 0; continue; }
            b_live = e.b_read ? 1 : (e.b_write ? 0 : b_live);
            c_live = e.c_read ? 1 : (e.c_write ? 0 : c_live);
        }
        if (!changed) return;
    }
    for (int k = 0; k < nlbl; k++) { lb[k] = 1; lc[k] = 1; lf[k] = 1;
                                     if (ldl) ldl[k] = 1;
                                     if (lel) lel[k] = 1; }   /* unsettled */
}

static void try_fold_8085_addr_pair(char **lines, char *drop, int i,
                                    int d_live, int e_live, int f_live,
                                    const char *opt, const char *add_line,
                                    const char *load_fmt,
                                    const char *replacement_fmt)
{
    if (!IS_8085() || opt_disabled(opt) || d_live || e_live || f_live
        || i <= 0 || strcmp(lines[i], add_line) || drop[i] || drop[i - 1])
        return;
    int n = -1;
    if (sscanf(lines[i - 1], load_fmt, &n) != 1 || n < 0 || n > 255)
        return;
    char buf[48];
    snprintf(buf, sizeof buf, replacement_fmt, n);
    char *a = strdup(buf), *b = strdup("\tex\tde,hl\n");
    if (a && b) {
        free(lines[i - 1]); lines[i - 1] = a;
        free(lines[i]);     lines[i]     = b;
    } else { free(a); free(b); }
}

/* True if `op` (the text right of the comma in a `ld hl,<op>` line) is a
   PLAIN constant or symbol-address operand — safe to re-target into another
   register with no semantic change (no register read, no memory access, no
   stack-relative address form). Rejects register names/pairs, `(...)`
   memory forms, and `sp+`/`sp-` (an address-of-slot, which is only valid
   relative to HL's own encoding on gbz80 — `ld de,sp+N` is a DIFFERENT,
   legal instruction, but this helper is deliberately conservative and only
   claims the pure-constant/symbol shape `[pool-remat-add-fold]` needs). */
static int is_plain_const_or_sym_operand(const char *op)
{
    static const char *regs[] = {
        "hl","de","bc","sp","ix","iy","a","b","c","d","e","h","l",
        "ixl","ixh","iyl","iyh","af","af'", NULL
    };
    if (!op || !*op) return 0;
    if (strchr(op, '(')) return 0;
    if (!strncmp(op, "sp+", 3) || !strncmp(op, "sp-", 3)) return 0;
    for (int i = 0; regs[i]; i++)
        if (!strcmp(op, regs[i])) return 0;
    return 1;
}

/* [pool-remat-add-fold] `ld de,hl` / `ld hl,<const-or-sym>` / `add hl,de` -> `ld de,<const-or-sym>` /
   `add hl,de` when DE is dead after the add (the same d_live/e_live fixpoint as the DE-park rewrite).
   The middle line is a pure constant/symbol load, so HL ends at old_hl + K either way and the flags
   match; only DE's final content differs. Done on rendered text, not at IR time: the allocator-pool and
   render-time-fusion attempts (GBZ80_DE_RELOAD_PLAN.md) each failed on vreg/lookahead state that
   does not exist after rendering. */
static void fold_de_pool_remat_add(char **lines, char *drop, int i,
                                   int d_live, int e_live)
{
    if (strcmp(lines[i], "\tadd\thl,de\n") != 0) return;
    if (i < 2 || drop[i] || drop[i - 1] || drop[i - 2]) return;
    /* `ex de,hl` is an equally valid predecessor here: either spelling ends
       with DE = old HL and discards whatever DE held before (the swap's old
       DE lands in HL, which line i-1 immediately overwrites) — net effect
       through this 3-line window is identical either way. */
    if (strcmp(lines[i - 2], "\tld\tde,hl\n") != 0
        && strcmp(lines[i - 2], "\tex\tde,hl\n") != 0)
        return;
    const char *l1 = lines[i - 1];
    if (strncmp(l1, "\tld\thl,", 7) != 0) return;
    if (d_live || e_live) return;
    const char *op = l1 + 7;
    size_t oplen = strlen(op);
    if (oplen && op[oplen - 1] == '\n') oplen--;
    char opbuf[56];
    if (oplen == 0 || oplen >= sizeof opbuf) return;
    memcpy(opbuf, op, oplen); opbuf[oplen] = 0;
    if (!is_plain_const_or_sym_operand(opbuf)) return;
    char nl[64];
    snprintf(nl, sizeof nl, "\tld\tde,%s\n", opbuf);
    char *newline = strdup(nl);
    if (!newline) return;
    free(lines[i - 2]);
    lines[i - 2] = newline;
    drop[i - 1] = 1;
}

/* [IR_DEADDE_FOLD] Bounded forward scan (40 lines) from each `ex de,hl`/`ld de,hl` def, deleting a
   dead-reload bracket later in the SAME straight-line span (GBZ80_DE_RELOAD_PLAN.md, "The pattern"):
   the def, a store of DE to slot N (`ld hl,N; add hl,sp; ld (hl),e; inc hl; ld (hl),d`), HL-only ops,
   then a reload bracket (`push hl; ld hl,N+2; add hl,sp; ld a,(hl+); ld e,a; ld d,(hl); pop hl`) that
   reloads what DE already holds. Matches the pre-copt 2-line `ld hl,N`/`add hl,sp` form, not gbz80's
   fused `ld hl,sp+N`. CPU-generic. Bails on a label, branch/call/ret, any write to D or E, or any
   memory write beyond the store's own two lines; a bail just leaves the bracket (denial-only). */
static int deadde_match_def(const char *l)
{
    return !strcmp(l, "\tex\tde,hl\n") || !strcmp(l, "\tld\tde,hl\n");
}

static void fold_dead_de_reload(char **lines, char *drop, int n)
{
    for (int i = 0; i < n; i++) {
        if (drop[i] || !deadde_match_def(lines[i])) continue;
        int seen_store = 0, store_off = 0, sp_adj = 0;
        int j = i + 1, limit = i + 40;
        for (; j < n && j < limit; j++) {
            if (drop[j]) break;
            const char *l = lines[j];
            char lbl[64], tgt[64];
            if (xline_label(l, lbl, sizeof lbl)) break;
            InstrEffects e = instr_effects(l);
            if (e.is_call || e.is_boundary
                || xline_branch_target(l, tgt, sizeof tgt))
                break;
            int off;
            if (!seen_store && sscanf(l, "\tld\thl,%d\n", &off) == 1
                && j + 4 < n
                && !strcmp(lines[j + 1], "\tadd\thl,sp\n")
                && !strcmp(lines[j + 2], "\tld\t(hl),e\n")
                && !strcmp(lines[j + 3], "\tinc\thl\n")
                && !strcmp(lines[j + 4], "\tld\t(hl),d\n")) {
                store_off = off + sp_adj;
                seen_store = 1;
                j += 4;
                continue;
            }
            if (seen_store && !strcmp(l, "\tpush\thl\n") && j + 5 < n) {
                int m;
                int k = j + 1;
                int ok = sscanf(lines[k], "\tld\thl,%d\n", &m) == 1
                    && k + 1 < n && !strcmp(lines[k + 1], "\tadd\thl,sp\n");
                if (ok) {
                    k += 2;
                    int step2 = (k + 1 < n
                        && !strcmp(lines[k], "\tld\ta,(hl)\n")
                        && !strcmp(lines[k + 1], "\tinc\thl\n"));
                    int step1 = (k < n && !strcmp(lines[k], "\tld\ta,(hl+)\n"));
                    if (step2) k += 2; else if (step1) k += 1; else ok = 0;
                    if (ok && k + 2 < n
                        && !strcmp(lines[k], "\tld\te,a\n")
                        && !strcmp(lines[k + 1], "\tld\td,(hl)\n")
                        && !strcmp(lines[k + 2], "\tpop\thl\n")) {
                        int canon = m - (sp_adj + 2);
                        if (canon == store_off)
                            for (int q = j; q <= k + 2; q++) drop[q] = 1;
                        break;
                    }
                }
            }
            if (!strcmp(l, "\tpush\tbc\n") || !strcmp(l, "\tpush\tde\n")
                || !strcmp(l, "\tpush\thl\n") || !strcmp(l, "\tpush\taf\n")) {
                sp_adj += 2;
                continue;
            }
            if (!strcmp(l, "\tpop\tbc\n") || !strcmp(l, "\tpop\tde\n")
                || !strcmp(l, "\tpop\thl\n") || !strcmp(l, "\tpop\taf\n")) {
                if (!strcmp(l, "\tpop\tde\n")) break;
                sp_adj -= 2;
                continue;
            }
            if ((e.writes & IR_R_DE) || e.d_write || e.e_write) break;
            if (e.writes & IR_R_MEM) break;
        }
    }
}

/* True if `line`'s operand list mentions the pair `pairname` (e.g. "de") or either half-letter as a
   whole token: a READ, which `instr_effects` (a write mask) does not track. Delimits on `,` `(` `)` `+`. */
static int line_reads_pair(const char *line, const char *pairname,
                           char half_a, char half_b)
{
    const char *p = line;
    while (*p == ' ' || *p == '\t') p++;
    while (*p && *p != ' ' && *p != '\t') p++;    /* skip mnemonic */
    while (*p == ' ' || *p == '\t') p++;          /* and the gap after it */
    char tok[8]; int ti = 0;
    for (;; p++) {
        char c = (*p == '\n' || *p == '\r' || *p == ';') ? 0 : *p;
        if (c == ' ' || c == '\t') c = ',';       /* a trailing comment follows */
        if (c == ',' || c == '(' || c == ')' || c == '+' || c == 0) {
            tok[ti] = 0;
            if (ti && (!strcmp(tok, pairname)
                       || (ti == 1 && (tok[0] == half_a || tok[0] == half_b))))
                return 1;
            ti = 0;
            if (!*p) break;
            continue;
        }
        if (ti < 7) tok[ti++] = c;
    }
    return 0;
}

/* [IR_XORFLIP_FOLD] CPUs without `sbc hl,de` (gbz80, 8080, vm1) flip a signed compare's sign bit at
   runtime (`ld a,d / xor 0x80 / ld d,a`) even when the operand is a constant (`ld de,2`: d^0x80 is
   provably 0x80). 216 hits across 28 files in examples/console. Bounded backward scan (30 lines) from
   each flip site for `de` or `hl`; bails on a label, branch/call/ret, any other write to the pair, or
   any READ of the pair that is not the flip's own three lines (`line_reads_pair`; e.g. `ld a,e` would
   read the UNFLIPPED constant, and rewriting the def's immediate would corrupt it). The fix rewrites the
   def's immediate to carry the flipped high byte and deletes the flip. Denial-only. */
static void fold_const_xorflip(char **lines, char *drop, int n)
{
    for (int i = 0; i + 2 < n; i++) {
        if (drop[i]) continue;
        int is_d = !strcmp(lines[i], "\tld\ta,d\n")
                && !strcmp(lines[i + 1], "\txor\t0x80\n")
                && !strcmp(lines[i + 2], "\tld\td,a\n");
        int is_h = !strcmp(lines[i], "\tld\ta,h\n")
                && !strcmp(lines[i + 1], "\txor\t0x80\n")
                && !strcmp(lines[i + 2], "\tld\th,a\n");
        if (!is_d && !is_h) continue;
        RegMask pairmask = is_d ? IR_R_DE : IR_R_HL;
        const char *pairname = is_d ? "de" : "hl";
        char half_a = is_d ? 'd' : 'h', half_b = is_d ? 'e' : 'l';
        int limit = i - 30; if (limit < 0) limit = 0;
        for (int j = i - 1; j >= limit; j--) {
            if (drop[j]) break;
            const char *l = lines[j];
            char lbl[64], tgt[64];
            if (xline_label(l, lbl, sizeof lbl)) break;
            InstrEffects e = instr_effects(l);
            if (e.is_call || e.is_boundary
                || xline_branch_target(l, tgt, sizeof tgt))
                break;
            int val;
            char fmt[16];
            snprintf(fmt, sizeof fmt, "\tld\t%s,%%d\n", pairname);
            if (sscanf(l, fmt, &val) == 1) {
                unsigned newu = ((unsigned)val ^ 0x8000u) & 0xffffu;
                char nl[32];
                snprintf(nl, sizeof nl, "\tld\t%s,%u\n", pairname, newu);
                char *newline = strdup(nl);
                if (newline) {
                    free(lines[j]);
                    lines[j] = newline;
                    drop[i] = drop[i + 1] = drop[i + 2] = 1;
                }
                break;
            }
            if ((e.writes & pairmask)
                || line_reads_pair(l, pairname, half_a, half_b))
                break;
        }
    }
}

/* [IR_XORFLIP_CHAIN_FOLD] A chained signed range check (`if (v < X) ... else if (v < Y)`) re-flips the
   value instead of keeping it (found in examples/othello.c):

     xor 0x80 / cp N1 / jp cc,L            A already holds V^0x80
     ld a,(hl) / xor 0x80 / cp N2          reload V, flip it AGAIN: a pure round trip

   On the fall-through nothing has written A or (hl), so the reload+re-flip recomputes the value already
   in A; delete it. A FIXED 5-line match, no window: the `cp` and `jp` between cannot write A or HL, so
   the proof is local. The jump must be CONDITIONAL (a comma present). Denial-only. */
static void fold_xorflip_chain(char **lines, char *drop, int n)
{
    for (int i = 0; i + 4 < n; i++) {
        if (drop[i]) continue;
        if (strcmp(lines[i], "\txor\t0x80\n") != 0) continue;
        if (strncmp(lines[i + 1], "\tcp\t", 4) != 0) continue;
        if ((strncmp(lines[i + 2], "\tjp\t", 4) != 0
             && strncmp(lines[i + 2], "\tjr\t", 4) != 0)
            || !strchr(lines[i + 2], ','))
            continue;
        if (strcmp(lines[i + 3], "\tld\ta,(hl)\n") != 0) continue;
        if (strcmp(lines[i + 4], "\txor\t0x80\n") != 0) continue;
        drop[i + 3] = drop[i + 4] = 1;
    }
}

/* Reload of the multiplicand into HL: `ld hl,(ix+d)` or the stack-top form
   `pop hl / push hl`. Returns the line count (0 = no match); `key` names
   the source so every reload in one chain can be checked identical. */
static int mulchain_match_reload_hl(char **lines, int n, int i, char *key)
{
    char r[4] = {0};
    int o = 0, consumed = 0;
    const char *line = lines[i];
    if (!strcmp(line, "\tpop\thl\n") && i + 1 < n && !strcmp(lines[i + 1], "\tpush\thl\n")) {
        strcpy(key, "tos");
        return 2;
    }
    if (sscanf(line, "\tld\thl,(%3[a-z]%d)%n", r, &o, &consumed) != 2)
        return 0;
    if (line[consumed] != '\n' || line[consumed + 1] != '\0')
        return 0;
    if (strcmp(r, "ix") != 0 && strcmp(r, "iy") != 0)
        return 0;
    snprintf(key, 16, "%s%+d", r, o);
    return 1;
}

static int mulchain_is_add_hl_hl(const char *l) { return !strcmp(l, "\tadd\thl,hl\n"); }
static int mulchain_is_ex_de_hl(const char *l)  { return !strcmp(l, "\tex\tde,hl\n"); }
static int mulchain_is_add_hl_de(const char *l) { return !strcmp(l, "\tadd\thl,de\n"); }

/* [mulchain-de] A const-multiply Horner chain whose multiplicand has no register home reloads it
   every term (`ex de,hl; ld hl,(ix+d); add hl,de`). The `ex` only frees HL, so DE is dead: load the
   multiplicand into DE once and delete each ex+reload. Runs on the finished text, outside
   filter_dead_bc_parks (the rewritten seed is two instructions on one line). */
static void fold_mulchain_de(char **lines, char *drop, int n)
{
    if (opt_disabled("mulchain-de")) return;
    for (int i = 0; i + 3 < n; i++) {
        if (drop[i]) continue;
        char key[16];
        int rl = mulchain_match_reload_hl(lines, n, i, key);
        if (!rl) continue;
        int j = i + rl, dbl = 0;
        while (j < n && mulchain_is_add_hl_hl(lines[j])) { j++; dbl++; }
        if (dbl < 1) continue;        /* acc must double at least once first */
        int repeats = 0, k = j;
        while (k + 2 < n && mulchain_is_ex_de_hl(lines[k])) {
            char key2[16];
            int rl2 = mulchain_match_reload_hl(lines, n, k + 1, key2);
            if (!rl2 || strcmp(key, key2) != 0) break;
            if (k + 1 + rl2 >= n || !mulchain_is_add_hl_de(lines[k + 1 + rl2])) break;
            repeats++;
            k += 2 + rl2;
            while (k < n && mulchain_is_add_hl_hl(lines[k])) k++;
        }
        if (repeats < 1) continue;
        /* the seed's last line gets the DE copy appended */
        char *seed = lines[i + rl - 1];
        size_t len = strlen(seed) + strlen("\tld\tde,hl\n") + 1;
        char *nl = malloc(len);
        if (!nl) continue;
        snprintf(nl, len, "%s\tld\tde,hl\n", seed);
        free(seed);
        lines[i + rl - 1] = nl;
        int m = j;
        for (int r = 0; r < repeats; r++) {
            drop[m] = 1;                         /* ex de,hl */
            int rl2 = mulchain_match_reload_hl(lines, n, m + 1, key);
            for (int q = 0; q < rl2; q++) drop[m + 1 + q] = 1;
            m += 2 + rl2;                        /* keep the add hl,de between */
            while (m < n && mulchain_is_add_hl_hl(lines[m])) m++;
        }
        i = m - 1;                  /* resume scanning past the matched region */
    }
}

/* [ld-a-fwd] A second `ld a,(_sym)` is dropped when A still holds that load.
   Between the two loads only lines that leave A and memory alone may appear:
   `or a`, `and a`, `cp n`, a conditional branch or return, and a label that
   nothing else refers to (a block reached only by falling through). Any other
   line, a referenced label, or an operand that is not a plain symbol ends the
   search. `--opt-disable=ld-a-fwd` opts out. */
static int lf_token_at(const char *base, const char *name, size_t len)
{
    const char *s = base;
    for (; (s = strstr(s, name)) != NULL; s += len) {
        int pre = (s != base) && (s[-1] == '_' || isalnum((unsigned char)s[-1]));
        int post = (s[len] == '_' || isalnum((unsigned char)s[len]));
        if (!pre && !post) return 1;
    }
    return 0;
}

static int lf_label_referenced(char **lines, int n, int at, const char *name)
{
    size_t len = strlen(name);
    for (int k = 0; k < n; k++) {
        if (k == at) continue;
        if (lf_token_at(lines[k] + 0, name, len)) return 1;
    }
    return 0;
}

static int lf_plain_sym_load(const char *l)
{
    if (strncmp(l, "\tld\ta,(_", 8)) return 0;
    const char *e = strchr(l, ')');
    return e && e[1] == '\n' && !strchr(l, '+') && !strchr(l, '-');
}

static int lf_keeps_a(const char *l)
{
    if (!strcmp(l, "\tor\ta\n") || !strcmp(l, "\tand\ta\n")) return 1;
    if (!strncmp(l, "\tcp\t", 4) && l[4] != '(' && !strchr(l, ',')) return 1;
    if (!strncmp(l, "\tret\t", 5)) return 1;               /* ret cc */
    char tgt[64];
    return xline_branch_target(l, tgt, sizeof tgt) && strchr(l, ',')
        && strncmp(l + 1, "djnz", 4);
}

static void fold_dup_a_load(char **lines, char *drop, int n)
{
    if (opt_disabled("ld-a-fwd")) return;
    for (int i = 0; i < n; i++) {
        if (drop[i] || !lf_plain_sym_load(lines[i])) continue;
        for (int j = i + 1; j < n; j++) {
            if (drop[j]) continue;
            if (!strcmp(lines[j], lines[i])) { drop[j] = 1; break; }
            char nm[64];
            if (xline_label(lines[j], nm, sizeof nm)) {
                if (lf_label_referenced(lines, n, j, nm)) break;
                continue;
            }
            if (!lf_keeps_a(lines[j])) break;
        }
    }
}

static int de_halves_dead_after(char **lines, int n, const char *drop, int start);
static int fold_fn_has_asm;      /* set by ir_lower_func_fc1 */

/* [mul-pushpop] A word times 2^n+1 whose multiplicand was saved on the stack:
     push hl; ld de,hl; add hl,hl (n times); ex de,hl; pop hl; add hl,de
   DE already holds the multiplicand after the copy, so the save, the exchange
   and the restore are dead:
     ld de,hl; add hl,hl (n times); add hl,de
   HL and the flags are the same; DE ends holding the multiplicand instead of
   the shifted value, so DE must be dead after the add, and the stack ends the
   same. `--opt-disable=mul-pushpop` opts out. */
static void fold_mul_pushpop(char **lines, char *drop, int n)
{
    if (opt_disabled("mul-pushpop")) return;
    for (int i = 0; i + 5 < n; i++) {
        if (drop[i] || strcmp(lines[i], "\tpush\thl\n")) continue;
        int j = i + 1;
        if (drop[j] || strcmp(lines[j], "\tld\tde,hl\n")) continue;
        int k = j + 1, shifts = 0;
        while (k < n && !drop[k] && !strcmp(lines[k], "\tadd\thl,hl\n")) { k++; shifts++; }
        if (!shifts || k + 2 >= n) continue;
        if (drop[k] || strcmp(lines[k], "\tex\tde,hl\n")) continue;
        if (drop[k + 1] || strcmp(lines[k + 1], "\tpop\thl\n")) continue;
        if (drop[k + 2] || strcmp(lines[k + 2], "\tadd\thl,de\n")) continue;
        if (!de_halves_dead_after(lines, n, drop, k + 3)) continue;
        drop[i] = drop[k] = drop[k + 1] = 1;
    }
}

/* Does the line write memory through a register? The word pushed may be a frame
   slot, reached through (ix+d) or a pointer; an absolute address cannot be one. */
static int line_writes_via_reg(const char *line)
{
    static const char *const rmw[] = { "inc", "dec", "set", "res", "rl", "rr", "rlc",
                                       "rrc", "sla", "sra", "sll", "srl", "swap", NULL };
    char m[8];
    if (sscanf(line, " %7s", m) != 1) return 0;
    const char *ops = strchr(line + 1, '\t');
    if (!ops) return !strncmp(m, "ld", 2) || !strncmp(m, "in", 2);    /* ldir, ldi, ini */
    const char *mem = strchr(ops, '(');
    if (!mem) return 0;
    if (!strcmp(m, "ld") || !strcmp(m, "ldh")) {
        if (mem != ops + 1) return 0;                     /* a load */
    } else {
        int hit = 0;
        for (int i = 0; rmw[i] && !hit; i++) hit = !strcmp(m, rmw[i]);
        if (!hit) return 0;
    }
    return !strncmp(mem, "(ix", 3) || !strncmp(mem, "(iy", 3) || !strncmp(mem, "(hl", 3)
        || !strncmp(mem, "(de", 3) || !strncmp(mem, "(bc", 3);
}

/* [hl-park-dead] `push hl` ... `pop hl` where nothing between writes HL, names SP,
   stores through a register or leaves the straight line: HL still holds the word,
   so both go. Nested balanced pushes are stepped over. Off in a function with inline asm, whose
   text stays as written. `--opt-disable=hl-park-dead` opts out. */
static void fold_hl_park(char **lines, char *drop, int n)
{
    if (fold_fn_has_asm || opt_disabled("hl-park-dead")) return;
    for (int i = 0; i < n; i++) {
        if (drop[i] || strcmp(lines[i], "\tpush\thl\n")) continue;
        int depth = 0;
        for (int j = i + 1; j < n; j++) {
            const char *l = lines[j];
            if (drop[j] || l[0] == ';' || l[0] == '\n' || !strncmp(l, "\tC_LINE", 7)) continue;
            if (l[0] != '\t') break;                       /* a label */
            if (!strcmp(l, "\tpop\thl\n") && depth == 0) {
                drop[i] = drop[j] = 1;
                break;
            }
            /* one instruction to a line, and not the seed fold_mulchain_de doubled */
            const char *nl = strchr(l, '\n');
            if (nl && nl[1]) break;
            InstrEffects e = instr_effects(l);
            if (e.unknown || e.is_call || e.is_boundary || (e.writes & IR_R_HL)
                || lf_token_at(l, "sp", 2) || line_writes_via_reg(l)) break;
            if (!strncmp(l, "\tpush\t", 6)) depth++;
            else if (!strncmp(l, "\tpop\t", 5) && --depth < 0) break;
        }
    }
}

static void fold_tos_rmw(char **lines, char *drop, int n);
static void fold_slot_bitop_de(char **lines, char *drop, int n);
static void fold_mask_shl_a(char **lines, char *drop, int n);

void ir_lower_fold_mulchain_de(FILE *out, FILE *src)
{
    char **lines;
    int n;
    if (!slurp_lower_lines(src, &lines, &n)) {
        copy_lower_stream(out, src);
        return;
    }
    char *drop = calloc((size_t)(n > 0 ? n : 1), 1);
    if (drop) {
        fold_mulchain_de(lines, drop, n);
        fold_tos_rmw(lines, drop, n);   /* after: it must not take a chain reload */
        fold_dup_a_load(lines, drop, n);
        fold_mul_pushpop(lines, drop, n);
        fold_hl_park(lines, drop, n);
    }
    for (int i = 0; i < n; i++)
        if (!drop || !drop[i]) fputs(lines[i], out);
    for (int i = 0; i < n; i++) free(lines[i]);
    free(lines);
    free(drop);
}

/* VM1 and Rabbit keep the `ex de,hl` form. */
/* Mnemonics whose only use of HL is through a named operand. Anything else
   (call, ret, rst, an unrecognised op) may read HL implicitly. */
static int gbwm_hl_safe_mnem(const char *m)
{
    static const char *const ok[] = {
        "ld", "ldh", "inc", "dec", "push", "pop", "add", "adc", "sub", "sbc",
        "and", "or", "xor", "cp", "bit", "set", "res", "rl", "rr", "rlc",
        "rrc", "sla", "sra", "srl", "swap", "rla", "rra", "rlca", "rrca",
        "cpl", "scf", "ccf", "nop", "ex", "daa", NULL
    };
    for (int i = 0; ok[i]; i++)
        if (!strcmp(m, ok[i])) return 1;
    return 0;
}

/* Writes HL without reading it: `pop hl`, or `ld hl,X` with no H/L in X. */
static int gbwm_kills_hl(const char *line)
{
    if (!strcmp(line, "\tpop\thl\n")) return 1;
    if (strncmp(line, "\tld\thl,", 7)) return 0;
    char buf[96];
    if ((size_t)snprintf(buf, sizeof buf, "\tx\t%s", line + 7) >= sizeof buf)
        return 0;
    return !line_reads_pair(buf, "hl", 'h', 'l');
}

/* [ex-swap-dead] `ex de,hl` moves DE into HL. When the next line replaces HL
   without reading it, the old DE dies right there, so the swap WRITES DE
   rather than reading it. instr_effects sees one line and must call it a read,
   which kept the park in front of the epilogue
   `ex de,hl; ld hl,N; add hl,sp; ld sp,hl; ex de,hl` and made DE look live
   back up into a loop above it. The DE liveness walks consult this for every
   line; it changes nothing but the DE fields of an `ex de,hl`. */
static void ex_swap_effects(char **lines, int n, const char *drop, int i,
                            InstrEffects *e)
{
    if (strcmp(lines[i], "\tex\tde,hl\n") || opt_disabled("ex-swap-dead")) return;
    for (int j = i + 1; j < n; j++) {
        if ((drop && drop[j]) || !strncmp(lines[j], "\tC_LINE", 7)) continue;
        if (lines[j][0] == '\t' && gbwm_kills_hl(lines[j])) {
            e->d_read = e->e_read = 0;
            e->d_write = e->e_write = 1;
        }
        return;
    }
}

/* Writes both halves of DE without reading either. */
static int gbwm_kills_de(const char *line, const InstrEffects *e)
{
    if (!strcmp(line, "\tpop\tde\n")) return 1;
    if (e->d_read || e->e_read) return 0;
    if (e->is_call) return (e->writes & IR_R_DE) != 0;
    return e->d_write && e->e_write;
}

/* `ld l,X` and `ld h,Y` side by side (either order), neither reading H or L:
   together they replace HL. Only dead-ld-hl-const asks: the gbz80 word-access
   rewrites, given this answer, fire where the result lays out worse. */
static int gbwm_see_halves;

static int gbwm_kills_hl_halves(char **lines, int n, const char *drop, int j)
{
    int l = !strncmp(lines[j], "\tld\tl,", 6);
    if (!l && strncmp(lines[j], "\tld\th,", 6)) return 0;
    int k = j + 1;
    while (k < n && (drop[k] || !strncmp(lines[k], "\tC_LINE", 7))) k++;
    if (k >= n || strncmp(lines[k], l ? "\tld\th," : "\tld\tl,", 6)) return 0;
    char a[96], b[96];
    snprintf(a, sizeof a, "\tx\t%s", lines[j] + 6);
    snprintf(b, sizeof b, "\tx\t%s", lines[k] + 6);
    return !line_reads_pair(a, "hl", 'h', 'l') && !line_reads_pair(b, "hl", 'h', 'l');
}

/* Non-zero if A (want_a), HL (want_hl) or DE (want_de) may be read on some
   path from line `start`. `ex de,hl` swaps the HL and DE questions rather
   than reading DE: the sweep counts it as a reader, which loses the common
   `ex de,hl; ld hl,X` where the swapped value is dead. Dropped lines are
   skipped. Calls, returns and branches out of the buffer answer live for HL
   and A; DE follows instr_effects. `seen` memoises (line, state). */
static int gbwm_live_walk(char **lines, int n, const char *drop, int start,
                          int want_a, int want_hl, int want_de,
                          unsigned char *seen, int depth)
{
    if (depth > 32) return 1;
    for (int j = start; j < n; j++) {
        int st = (want_a ? 1 : 0) | (want_hl ? 2 : 0) | (want_de ? 4 : 0);
        if (!st) return 0;
        if (drop[j]) continue;
        if (seen[j] & (1u << st)) return 0;
        seen[j] |= (unsigned char)(1u << st);
        if (lines[j][0] != '\t') continue;         /* label: falls through */
        char m[16]; const char *o;
        if (!gw_split(lines[j], m, sizeof m, &o)) continue;
        if (!strcmp(m, "C_LINE")) continue;
        if (!strcmp(lines[j], "\tex\tde,hl\n")) {
            int t = want_hl; want_hl = want_de; want_de = t;
            continue;
        }
        if (want_hl && gbwm_see_halves && gbwm_kills_hl_halves(lines, n, drop, j))
            want_hl = 0;
        char tgt[64];
        /* A plain `ret` ends the function: DE is dead there unless it carries
           the return value; A and HL are not modelled, so they stay live. */
        if (!strcmp(lines[j], "\tret\n"))
            return want_a || want_hl || (want_de && xline_ret_reads_de());
        if (xline_branch_target(lines[j], tgt, sizeof tgt)) {
            /* An `ASMPC+n` skip lands a few lines down the fall-through, and
               the lines it skips (inc/dec) kill none of A, HL or DE, so the
               fall-through walk covers the taken path too. */
            if (!strncmp(tgt, "ASMPC+", 6) && strchr(lines[j], ',')) {
                for (int q = j + 1; q <= j + 2 && q < n; q++) {
                    InstrEffects qe = instr_effects(lines[q]);
                    if (gw_kills_a(lines[q]) || gbwm_kills_hl(lines[q])
                        || gbwm_kills_de(lines[q], &qe))
                        return 1;
                }
                continue;
            }
            int t = de_label_line(lines, n, tgt);
            if (t < 0) return 1;
            if (gbwm_live_walk(lines, n, drop, t, want_a, want_hl, want_de,
                               seen, depth + 1))
                return 1;
            if (!strchr(lines[j], ',') && strncmp(lines[j] + 1, "djnz", 4))
                return 0;
            continue;
        }
        if (want_hl && (!gbwm_hl_safe_mnem(m)
                        || (!gbwm_kills_hl(lines[j])
                            && line_reads_pair(lines[j], "hl", 'h', 'l'))))
            return 1;
        if (want_a && !gw_kills_a(lines[j]) && !gw_no_a_read(lines[j]))
            return 1;
        InstrEffects e = instr_effects(lines[j]);
        if (want_de && (e.unknown || e.d_read || e.e_read)) return 1;
        if (want_a && gw_kills_a(lines[j])) want_a = 0;
        if (want_hl && gbwm_kills_hl(lines[j])) want_hl = 0;
        if (want_de && gbwm_kills_de(lines[j], &e)) want_de = 0;
    }
    return 1;
}

static int gbwm_dead_after3(char **lines, int n, const char *drop, int start,
                            int want_a, int want_hl, int want_de)
{
    unsigned char *seen = calloc((size_t)(n > 0 ? n : 1), 1);
    if (!seen) return 0;
    int live = gbwm_live_walk(lines, n, drop, start, want_a, want_hl, want_de,
                              seen, 0);
    free(seen);
    return !live;
}

static int gbwm_dead_after(char **lines, int n, const char *drop, int start,
                           int want_a, int want_hl)
{
    return gbwm_dead_after3(lines, n, drop, start, want_a, want_hl, 0);
}

/* DE dead after line `e`: the sweep's answer, or the walk's when the sweep
   was held back by an `ex de,hl`. */
static int gbwm_de_dead(char **lines, int n, const char *drop, int e,
                        int d_live, int e_live)
{
    return (!d_live && !e_live) || gbwm_dead_after3(lines, n, drop, e + 1, 0, 0, 1);
}

/* `\tld\t<reg>,<sym>\n` with <sym> a plain symbol or symbol+offset (no
   parentheses, no register). Copies <sym> out. */
static int gbwm_ld_sym(const char *line, const char *reg, char *sym, size_t sz)
{
    char want[16];
    snprintf(want, sizeof want, "\tld\t%s,", reg);
    size_t wl = strlen(want);
    if (strncmp(line, want, wl)) return 0;
    const char *p = line + wl;
    if (*p != '_') return 0;
    size_t k = 0;
    while (p[k] && p[k] != '\n') {
        if (!(isalnum((unsigned char)p[k]) || p[k] == '_' || p[k] == '+'))
            return 0;
        k++;
    }
    if (p[k] != '\n' || p[k + 1] || k + 1 > sz) return 0;
    memcpy(sym, p, k); sym[k] = '\0';
    return 1;
}

/* `\tld\t<reg>,<K>\n` with K a constant the store can spell as an immediate:
   a decimal number or a symbol (+offset). */
static int gbwm_ld_const(const char *line, const char *reg, char *k, size_t sz)
{
    char want[16];
    snprintf(want, sizeof want, "\tld\t%s,", reg);
    size_t wl = strlen(want);
    if (strncmp(line, want, wl)) return 0;
    const char *p = line + wl;
    int num = 1;
    size_t i = 0;
    if (p[0] == '-') i = 1;
    for (; p[i] && p[i] != '\n'; i++)
        if (!isdigit((unsigned char)p[i])) num = 0;
    if (num && i > (size_t)(p[0] == '-')) {
        if (p[i] != '\n' || p[i + 1] || i + 1 > sz) return 0;
        memcpy(k, p, i); k[i] = '\0';
        return 1;
    }
    /* string-pool and C symbols */
    if (strncmp(p, "i_", 2) && p[0] != '_') return 0;
    for (i = 0; p[i] && p[i] != '\n'; i++)
        if (!(isalnum((unsigned char)p[i]) || p[i] == '_' || p[i] == '+'))
            return 0;
    if (p[i] != '\n' || p[i + 1] || i + 1 > sz) return 0;
    memcpy(k, p, i); k[i] = '\0';
    return 1;
}

/* `sym` plus one, spelled the way the lowerer spells a high-byte address. */
static void gbwm_sym_plus1(const char *sym, char *out, size_t sz)
{
    const char *plus = strrchr(sym, '+');
    if (plus && isdigit((unsigned char)plus[1])) {
        int off = atoi(plus + 1);
        snprintf(out, sz, "%.*s+%d", (int)(plus - sym), sym, off + 1);
    } else {
        snprintf(out, sz, "%s+1", sym);
    }
}

/* Replace lines[s..e] with `nnew` lines; the surplus is dropped. */
static int gbwm_replace(char **lines, char *drop, int s, int e,
                        const char *const *nl, int nnew)
{
    if (nnew > e - s + 1) return 0;
    char *dup[8];
    for (int k = 0; k < nnew; k++) {
        dup[k] = strdup(nl[k]);
        if (!dup[k]) { while (k--) free(dup[k]); return 0; }
    }
    for (int k = 0; k < nnew; k++) { free(lines[s + k]); lines[s + k] = dup[k]; }
    for (int k = s + nnew; k <= e; k++) drop[k] = 1;
    return 1;
}

static int gbwm_any_dropped(const char *drop, int s, int e)
{
    for (int k = s; k <= e; k++) if (drop[k]) return 1;
    return 0;
}

/* Slot word ++/--:
     ld hl,N; add hl,sp; ld a,(hl+); ld h,(hl); ld l,a; inc|dec hl;
     ex de,hl|ld de,hl; ld hl,N; add hl,sp; ld (hl),e; inc hl; ld (hl),d
     [ld hl,de]
   ending at line `e`. */
static int gbwm_slot_step(char **lines, int n, char *drop, int e,
                          int d_live, int e_live, int f_live, int *startp)
{
    int tail = (e >= 12 && !strcmp(lines[e], "\tld\thl,de\n"));
    int s = e - 11 - tail;
    if (s < 0 || gbwm_any_dropped(drop, s, e) || f_live) return 0;
    int n1, n2;
    char c1[8], c2[8];
    if (sscanf(lines[s], "\tld\thl,%d%1[\n]", &n1, c1) != 2) return 0;
    if (strcmp(lines[s + 1], "\tadd\thl,sp\n")
        || strcmp(lines[s + 2], "\tld\ta,(hl+)\n")
        || strcmp(lines[s + 3], "\tld\th,(hl)\n")
        || strcmp(lines[s + 4], "\tld\tl,a\n"))
        return 0;
    int is_inc = !strcmp(lines[s + 5], "\tinc\thl\n");
    if (!is_inc && strcmp(lines[s + 5], "\tdec\thl\n")) return 0;
    if (strcmp(lines[s + 6], "\tex\tde,hl\n") && strcmp(lines[s + 6], "\tld\tde,hl\n"))
        return 0;
    if (sscanf(lines[s + 7], "\tld\thl,%d%1[\n]", &n2, c2) != 2 || n1 != n2)
        return 0;
    if (strcmp(lines[s + 8], "\tadd\thl,sp\n")
        || strcmp(lines[s + 9], "\tld\t(hl),e\n")
        || strcmp(lines[s + 10], "\tinc\thl\n")
        || strcmp(lines[s + 11], "\tld\t(hl),d\n"))
        return 0;
    if (!gbwm_dead_after(lines, n, drop, e + 1, 1, 1)
        || !gbwm_de_dead(lines, n, drop, e, d_live, e_live))
        return 0;
    const char *inc[] = { lines[s], "\tadd\thl,sp\n", "\tinc\t(hl)\n",
                          "\tjr\tnz,ASMPC+4\n", "\tinc\thl\n", "\tinc\t(hl)\n" };
    const char *dec[] = { lines[s], "\tadd\thl,sp\n", "\tld\ta,(hl)\n",
                          "\tsub\t1\n", "\tld\t(hl+),a\n", "\tjr\tnc,ASMPC+3\n",
                          "\tdec\t(hl)\n" };
    int ok = is_inc ? gbwm_replace(lines, drop, s, e, inc, 6)
                    : gbwm_replace(lines, drop, s, e, dec, 7);
    if (ok) *startp = s;
    return ok;
}

/* Global word ++/--:
     ld hl,S; ld a,(hl+); ld h,(hl); ld l,a; inc|dec hl;
     ld a,l; ld (S),a; ld a,h; ld (S+1),a
   ending at line `e`. DE is untouched either way. */
static int gbwm_global_step(char **lines, int n, char *drop, int e,
                            int f_live, int *startp)
{
    int s = e - 8;
    if (s < 0 || gbwm_any_dropped(drop, s, e) || f_live) return 0;
    char sym[96], sym1[112], want[128];
    if (!gbwm_ld_sym(lines[s], "hl", sym, sizeof sym)) return 0;
    if (strcmp(lines[s + 1], "\tld\ta,(hl+)\n")
        || strcmp(lines[s + 2], "\tld\th,(hl)\n")
        || strcmp(lines[s + 3], "\tld\tl,a\n"))
        return 0;
    int is_inc = !strcmp(lines[s + 4], "\tinc\thl\n");
    if (!is_inc && strcmp(lines[s + 4], "\tdec\thl\n")) return 0;
    if (strcmp(lines[s + 5], "\tld\ta,l\n") || strcmp(lines[s + 7], "\tld\ta,h\n"))
        return 0;
    snprintf(want, sizeof want, "\tld\t(%s),a\n", sym);
    if (strcmp(lines[s + 6], want)) return 0;
    gbwm_sym_plus1(sym, sym1, sizeof sym1);
    snprintf(want, sizeof want, "\tld\t(%s),a\n", sym1);
    if (strcmp(lines[s + 8], want)) return 0;
    if (!gbwm_dead_after(lines, n, drop, e + 1, 1, 1)) return 0;
    const char *inc[] = { lines[s], "\tinc\t(hl)\n", "\tjr\tnz,ASMPC+4\n",
                          "\tinc\thl\n", "\tinc\t(hl)\n" };
    const char *dec[] = { lines[s], "\tld\ta,(hl)\n", "\tsub\t1\n",
                          "\tld\t(hl+),a\n", "\tjr\tnc,ASMPC+3\n", "\tdec\t(hl)\n" };
    int ok = is_inc ? gbwm_replace(lines, drop, s, e, inc, 5)
                    : gbwm_replace(lines, drop, s, e, dec, 6);
    if (ok) *startp = s;
    return ok;
}

/* Word zero through HL, as the lowerer spells it for a global:
     ld (hl),+((0) & 255); inc hl; ld (hl),+(((0) >> 8) & 255)
   ending at line `e`. HL ends at the same address either way. */
static int gbwm_zero_store(char **lines, int n, char *drop, int e,
                           int f_live, int *startp)
{
    int s = e - 2;
    if (s < 0 || gbwm_any_dropped(drop, s, e) || f_live) return 0;
    if (strcmp(lines[s], "\tld\t(hl),+((0) & 255)\n")
        || strcmp(lines[s + 1], "\tinc\thl\n")
        || strcmp(lines[s + 2], "\tld\t(hl),+(((0) >> 8) & 255)\n"))
        return 0;
    if (!gbwm_dead_after(lines, n, drop, e + 1, 1, 0)) return 0;
    const char *nl[] = { "\txor\ta\n", "\tld\t(hl+),a\n", "\tld\t(hl),a\n" };
    if (!gbwm_replace(lines, drop, s, e, nl, 3)) return 0;
    *startp = s;
    return 1;
}

/* Slot word = K with K staged in DE:
     ld de,K | ld hl,K; ex de,hl
     ld hl,N; add hl,sp; ld (hl),e; inc hl; ld (hl),d  [ex de,hl]
   ending at line `e`. DE must be dead after: the rewrite never loads it. A
   trailing `ex de,hl` leaves K in HL, rebuilt when HL is still live. */
static int gbwm_slot_const(char **lines, int n, char *drop, int e,
                           int d_live, int e_live, int f_live, int *startp)
{
    int ex = (e >= 6 && !strcmp(lines[e], "\tex\tde,hl\n"));
    int st = e - 4 - ex;                          /* the `ld hl,N` */
    if (st < 1 || gbwm_any_dropped(drop, st, e)) return 0;
    int n1;
    char c1[8], k[96];
    if (sscanf(lines[st], "\tld\thl,%d%1[\n]", &n1, c1) != 2) return 0;
    if (strcmp(lines[st + 1], "\tadd\thl,sp\n")
        || strcmp(lines[st + 2], "\tld\t(hl),e\n")
        || strcmp(lines[st + 3], "\tinc\thl\n")
        || strcmp(lines[st + 4], "\tld\t(hl),d\n"))
        return 0;
    int s;
    if (gbwm_ld_const(lines[st - 1], "de", k, sizeof k)) s = st - 1;
    else if (st >= 2 && !strcmp(lines[st - 1], "\tex\tde,hl\n")
             && gbwm_ld_const(lines[st - 2], "hl", k, sizeof k)) s = st - 2;
    else return 0;
    if (gbwm_any_dropped(drop, s, e)) return 0;
    if (!gbwm_de_dead(lines, n, drop, e, d_live, e_live)) return 0;
    int zero = !strcmp(k, "0");
    if (zero && f_live) return 0;
    int hl_live = ex && !gbwm_dead_after(lines, n, drop, e + 1, 0, 1);
    if (zero && !gbwm_dead_after(lines, n, drop, e + 1, 1, 0)) return 0;
    char slot[32], lo[128], hi[128], ldk[128];
    snprintf(slot, sizeof slot, "\tld\thl,%d\n", n1);
    snprintf(lo, sizeof lo, "\tld\t(hl),+((%s) & 255)\n", k);
    snprintf(hi, sizeof hi, "\tld\t(hl),+(((%s) >> 8) & 255)\n", k);
    snprintf(ldk, sizeof ldk, "\tld\thl,%s\n", k);
    const char *nl[8];
    int m = 0;
    nl[m++] = slot;
    nl[m++] = "\tadd\thl,sp\n";
    if (zero) {
        nl[m++] = "\txor\ta\n";
        nl[m++] = "\tld\t(hl+),a\n";
        nl[m++] = "\tld\t(hl),a\n";
        if (hl_live) { nl[m++] = "\tld\th,a\n"; nl[m++] = "\tld\tl,a\n"; }
    } else {
        nl[m++] = lo;
        nl[m++] = "\tinc\thl\n";
        nl[m++] = hi;
        if (hl_live) nl[m++] = ldk;
    }
    if (!gbwm_replace(lines, drop, s, e, nl, m)) return 0;
    *startp = s;
    return 1;
}

/* [gb-store-a] HL to a word slot:
     ex de,hl | ld de,hl
     ld hl,N; add hl,sp; ld (hl),e; inc hl; ld (hl),d
   ending at line `e` becomes
     ld a,l; ld d,h; ld hl,N; add hl,sp; ld (hl+),a; ld (hl),d
   One byte and 8 cycles less. HL, D and F end the same; A and E differ, so
   both must be dead after. */
static int gbsa_fired;   /* the last gbwm_try success was gb-store-a */
static int gbwm_store_a(char **lines, int n, char *drop, int e,
                        int e_live, int *startp)
{
    if (!(IS_GBZ80() && !opt_disabled("gb-store-a")) || e < 5) return 0;
    int st = e - 4;                               /* the `ld hl,N` */
    if (gbwm_any_dropped(drop, st - 1, e)) return 0;
    int n1;
    char c1[8];
    if (sscanf(lines[st], "\tld\thl,%d%1[\n]", &n1, c1) != 2) return 0;
    if (strcmp(lines[st + 1], "\tadd\thl,sp\n")
        || strcmp(lines[st + 2], "\tld\t(hl),e\n")
        || strcmp(lines[st + 3], "\tinc\thl\n")
        || strcmp(lines[st + 4], "\tld\t(hl),d\n"))
        return 0;
    if (strcmp(lines[st - 1], "\tex\tde,hl\n")
        && strcmp(lines[st - 1], "\tld\tde,hl\n"))
        return 0;
    /* The value came out of DE just before (`ex de,hl` or `ld hl,de`): copt
       folds that pair away and stores straight from DE, which is shorter. */
    if (st >= 2 && !drop[st - 2]
        && (!strcmp(lines[st - 2], "\tex\tde,hl\n")
            || !strcmp(lines[st - 2], "\tld\thl,de\n")))
        return 0;
    /* A trailing `ex de,hl` brings the value back into HL: the store-and-keep
       form, which the constant and zero rewrites fold better. */
    if (e + 1 < n && !strcmp(lines[e + 1], "\tex\tde,hl\n")) return 0;
    /* A constant or symbol value is stored as immediates elsewhere. */
    {
        char k[96];
        if (st >= 2 && !drop[st - 2] && gbwm_ld_const(lines[st - 2], "hl", k, sizeof k))
            return 0;
    }
    if (!gbwm_dead_after(lines, n, drop, e + 1, 1, 0)) return 0;
    if (e_live && !gbwm_dead_after3(lines, n, drop, e + 1, 0, 0, 1)) return 0;
    char slot[32];
    snprintf(slot, sizeof slot, "\tld\thl,%d\n", n1);
    const char *nl[6] = { "\tld\ta,l\n", "\tld\td,h\n", slot,
                          "\tadd\thl,sp\n", "\tld\t(hl+),a\n",
                          "\tld\t(hl),d\n" };
    if (!gbwm_replace(lines, drop, st - 1, e, nl, 6)) return 0;
    *startp = st - 1;
    gbsa_fired = 1;
    return 1;
}

/* [gb-word-mem] gbz80 has no `ld hl,(nn)` / `ld (nn),hl` and no indexed addressing, so a word
   read-modify-write or constant store walks the value through HL and DE. The memory forms are
   shorter and faster:

     word ++ (slot or global):  inc (hl); jr nz,ASMPC+4; inc hl; inc (hl)
     word --:                   ld a,(hl); sub 1; ld (hl+),a; jr nc,ASMPC+3; dec (hl)
     word = 0:                  xor a; ld (hl+),a; ld (hl),a
     slot = K, K in DE:         ld (hl),lo; inc hl; ld (hl),hi

   Each rewrite requires the registers it changes to be dead: A and HL by a forward walk that follows
   branches, D, E and F from the sweep. Tries every shape ending at line `e`. */
static int gbwm_try(char **lines, int n, char *drop, int e,
                    int d_live, int e_live, int f_live, int *startp)
{
    gbsa_fired = 0;
    if (drop[e]) return 0;
    if (IS_GBZ80() && !opt_disabled("gb-word-mem")
        && (gbwm_slot_step(lines, n, drop, e, d_live, e_live, f_live, startp)
            || gbwm_global_step(lines, n, drop, e, f_live, startp)
            || gbwm_slot_const(lines, n, drop, e, d_live, e_live, f_live, startp)
            || gbwm_zero_store(lines, n, drop, e, f_live, startp)))
        return 1;
    return gbwm_store_a(lines, n, drop, e, e_live, startp);
}

/* [hl-const-reuse] `ld hl,J` while HL is known to hold the constant K: drop
   it when J == K, step it when J == K +- 1 (`inc hl` / `dec hl`), else load
   only the byte that differs (`ld l,n` / `ld h,n`, 2 bytes against 3). HL ends with the same value either way, so no liveness
   is needed. The known value is forgotten at a label and at any line that
   may write H or L. Chains through runs of constant argument pushes. */
static void fold_hl_const_reuse(char **lines, char *drop, int n)
{
    if (opt_disabled("hl-const-reuse")) return;
    int known = 0, used = 0;   /* used: HL was read since the known load */
    long kv = 0;
    for (int i = 0; i < n; i++) {
        if (drop[i]) continue;
        const char *l = lines[i];
        if (l[0] != '\t' && l[0] != ' ') {
            if (l[0] != '\n' && l[0] != ';') known = 0;
            continue;
        }
        long v; char c1[4];
        if (sscanf(l, "\tld\thl,%ld%1[\n]", &v, c1) == 2) {
            v &= 0xFFFF;
            /* An unread known load is dead and is deleted later; leave the
               reload whole so that deletion still happens. */
            if (!used) known = 0;
            /* `ld hl,N; add hl,sp` has a shorter native form on these CPUs
               (`ld hl,sp+N`, LDSI, `(sp+n)`); keep it whole for that fold. */
            {
                int k = i + 1;
                while (k < n && (drop[k] || !strncmp(lines[k], "\tC_LINE", 7))) k++;
                if (k < n && !strcmp(lines[k], "\tadd\thl,sp\n")
                    && (IS_GBZ80() || IS_8085() || IS_RABBIT() || IS_KC160()))
                    known = 0;
            }
            if (known && v == kv) {
                drop[i] = 1;
            } else if (known && !IS_8085()
                       && (v == ((kv + 1) & 0xFFFF) || v == ((kv - 1) & 0xFFFF))) {
                /* One byte. 8085 inx/dcx write the K flag, so not there. */
                char *nl = strdup(v == ((kv + 1) & 0xFFFF) ? "\tinc\thl\n" : "\tdec\thl\n");
                if (nl) { free(lines[i]); lines[i] = nl; }
            } else if (known && ((v ^ kv) & 0xFF00) == 0) {
                char b[24]; snprintf(b, sizeof b, "\tld\tl,%ld\n", v & 0xFF);
                char *nl = strdup(b);
                if (nl) { free(lines[i]); lines[i] = nl; }
            } else if (known && ((v ^ kv) & 0x00FF) == 0) {
                char b[24]; snprintf(b, sizeof b, "\tld\th,%ld\n", (v >> 8) & 0xFF);
                char *nl = strdup(b);
                if (nl) { free(lines[i]); lines[i] = nl; }
            }
            if (!(known && v == kv)) used = 0;
            known = 1; kv = v;
            continue;
        }
        char m[16]; const char *o;
        if (!gw_split(l, m, sizeof m, &o)) continue;
        if (!strcmp(m, "C_LINE")) continue;
        if (line_reads_pair(l, "hl", 'h', 'l')) used = 1;
        InstrEffects e = instr_effects(l);
        if (e.unknown || e.is_call || e.is_boundary || (e.writes & IR_R_HL))
            known = 0;
    }
}

/* Carry is overwritten before anything can read it, on the straight line
   after `start`. Conservative: a branch or call answers no; a label is
   passed through (only this path's reads matter). */
static int carry_dead_after(char **lines, const char *drop, int n, int start)
{
    for (int j = start; j < n && j < start + 16; j++) {
        if (drop[j] || !strncmp(lines[j], "\tC_LINE", 7)) continue;
        const char *l = lines[j];
        if (l[0] != '\t') continue;                /* label: falls through */
        char m[16]; const char *o;
        if (!gw_split(l, m, sizeof m, &o)) return 0;
        if (!strcmp(m, "ld") || !strcmp(m, "ex") || !strcmp(m, "inc")
            || !strcmp(m, "dec") || !strcmp(m, "push") || !strcmp(m, "pop")) {
            if (!strcmp(m, "push") && strstr(l, "af")) return 0;   /* reads F */
            if (!strcmp(m, "pop") && strstr(l, "af")) return 1;    /* writes F */
            continue;
        }
        if (!strcmp(m, "and") || !strcmp(m, "or") || !strcmp(m, "xor")
            || !strcmp(m, "cp") || !strcmp(m, "sub") || !strcmp(m, "scf")
            || !strcmp(m, "neg") || !strcmp(m, "sla") || !strcmp(m, "sra")
            || !strcmp(m, "srl") || !strcmp(m, "rlca") || !strcmp(m, "rrca"))
            return 1;
        if (!strcmp(m, "add") && !strncmp(o, "a,", 2)) return 1;
        if (!strcmp(m, "add") && !strncmp(o, "hl,", 3)) return 1;
        return 0;
    }
    return 0;
}

/* [dead-sp-addr] `ld hl,N; add hl,sp` whose result is never read (an address
   formed for a load that was then folded to `(ix+d)`): drop the pair when HL
   and carry are both dead after it. */
static void fold_dead_sp_addr(char **lines, char *drop, int n)
{
    if (opt_disabled("dead-sp-addr")) return;
    for (int i = 0; i + 1 < n; i++) {
        if (drop[i]) continue;
        long v; char c1[4];
        if (sscanf(lines[i], "\tld\thl,%ld%1[\n]", &v, c1) != 2) continue;
        int k = i + 1;
        while (k < n && (drop[k] || !strncmp(lines[k], "\tC_LINE", 7))) k++;
        if (k >= n || strcmp(lines[k], "\tadd\thl,sp\n")) continue;
        if (!gbwm_dead_after3(lines, n, drop, k + 1, 0, 1, 0)) continue;
        if (!carry_dead_after(lines, drop, n, k + 1)) continue;
        drop[i] = 1;
        drop[k] = 1;
    }
}

/* [arg-pop-hl] The first stack argument read through `ld hl,2; add hl,sp;
   ld a,(hl+); ld h,(hl); ld l,a` (8 B): when A and DE are dead after it, take
   the word by popping the return address and the argument, then pushing both
   back (4 B, same time). */
static void fold_arg_pop_hl(char **lines, char *drop, int n)
{
    static const char *pat[5] = { "\tld\thl,2\n", "\tadd\thl,sp\n",
        "\tld\ta,(hl+)\n", "\tld\th,(hl)\n", "\tld\tl,a\n" };
    /* pop/push cost more than the walk on the CPUs with cheap loads (z180). */
    if ((c_cpu != CPU_Z80 && c_cpu != CPU_Z80N) || opt_disabled("arg-pop-hl")) return;
    for (int i = 0; i < n; i++) {
        if (drop[i] || strcmp(lines[i], pat[0])) continue;
        int idx[5] = { i, 0, 0, 0, 0 }, k = i, ok = 1;
        for (int p = 1; p < 5 && ok; p++) {
            k++;
            while (k < n && (drop[k] || !strncmp(lines[k], "\tC_LINE", 7))) k++;
            if (k >= n || strcmp(lines[k], pat[p])) ok = 0; else idx[p] = k;
        }
        if (!ok) continue;
        /* Followed by `ex de,hl` the argument wants to be in DE: pop it there
           directly (HL takes the return address and must be dead). */
        int x = idx[4] + 1;
        while (x < n && (drop[x] || !strncmp(lines[x], "\tC_LINE", 7))) x++;
        if (x < n && !strcmp(lines[x], "\tex\tde,hl\n")
            && gbwm_dead_after3(lines, n, drop, x + 1, 1, 1, 0)) {
            free(lines[idx[0]]); lines[idx[0]] = strdup("\tpop\thl\n");
            free(lines[idx[1]]); lines[idx[1]] = strdup("\tpop\tde\n");
            free(lines[idx[2]]); lines[idx[2]] = strdup("\tpush\tde\n");
            free(lines[idx[3]]); lines[idx[3]] = strdup("\tpush\thl\n");
            drop[idx[4]] = 1;
            drop[x] = 1;
            continue;
        }
        if (!gbwm_dead_after3(lines, n, drop, idx[4] + 1, 1, 0, 1)) continue;
        free(lines[idx[0]]); lines[idx[0]] = strdup("\tpop\tde\n");
        free(lines[idx[1]]); lines[idx[1]] = strdup("\tpop\thl\n");
        free(lines[idx[2]]); lines[idx[2]] = strdup("\tpush\thl\n");
        free(lines[idx[3]]); lines[idx[3]] = strdup("\tpush\tde\n");
        drop[idx[4]] = 1;
    }
}

/* [dead-ex-de-hl] `ex de,hl` after which neither HL nor DE is read before it
   is rewritten (a store that left its value in HL for a reader that never
   came): drop it. */
static void fold_dead_ex_de_hl(char **lines, char *drop, int n)
{
    if (IS_GBZ80() || opt_disabled("dead-ex-de-hl")) return;
    for (int i = 0; i + 1 < n; i++) {
        if (drop[i] || strcmp(lines[i], "\tex\tde,hl\n")) continue;
        if (!gbwm_dead_after3(lines, n, drop, i + 1, 0, 1, 1)) continue;
        drop[i] = 1;
    }
}

/* [ex-pair-hl] `ex de,hl; <rebuild HL>; ex de,hl` where HL is replaced right after: the first swap only
   kept the old HL safe in DE across the rebuild. Drop it; the rebuild overwrites the old HL directly and
   the second swap still leaves the new value in DE. The rebuild is a few `ld h/l,..` from A, B, C or a
   constant (or from H/L once written), plus `add hl,hl` once both are: it reads neither D, E nor the old
   HL. Seen in intbench crc16_ccitt under fastcall(1), 2 cycles a byte. */
static void fold_ex_pair_dead_hl(char **lines, char *drop, int n)
{
    if (IS_GBZ80() || opt_disabled("ex-pair-hl")) return;
    for (int i = 0; i < n; i++) {
        if (drop[i] || strcmp(lines[i], "\tex\tde,hl\n")) continue;
        int wh = 0, wl = 0, k = -1;
        for (int j = i + 1, cnt = 0; j < n && cnt < 8; j++) {
            if (drop[j] || !strncmp(lines[j], "\tC_LINE", 7)) continue;
            cnt++;
            const char *l = lines[j];
            if (!strcmp(l, "\tex\tde,hl\n")) { if (wh && wl) k = j; break; }
            if (!strcmp(l, "\tadd\thl,hl\n")) { if (wh && wl) continue; break; }
            if (strncmp(l, "\tld\t", 4) || (l[4] != 'h' && l[4] != 'l') || l[5] != ',') break;
            const char *src = l + 6;
            size_t len = strcspn(src, "\n");
            int ok = 0;
            if (len == 1 && strchr("abc", src[0])) ok = 1;
            else if (len == 1 && src[0] == 'h') ok = wh;
            else if (len == 1 && src[0] == 'l') ok = wl;
            else if (len >= 1 && isdigit((unsigned char)src[0]) && strspn(src, "0123456789") == len) ok = 1;
            if (!ok) break;
            if (l[4] == 'h') wh = 1; else wl = 1;
        }
        if (k < 0) continue;
        for (int j = k + 1; j < n; j++) {
            if (drop[j] || !strncmp(lines[j], "\tC_LINE", 7)) continue;
            if (lines[j][0] == '\t' && gbwm_kills_hl(lines[j])) drop[i] = 1;
            break;
        }
    }
}

/* [dead-ld-hl-a] `ld h,a; ld l,a` (either order) whose H and L are each
   rewritten before being read: the sign-mask widen ahead of a `& K` leaves it
   behind. Drop the pair; A is untouched either way. */
static int hl_halves_rewritten(char **lines, const char *drop, int n, int start)
{
    int hd = 0, ld = 0, dd = 0, ed = 0;
    for (int j = start, cnt = 0; j < n && cnt < 8; j++) {
        if (drop[j] || !strncmp(lines[j], "\tC_LINE", 7)) continue;
        cnt++;
        char m[16]; const char *o;
        if (lines[j][0] != '\t' || !gw_split(lines[j], m, sizeof m, &o)) return 0;
        /* `ld e,..; ld d,..; ex de,hl` rewrites HL from DE; the swap leaves the
           dropped value in DE, so DE must be dead after it */
        if (!strcmp(m, "ld") && (!strncmp(o, "e,", 2) || !strncmp(o, "d,", 2))) {
            if (strpbrk(o + 2, "hl")) return 0;
            if (o[0] == 'e') ed = 1; else dd = 1;
            continue;
        }
        if (!strcmp(lines[j], "\tld\thl,de\n")) return dd && ed;
        if (!strcmp(lines[j], "\tpop\thl\n") || !strcmp(lines[j], "\tld\thl,bc\n"))
            return 1;                               /* HL wholly rewritten */
        if (!strncmp(lines[j], "\tld\thl,", 7) && !strpbrk(lines[j] + 7, "hl("))
            return 1;
        if (!strcmp(lines[j], "\tex\tde,hl\n"))
            return dd && ed && gbwm_dead_after3(lines, n, drop, j + 1, 0, 0, 1);
        if (!strcmp(m, "ld") && (!strncmp(o, "h,", 2) || !strncmp(o, "l,", 2))) {
            if (strpbrk(o + 2, "hl")) return 0;
            if (o[0] == 'h') hd = 1; else ld = 1;
            if (hd && ld) return 1;
            continue;
        }
        if (!strcmp(m, "ld") && !strncmp(o, "a,", 2) && !strpbrk(o + 2, "hl"))
            continue;
        if ((!strcmp(m, "and") || !strcmp(m, "or") || !strcmp(m, "xor")
             || !strcmp(m, "cp") || !strcmp(m, "sub"))
            && !strpbrk(o, "hl"))
            continue;
        return 0;
    }
    return 0;
}

static void fold_dead_ld_hl_a(char **lines, char *drop, int n)
{
    if (opt_disabled("dead-ld-hl-a")) return;
    for (int i = 0; i + 1 < n; i++) {
        if (drop[i]) continue;
        int hl = !strcmp(lines[i], "\tld\th,a\n");
        if (!hl && strcmp(lines[i], "\tld\tl,a\n")) continue;
        int k = i + 1;
        while (k < n && (drop[k] || !strncmp(lines[k], "\tC_LINE", 7))) k++;
        if (k >= n || strcmp(lines[k], hl ? "\tld\tl,a\n" : "\tld\th,a\n"))
            continue;
        /* a following `ld a,<reg just copied from a>` is a no-op: drop it too */
        int k2 = k + 1;
        while (k2 < n && (drop[k2] || !strncmp(lines[k2], "\tC_LINE", 7))) k2++;
        int reload = k2 < n && !strcmp(lines[k2], hl ? "\tld\ta,l\n" : "\tld\ta,h\n");
        if (!hl_halves_rewritten(lines, drop, n, (reload ? k2 : k) + 1)) continue;
        drop[i] = 1;
        drop[k] = 1;
        if (reload) drop[k2] = 1;
    }
}

/* [slot-park-de] Frame-pointer mode on the Z80 family, where a word slot access
   is two byte accesses: `ld (ix+d),hl` ... `ld hl,(ix+d)` with D and E untouched
   between them and no other reference to the slot in the function is
   `ld de,hl` ... `ld hl,de`. DE must be dead after the reload: it may hold a
   cached value, or an earlier slot parked the same way. Skipped in a function
   that forms a frame address, since the slot could then be reached through a
   pointer. */
static int slot_ix_ref(const char *line, int d)
{
    char a[24], b[24];
    snprintf(a, sizeof a, "(ix%+d)", d);
    snprintf(b, sizeof b, "(ix%+d)", d + 1);
    return strstr(line, a) || strstr(line, b);
}

/* The `ret` at line k calls through a pointer: the function goes on after it. */
static int ret_is_dispatch(char **lines, const char *drop, int n, int k)
{
    for (k++; k < n; k++)
        if (!drop[k] && strncmp(lines[k], "\tC_LINE", 7))
            return lines[k][0] != '\t' && strstr(lines[k], "_fcret_") != NULL;
    return 0;
}

static void fold_slot_park_de(char **lines, char *drop, int n)
{
    if (opt_disabled("slot-park-de")) return;
    if (IS_EZ80() || IS_RABBIT() || IS_KC160() || IS_808x()
        || IS_GBZ80())
        return;
    for (int i = 0; i < n; i++) {
        const char *l = lines[i];
        if (!strncmp(l, "\tpush\tix\n", 9) && i > 12) return;      /* frame address */
        if (!strncmp(l, "\tadd\thl,sp\n", 12)
            && !(i + 1 < n && !strcmp(lines[i + 1], "\tld\tsp,hl\n")))
            return;                                     /* not the frame allocation */
        if (strstr(l, "\tlea\t")) return;
    }
    /* The frame size, from the prologue: the deepest word is read with pop and
       push, which the text does not show as an ix access. */
    int frame = -1, ip = -1;
    for (int i = 0; i + 1 < n && i < 12; i++)
        if (!strcmp(lines[i], "\tld\tix,0\n") && !strcmp(lines[i + 1], "\tadd\tix,sp\n")) {
            ip = i + 2;
            break;
        }
    if (ip < 0) return;
    {
        int k = ip, sz = 0;
        while (k < n && !strcmp(lines[k], "\tpush\taf\n")) { sz += 2; k++; }
        if (sz == 0 && k + 2 < n) {
            int v;
            char c2[4];
            if (sscanf(lines[k], "\tld\thl,-%d%1[\n]", &v, c2) == 2
                && !strcmp(lines[k + 1], "\tadd\thl,sp\n")
                && !strcmp(lines[k + 2], "\tld\tsp,hl\n"))
                sz = v;
        }
        frame = sz;
    }
    if (frame <= 0) return;
    for (int i = 0; i + 1 < n; i++) {
        int d;
        char c1[4];
        if (drop[i] || sscanf(lines[i], "\tld\t(ix%d),hl%1[\n]", &d, c1) != 2)
            continue;
        if (d <= -frame || d >= 0) continue;       /* bottom word, or not a local */
        char want[40];
        snprintf(want, sizeof want, "\tld\thl,(ix%+d)\n", d);
        int found = -1;
        for (int j = i + 1; j < n && j < i + 80; j++) {
            if (drop[j] || !strncmp(lines[j], "\tC_LINE", 7)) continue;
            if (lines[j][0] != '\t') break;                      /* label */
            if (!strcmp(lines[j], want)) { found = j; break; }
            if (slot_ix_ref(lines[j], d)) break;
            InstrEffects e = instr_effects(lines[j]);
            if (e.unknown || e.is_call || e.is_boundary
                || e.d_read || e.e_read || e.d_write || e.e_write
                || strstr(lines[j], "de") || strstr(lines[j], "\tex\t")
                || strstr(lines[j], "(sp"))
                break;
        }
        if (found < 0) continue;
        /* The slot must be dead after the reload: on the straight line below,
           its next reference is a whole-word store, or the function returns. */
        int dead = 0;
        for (int k = found + 1; k < n && k < found + 200; k++) {
            if (drop[k] || !strncmp(lines[k], "\tC_LINE", 7)) continue;
            if (lines[k][0] != '\t') continue;                   /* label: fall through */
            char sa[24], sb[24];
            snprintf(sa, sizeof sa, "\tld\t(ix%+d),hl\n", d);
            snprintf(sb, sizeof sb, "\tld\t(ix%+d),hl\n", d);
            if (!strcmp(lines[k], sa)) { dead = 1; break; }
            if (slot_ix_ref(lines[k], d)) break;                  /* read, or a part-word write */
            if (!strcmp(lines[k], "\tret\n")) {
                if (ret_is_dispatch(lines, drop, n, k)) continue;
                dead = 1;
                break;
            }
            if (!strncmp(lines[k], "\tjp", 3) || !strncmp(lines[k], "\tjr", 3)
                || !strncmp(lines[k], "\tdjnz", 5) || !strncmp(lines[k], "\trst", 4)
                || !strncmp(lines[k], "\treti", 5) || !strncmp(lines[k], "\tretn", 5)
                || !strncmp(lines[k], "\tldir", 5) || !strncmp(lines[k], "\tlddr", 5))
                break;
        }
        if (!dead || !gbwm_dead_after3(lines, n, drop, found + 1, 0, 0, 1)) continue;
        free(lines[i]);
        lines[i] = strdup("\tld\tde,hl\n");
        free(lines[found]);
        lines[found] = strdup("\tld\thl,de\n");
    }
}

/* S, P/V and H are overwritten before anything can read them, on the straight
   line after `start` (the flags `add a,a` and `add hl,hl` disagree on). Only a
   full S/Z/P/V/H writer kills them; a label, branch, call, `push af`, `daa` or
   anything unrecognised answers no. */
static int szph_dead_after(char **lines, const char *drop, int n, int start)
{
    for (int j = start; j < n && j < start + 16; j++) {
        if (drop[j] || !strncmp(lines[j], "\tC_LINE", 7)) continue;
        const char *l = lines[j];
        if (l[0] != '\t') return 0;
        char m[16]; const char *o;
        if (!gw_split(l, m, sizeof m, &o)) return 0;
        if (!strcmp(m, "and") || !strcmp(m, "or") || !strcmp(m, "xor")
            || !strcmp(m, "cp") || !strcmp(m, "sub") || !strcmp(m, "neg"))
            return 1;
        if ((!strcmp(m, "add") || !strcmp(m, "adc") || !strcmp(m, "sbc"))
            && !strncmp(o, "a,", 2))
            return 1;
        if ((!strcmp(m, "inc") || !strcmp(m, "dec"))
            && strncmp(o, "hl", 2) && strncmp(o, "de", 2) && strncmp(o, "bc", 2)
            && strncmp(o, "sp", 2) && strncmp(o, "ix", 2) && strncmp(o, "iy", 2))
            return 1;
        if (!strcmp(m, "ld") || !strcmp(m, "ex") || !strcmp(m, "inc")
            || !strcmp(m, "dec") || (!strcmp(m, "add") && !strncmp(o, "hl,", 3))) {
            if (!strcmp(m, "ld") && (strstr(l, "a,i\n") || strstr(l, "a,r\n")))
                return 0;                                   /* sets P/V */
            continue;
        }
        if ((!strcmp(m, "push") || !strcmp(m, "pop")) && !strstr(l, "af"))
            continue;
        /* read neither S nor P/V; carry (which they may read) is 0 either way */
        if (!strcmp(m, "rlca") || !strcmp(m, "rrca") || !strcmp(m, "rla")
            || !strcmp(m, "rra") || !strcmp(m, "scf") || !strcmp(m, "ccf")
            || !strcmp(m, "cpl"))
            continue;
        if (!strcmp(m, "pop") && strstr(l, "af")) return 1;
        /* A C function (or the fnptr trampoline into one) never reads the
           caller's flags; an asm helper might, so it answers live. */
        if (!strcmp(m, "call") && !strchr(o, ',')
            && (o[0] == '_' || !strncmp(o, "l_jphl\n", 7)
                || !strncmp(o, "l_jpix\n", 7) || !strncmp(o, "l_jpiy\n", 7)))
            return 1;
        return 0;
    }
    return 0;
}

/* Non-zero if D (want_d) or E (want_e) may be read on some path from line
   `start`, tracking the halves separately: `ld e,a; ld (ix+d),e` rewrites E
   and reads only the new E, while D stays dead. Branches are followed; `ex
   de,hl`, an `ASMPC` skip and anything instr_effects cannot place answer live.
   `seen` memoises (line, state). */
static int de_half_live_walk(char **lines, int n, const char *drop, int start,
                             int want_d, int want_e, unsigned char *seen, int depth)
{
    if (depth > 32) return 1;
    for (int j = start; j < n; j++) {
        int st = (want_d ? 1 : 0) | (want_e ? 2 : 0);
        if (!st) return 0;
        if (drop[j]) continue;
        if (seen[j] & (1u << st)) return 0;
        seen[j] |= (unsigned char)(1u << st);
        if (lines[j][0] != '\t') continue;              /* label: falls through */
        char m[16]; const char *o;
        if (!gw_split(lines[j], m, sizeof m, &o)) continue;
        if (!strcmp(m, "C_LINE")) continue;
        if (!strcmp(m, "ex")) {
            InstrEffects xe; memset(&xe, 0, sizeof xe);
            ex_swap_effects(lines, n, drop, j, &xe);   /* [ex-swap-dead] */
            return !xe.d_write;
        }
        char tgt[64];
        if (xline_branch_target(lines[j], tgt, sizeof tgt)) {
            if (!strncmp(tgt, "ASMPC+", 6)) return 1;
            int t = de_label_line(lines, n, tgt);
            if (t < 0) return 1;
            if (de_half_live_walk(lines, n, drop, t, want_d, want_e, seen, depth + 1))
                return 1;
            if (!strchr(lines[j], ',') && strncmp(lines[j] + 1, "djnz", 4))
                return 0;
            continue;
        }
        InstrEffects e = instr_effects(lines[j]);
        if (e.unknown || e.is_call || e.is_boundary) return 1;
        if ((want_d && e.d_read) || (want_e && e.e_read)) return 1;
        if (want_d && e.d_write) want_d = 0;
        if (want_e && e.e_write) want_e = 0;
    }
    return 1;
}

static int de_halves_dead_after(char **lines, int n, const char *drop, int start)
{
    unsigned char *seen = calloc((size_t)(n > 0 ? n : 1), 1);
    if (!seen) return 0;
    int live = de_half_live_walk(lines, n, drop, start, 1, 1, seen, 0);
    free(seen);
    return !live;
}

/* [slot-bitop-de] A 16-bit and/or/xor of two (ix+d) word slots, staged as
     ld de,(ix+p); ld hl,(ix+q); ld a,l; OP e; ld l,a; ld a,h; OP d; ld h,a
   becomes byte-direct `ld a,(ix+q); OP (ix+p); ld l,a; ld a,(ix+q+1);
   OP (ix+p+1); ld h,a` when DE is dead after it (the replacement never loads
   DE). Was copt #285r, which could not see whether DE is read next. */
static void set_line(char **lines, int i, const char *fmt, ...)
{
    char buf[96];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    char *d = strdup(buf);
    if (!d) return;
    free(lines[i]);
    lines[i] = d;
}

static void fold_slot_bitop_de(char **lines, char *drop, int n)
{
    if (opt_disabled("slot-bitop-de") || IS_EZ80() || IS_GBZ80() || IS_KC160()
        || (IS_RABBIT() && !IS_RABBIT4K()) || IS_808x() || IS_KR580VM1())
        return;
    for (int i = 0; i + 7 < n; i++) {
        int k[8], c = 0, j = i;
        while (c < 8 && j < n) {
            if (drop[j] || !strncmp(lines[j], "\tC_LINE", 7)) { j++; continue; }
            if (lines[j][0] != '\t') break;
            k[c++] = j++;
        }
        if (c < 8) continue;
        int p, q; char c1[4], c2[4], op[4], op2[4];
        if (sscanf(lines[k[0]], "\tld\tde,(ix%d)%1[\n]", &p, c1) != 2) continue;
        if (sscanf(lines[k[1]], "\tld\thl,(ix%d)%1[\n]", &q, c2) != 2) continue;
        if (strcmp(lines[k[2]], "\tld\ta,l\n") || strcmp(lines[k[4]], "\tld\tl,a\n")
            || strcmp(lines[k[5]], "\tld\ta,h\n") || strcmp(lines[k[7]], "\tld\th,a\n"))
            continue;
        if (sscanf(lines[k[3]], "\t%3[a-z]\te%1[\n]", op, c1) != 2
            || sscanf(lines[k[6]], "\t%3[a-z]\td%1[\n]", op2, c2) != 2
            || strcmp(op, op2)
            || (strcmp(op, "and") && strcmp(op, "or") && strcmp(op, "xor")))
            continue;
        if (p < -128 || p > 126 || q < -128 || q > 126) continue;
        if (!de_halves_dead_after(lines, n, drop, k[7] + 1)) continue;
        set_line(lines, k[0], "\tld\ta,(ix%+d)\n", q);
        set_line(lines, k[1], "\t%s\t(ix%+d)\n", op, p);
        drop[k[2]] = 1;
        set_line(lines, k[3], "\tld\tl,a\n");
        drop[k[4]] = 1;
        set_line(lines, k[5], "\tld\ta,(ix%+d)\n", q + 1);
        set_line(lines, k[6], "\t%s\t(ix%+d)\n", op, p + 1);
        i = k[7];
    }
}

/* [mask-shl-a] `ld a,(ix+d); and K; ld l,a; ld h,0; add hl,hl` with K <= 127
   doubles in A instead (`and K; add a,a; ld l,a; ld h,0`, 7 cycles fewer) when
   A is dead after it (it ends holding 2x, not x) and S, P/V and H are too (Z, C
   and N agree: the masked value is under 128). Was copt #285q. Not Rabbit,
   where it is no faster and a byte longer. */
static void fold_mask_shl_a(char **lines, char *drop, int n)
{
    if (opt_disabled("mask-shl-a") || IS_RABBIT()) return;
    for (int i = 0; i + 4 < n; i++) {
        int k[5], c = 0, j = i;
        while (c < 5 && j < n) {
            if (drop[j] || !strncmp(lines[j], "\tC_LINE", 7)) { j++; continue; }
            if (lines[j][0] != '\t') break;
            k[c++] = j++;
        }
        if (c < 5) continue;
        int d; long km; char c1[4], c2[4];
        if (sscanf(lines[k[0]], "\tld\ta,(ix%d)%1[\n]", &d, c1) != 2) continue;
        if (sscanf(lines[k[1]], "\tand\t%ld%1[\n]", &km, c2) != 2 || km < 0 || km > 127)
            continue;
        if (strcmp(lines[k[2]], "\tld\tl,a\n") || strcmp(lines[k[3]], "\tld\th,0\n")
            || strcmp(lines[k[4]], "\tadd\thl,hl\n"))
            continue;
        if (!gbwm_dead_after3(lines, n, drop, k[4] + 1, 1, 0, 0)) continue;
        if (!szph_dead_after(lines, drop, n, k[4] + 1)) continue;
        set_line(lines, k[2], "\tadd\ta,a\n");
        set_line(lines, k[3], "\tld\tl,a\n");
        set_line(lines, k[4], "\tld\th,0\n");
        i = k[4];
    }
}

/* [tos-rmw] A read-modify-write of the stack-top slot:
     pop hl / push hl / <body> / pop de / push hl  ->  pop hl / <body> / push hl
   The read's push and the write's pop cancel when the body is straight-line
   and cannot see the stack (no push/pop/call/branch/label, no memory
   operand), and DE is dead after the write. */
static void fold_tos_rmw(char **lines, char *drop, int n)
{
    if (opt_disabled("tos-rmw")) return;
    for (int i = 0; i + 1 < n; i++) {
        if (drop[i] || strcmp(lines[i], "\tpop\thl\n")) continue;
        int p = i + 1;
        while (p < n && (drop[p] || !strncmp(lines[p], "\tC_LINE", 7))) p++;
        if (p >= n || strcmp(lines[p], "\tpush\thl\n")) continue;
        for (int j = p + 1; j < n; j++) {
            if (drop[j] || !strncmp(lines[j], "\tC_LINE", 7)) continue;
            const char *l = lines[j];
            if (l[0] != '\t') break;                      /* label */
            if (!strcmp(l, "\tpop\tde\n")) {
                int k = j + 1;
                while (k < n && (drop[k] || !strncmp(lines[k], "\tC_LINE", 7))) k++;
                if (k < n && !strcmp(lines[k], "\tpush\thl\n")
                    && gbwm_dead_after3(lines, n, drop, k + 1, 0, 0, 1)) {
                    drop[p] = 1;
                    drop[j] = 1;
                }
                break;
            }
            char m[16]; const char *o;
            if (!gw_split(l, m, sizeof m, &o)) break;
            if (strchr(l, '(') || strstr(l, "sp")) break;
            InstrEffects e = instr_effects(l);
            if (e.unknown || e.is_call || e.is_boundary) break;
            if (!strcmp(m, "push") || !strcmp(m, "pop") || !strcmp(m, "jp")
                || !strcmp(m, "jr") || !strcmp(m, "djnz") || !strncmp(m, "ret", 3)
                || !strcmp(m, "rst") || !strcmp(m, "call"))
                break;
        }
    }
}

/* [lhlx-bc] A BC word reload copied straight back into HL
     ld hl,N / add hl,sp / ld c,(hl) / inc hl / ld b,(hl) / ld hl,bc
   becomes, on the 8085, `ld de,sp+N / ld hl,(de) / ld bc,hl` (LDSI+LHLX). HL and BC end with the same
   word; DE ends holding the slot address, so D and E must be dead, and F too (`add hl,sp` writes carry,
   this does not). N is LDSI's unsigned byte. Only the dead-DE case: ADR 0039 left the live-DE form alone
   and ADR 0038 refused retargeting the cost rows. */
static int try_fold_8085_bc_lhlx(char **lines, char *drop, int i,
                                 int d_live, int e_live, int f_live)
{
    int n;
    char *a, *b, *c;
    if (!IS_8085() || opt_disabled("lhlx-bc") || d_live || e_live || f_live)
        return 0;
    if (i < 5 || drop[i] || drop[i - 1] || drop[i - 2] || drop[i - 3]
        || drop[i - 4] || drop[i - 5])
        return 0;
    if (strcmp(lines[i],     "\tld\thl,bc\n") != 0) return 0;
    if (strcmp(lines[i - 1], "\tld\tb,(hl)\n") != 0) return 0;
    if (strcmp(lines[i - 2], "\tinc\thl\n") != 0) return 0;
    if (strcmp(lines[i - 3], "\tld\tc,(hl)\n") != 0) return 0;
    if (strcmp(lines[i - 4], "\tadd\thl,sp\n") != 0) return 0;
    if (sscanf(lines[i - 5], "\tld\thl,%d\n", &n) != 1 || n < 0 || n > 255)
        return 0;
    a = malloc(32);
    if (!a) return 0;
    snprintf(a, 32, "\tld\tde,sp+%d\n", n);
    b = strdup("\tld\thl,(de)\n");
    c = strdup("\tld\tbc,hl\n");
    if (!b || !c) { free(a); free(b); free(c); return 0; }
    free(lines[i - 5]); lines[i - 5] = a;
    free(lines[i - 4]); lines[i - 4] = b;
    free(lines[i - 3]); lines[i - 3] = c;
    drop[i - 2] = drop[i - 1] = drop[i] = 1;
    return 1;
}

/* [byte-ret] A is dead after the pair when every straight-line follower
   ignores A or overwrites it, or the path ends at an unconditional ret.
   A label, branch, call, or read of A refuses. ret itself does not read A.
   adr/0104. */
static int byte_ret_a_dead(char **lines, const char *drop, int n, int start)
{
    int budget = 48;
    for (int j = start; j < n && budget > 0; j++) {
        if (drop[j]) continue;
        budget--;
        if (lines[j][0] != '\t') return 0;
        if (gw_kills_a(lines[j])) return 1;
        if (!strcmp(lines[j], "\tret\n")) return 1;
        if (!gw_no_a_read(lines[j])) return 0;
    }
    return 0;
}

/* [byte-ret] `ld a,N` / `ld l,a` puts a constant byte in L via A. `ld l,N`
   leaves L and H the same and drops the copy in A. N is 1..255: `ld a,0`
   is the xor-a rung's input and stays. `--opt-disable=byte-ret` opts out.
   adr/0104. */
static int try_fold_byte_ret(char **lines, char *drop, int n, int i)
{
    int imm;
    char expect[32];
    char buf[32];
    char *nl;
    if (opt_disabled("byte-ret") || i < 1 || drop[i] || drop[i - 1])
        return 0;
    if (strcmp(lines[i], "\tld\tl,a\n") != 0)
        return 0;
    if (sscanf(lines[i - 1], "\tld\ta,%d\n", &imm) != 1
        || imm < 1 || imm > 255)
        return 0;
    snprintf(expect, sizeof expect, "\tld\ta,%d\n", imm);
    if (strcmp(lines[i - 1], expect) != 0)
        return 0;
    if (!byte_ret_a_dead(lines, drop, n, i + 1))
        return 0;
    snprintf(buf, sizeof buf, "\tld\tl,%d\n", imm);
    nl = strdup(buf);
    if (!nl) return 0;
    free(lines[i]);
    lines[i] = nl;
    drop[i - 1] = 1;
    return 1;
}

/* [tos-rmw] A long read-modify-written on the top of the stack is loaded
   without removing it (`pop hl; pop de; push de; push hl`) and replaced at the
   end (`pop bc; pop bc; push de; push hl`). With only register operations in
   between, the copy and the replacement cancel: keep the two pops, drop the
   other six. Anything that names memory or the stack pointer in between blocks
   it, so a popped slot is never read or hit by a push while it is empty. */
static int tos_rmw_body_ok(const char *l)
{
    if (l[0] != '\t') return 0;
    const char *e = l + 1;
    while (*e && *e != '\t' && *e != ' ' && *e != '\n') e++;
    size_t n = (size_t)(e - l - 1);
    static const char *ok[] = {"ld", "xor", "and", "or", "add", "adc", "sub",
        "sbc", "inc", "dec", "cp", "rl", "rr", "sla", "sra", "srl", "rla",
        "rra", "rlca", "rrca", "cpl", "neg", "ex", "bit", "res", "set", NULL};
    int found = 0;
    for (int k = 0; ok[k]; k++)
        if (strlen(ok[k]) == n && !strncmp(l + 1, ok[k], n)) { found = 1; break; }
    if (!found) return 0;
    if (strchr(e, '(') || strstr(e, "sp")) return 0;
    return 1;
}

static void try_fold_tos_rmw(char **lines, char *drop, int n, int i)
{
    if (opt_disabled("tos-rmw")) return;
    if (i + 3 >= n || strcmp(lines[i], "\tpop\thl\n") || strcmp(lines[i + 1], "\tpop\tde\n")
        || strcmp(lines[i + 2], "\tpush\tde\n") || strcmp(lines[i + 3], "\tpush\thl\n"))
        return;
    for (int j = i + 4; j < n && j < i + 4 + 40; j++) {
        if (j + 3 < n && !strcmp(lines[j], "\tpop\tbc\n") && !strcmp(lines[j + 1], "\tpop\tbc\n")
            && !strcmp(lines[j + 2], "\tpush\tde\n") && !strcmp(lines[j + 3], "\tpush\thl\n")) {
            drop[i + 2] = drop[i + 3] = drop[j] = drop[j + 1] = 1;
            return;
        }
        if (lines[j][0] == '\n' || !strncmp(lines[j], "\tC_LINE", 7)) continue;
        if (!tos_rmw_body_ok(lines[j])) return;
    }
}

/* [byte-ret] The final stage after tail merging. Merging must see the original
   `ld l,a` tails: narrowing first makes constant returns differ and a merge
   that would have paid is lost. The pair that remains adjacent after the merge
   is by construction one whose A is not needed by a shared tail. */
static void filter_byte_ret(FILE *out, FILE *src)
{
    char **lines;
    int n;
    if (!slurp_lower_lines(src, &lines, &n)) {
        copy_lower_stream(out, src);
        return;
    }
    char *drop = calloc((size_t)(n > 0 ? n : 1), 1);
    if (drop)
        for (int i = 0; i < n; i++) {
            try_fold_byte_ret(lines, drop, n, i);
            try_fold_tos_rmw(lines, drop, n, i);
        }
    for (int i = 0; i < n; i++) {
        if (!drop || !drop[i]) fputs(lines[i], out);
        free(lines[i]);
    }
    free(lines); free(drop);
}

/* Backward BC-liveness sweep: delete every dead `ld bc,hl` park. Also carries
   the DE park sweep above — one pass, one line decomposition per line. */
/* [dead-ld-hl-const] `ld hl,N` that no path reads: a rematerialised constant
   loaded at its definition for a consumer that did not come. */
static void fold_dead_ld_hl_const(char **lines, char *drop, int n)
{
    if (opt_disabled("dead-ld-hl-const")) return;
    for (int i = 0; i + 1 < n; i++) {
        long v; char c1[4];
        if (drop[i] || sscanf(lines[i], "\tld\thl,%ld%1[\n]", &v, c1) != 2) continue;
        gbwm_see_halves = 1;
        if (gbwm_dead_after3(lines, n, drop, i + 1, 0, 1, 0)) drop[i] = 1;
        gbwm_see_halves = 0;
    }
}

/* [sp-addr-ofs] Fold a constant step into the sp offset it follows:
   `ld hl,K; add hl,sp; inc hl` (or dec, or `ld de,M; add hl,de`) becomes
   `ld hl,K'; add hl,sp`. The steps leave the same HL; the de form also needs DE
   dead, since it drops the load, and carry dead when an offset is negative. Runs last,
   so the other folds see the unfolded shape. */
static void fold_sp_addr_ofs(char **lines, char *drop, int n)
{
    if (opt_disabled("sp-addr-ofs")) return;
    for (int i = 0; i + 1 < n; i++) {
        if (drop[i]) continue;
        long k, m; char c1[4];
        if (sscanf(lines[i], "\tld\thl,%ld%1[\n]", &k, c1) != 2) continue;
        int j = i + 1;
        while (j < n && (drop[j] || !strncmp(lines[j], "\tC_LINE", 7))) j++;
        if (j >= n || strcmp(lines[j], "\tadd\thl,sp\n")) continue;
        long total = k;
        int folded = 0;
        for (j++; j < n; j++) {
            if (drop[j] || !strncmp(lines[j], "\tC_LINE", 7)) continue;
            if (!strcmp(lines[j], "\tinc\thl\n")) total++;
            else if (!strcmp(lines[j], "\tdec\thl\n")) total--;
            else if (sscanf(lines[j], "\tld\tde,%ld%1[\n]", &m, c1) == 2) {
                int a = j + 1;
                while (a < n && (drop[a] || !strncmp(lines[a], "\tC_LINE", 7))) a++;
                if (a >= n || strcmp(lines[a], "\tadd\thl,de\n")) break;
                if (!gbwm_dead_after3(lines, n, drop, a + 1, 0, 0, 1)) break;
                /* non-negative offsets carry alike, short of sp wrapping */
                if ((m < 0 || total < 0) && !carry_dead_after(lines, drop, n, a + 1))
                    break;
                total += m;
                drop[a] = 1;
            }
            else break;
            drop[j] = 1;
            folded = 1;
        }
        if (!folded) continue;
        char buf[40];
        snprintf(buf, sizeof buf, "\tld\thl,%ld\n", total);
        free(lines[i]);
        lines[i] = strdup(buf);
    }
}

static void filter_dead_bc_parks(FILE *out, FILE *src)
{
    char **lines;
    int n;
    if (!slurp_lower_lines(src, &lines, &n)) {
        copy_lower_stream(out, src);
        return;
    }
    char *drop = calloc((size_t)(n > 0 ? n : 1), 1);
    if (drop) {
        /* Forward pre-pass: collapse a park's redundant HL recover. Right after
           `ld bc,hl` (BC=HL), an adjacent `ld hl,bc` is a no-op (HL already
           holds the value) — this is copt #285c, but doing it here first lets
           the liveness scan below see past the recover, so a park whose ONLY
           BC reader was that recover becomes droppable in this same pass (else
           copt removes the recover only AFTER the scan has run, orphaning the
           now-dead park). Dropping the recover is always safe: HL is unchanged. */
        for (int i = 0; i + 1 < n; i++)
            if (strcmp(lines[i], "\tld\tbc,hl\n") == 0
                && strcmp(lines[i + 1], "\tld\thl,bc\n") == 0)
                drop[i + 1] = 1;
        /* [gwiden] Fold `ld a,(_g); ld l,a; ld h,0` -> `ld hl,(_g); ld h,0`
           where A is provably dead after. Done here, before the liveness scan,
           so the scan sees the final text — and done here at all because this
           is the only place in the pipeline with real per-line liveness. copt
           did it blind and miscompiled; see gw_fold_byte_global_widens. */
        gw_fold_byte_global_widens(lines, n, drop);
        gw_fold_byte_ld_direct(lines, n, drop);
        fold_hl_const_reuse(lines, drop, n);
        /* [IR_DEADDE_FOLD] Delete a store-then-dead-reload bracket where DE
           was never touched in between — see the function comment above.
           Bounded forward scan, self-contained (no liveness state needed
           from the backward sweep below), so it runs as a pre-pass here. */
        fold_dead_de_reload(lines, drop, n);
        fold_dead_sp_addr(lines, drop, n);
        fold_dead_ld_hl_const(lines, drop, n);
        fold_dead_ex_de_hl(lines, drop, n);
        fold_ex_pair_dead_hl(lines, drop, n);
        fold_arg_pop_hl(lines, drop, n);
        fold_dead_ld_hl_a(lines, drop, n);
        fold_slot_park_de(lines, drop, n);
        fold_slot_bitop_de(lines, drop, n);
        fold_mask_shl_a(lines, drop, n);
        fold_const_xorflip(lines, drop, n);
        fold_xorflip_chain(lines, drop, n);
        int b_live = 0, c_live = 0, d_live = 0, e_live = 0;
        /* [xor-a] F-liveness for the `ld a,0` -> `xor a` rewrite. Starts LIVE:
           the buffer end is the end of this function's text, and the walk has
           seen nothing yet. */
        int f_live = 1;
        /* [bc-flow] Label table + BC liveness at each label, so a branch can
           be followed instead of assumed to read BC. */
        char **lbl = NULL; char *lb = NULL, *lc = NULL, *lf = NULL;
        /* [de-flow] DE liveness at each label, from the same fixpoint. */
        char *ldl = NULL, *lel = NULL;
        int nlbl = 0, bcflow = 1;
        int deflow = 1;
        lbl = calloc((size_t)(n > 0 ? n : 1), sizeof *lbl);
        lb  = calloc((size_t)(n > 0 ? n : 1), 1);
        lc  = calloc((size_t)(n > 0 ? n : 1), 1);
        lf  = calloc((size_t)(n > 0 ? n : 1), 1);
        ldl = calloc((size_t)(n > 0 ? n : 1), 1);
        lel = calloc((size_t)(n > 0 ? n : 1), 1);
        if (!ldl || !lel) deflow = 0;
        if (!lbl || !lb || !lc || !lf) bcflow = deflow = 0;
        else {
            for (int i = 0; i < n; i++) {
                char nm[64];
                if (xline_label(lines[i], nm, sizeof nm)) {
                    lbl[nlbl] = strdup(nm);
                    if (!lbl[nlbl]) { bcflow = deflow = 0; break; }
                    nlbl++;
                }
            }
        }
        /* One fixpoint serves BC, F and DE. */
        if (bcflow || deflow)
            bc_live_at_labels(lines, n, lbl, nlbl, lb, lc, lf,
                              deflow ? ldl : NULL, deflow ? lel : NULL);
        int de_verify  = de_sweep_on();              /* IR_DEPARK_SWEEP */
        if (de_verify) dpk_funcs++;
        for (int i = n - 1; i >= 0; i--) {
            if (drop[i]) continue;                 /* collapsed recover: gone */
            int poff = 0;
            if (de_park_group(lines, i, &poff)) {
                int back_dead = (!d_live && !e_live);
                int reader = -1;
                int fwd = de_verify
                        ? de_forward_needed(lines, n, i + 1, &reader) : -1;
                if (de_verify) dpk_total++;
                if (de_verify && back_dead && fwd == 1) {
                    dpk_viol++;
                    fprintf(stderr, "DEPARKVIOLATION park@%d off=%d reader@%d: %s",
                            i, poff, reader,
                            (reader >= 0 && reader < n) ? lines[reader] : "?\n");
                    if (de_verify >= 3)
                        for (int q = i; q <= reader && q < n && q < i + 60; q++)
                            fprintf(stderr, "   %c%4d %s",
                                    drop[q] ? 'x' : ' ', q, lines[q]);
                } else if (de_verify && back_dead == (fwd == 0)) dpk_agree++;
                else if (de_verify) dpk_conserv++;
                if (back_dead) {
                    if (de_verify) dpk_dead++;
                    char *nl = malloc(40);
                    if (nl) {
                        snprintf(nl, 40, "\tld\tde,sp+%d\n", poff);
                        free(lines[i - 2]); lines[i - 2] = nl;
                        drop[i] = drop[i - 3] = 1;     /* pop de, push de */
                    } else if (de_verify) dpk_dead--;   /* OOM: not dropped */
                }
                /* Either way DE's liveness passes through unchanged: parked, the
                   pair is restored; unparked, it was dead on both sides. */
                i -= 3;
                continue;
            }
            /* [gb-word-mem] The new text leaves BC and DE as the old text found
               them (DE was required dead where the old text wrote it) and
               writes F before it reads it, so only F changes here. */
            {
                int gs;
                if (gbwm_try(lines, n, drop, i, d_live, e_live, f_live, &gs)) {
                    f_live = 0;
                    /* [gb-store-a] E was proven dead after and is not read;
                       D is written before it is read. */
                    if (gbsa_fired) d_live = e_live = 0;
                    i = gs;
                    continue;
                }
            }
            /* [addr-fold] `ex de,hl; ld hl,_sym; add hl,de` -> `ld de,_sym;
               add hl,de` (-1 byte). The add is symmetric, but the new text
               leaves DE holding the symbol instead of the old HL, so DE must
               be dead after the add: the belief cache can keep using the
               swapped value. Then the sweep carries on at the add. */
            /* VM1 and Rabbit keep the `ex de,hl` form. */
            if (i >= 2 && !IS_KR580VM1() && !IS_RABBIT() && !opt_disabled("addr-fold")
                && !strcmp(lines[i], "\tadd\thl,de\n")
                && !drop[i - 1] && !drop[i - 2]
                && !strcmp(lines[i - 2], "\tex\tde,hl\n")
                && gbwm_de_dead(lines, n, drop, i, d_live, e_live)) {
                char sym[64], ld[80];
                if (gbwm_ld_sym(lines[i - 1], "hl", sym, sizeof sym)) {
                    snprintf(ld, sizeof ld, "\tld\tde,%s\n", sym);
                    const char *nl[2] = { ld, "\tadd\thl,de\n" };
                    if (gbwm_replace(lines, drop, i - 2, i, nl, 2))
                        continue;
                }
            }
            char bftgt[64];
            InstrEffects e = instr_effects(lines[i]);   /* single query (composes bc_line_effect) */
            ex_swap_effects(lines, n, drop, i, &e);
            /* [xor-a] f_live here is the answer for the code AFTER line i,
               which is exactly what decides whether defining F costs anything.
               Rewrite first, then fold line i into the liveness. */
            if (!f_live && !strcmp(lines[i], "\tld\ta,0\n")) {
                char *nl = strdup("\txor\ta\n");
                if (nl) { free(lines[i]); lines[i] = nl; }
            }
            /* [lhlx-bc] See try_fold_8085_bc_lhlx. Must run before
               [ldsi-addr]: both match this walk, and this one consumes the
               `add hl,sp` the address rung would otherwise rewrite. */
            if (try_fold_8085_bc_lhlx(lines, drop, i, d_live, e_live, f_live))
                continue;
            /* [ldsi-addr] 8085 only. `ld hl,N; add hl,sp` (4 B, 20 c) becomes `ld de,sp+N; ex de,hl` (3 B, 14 c)
   via LDSI. Three hazards: D and E must be dead after (`ex de,hl` leaves DE holding the old HL); F must
   be dead (`add hl,sp` writes carry, LDSI does not); N must be 0..255 (LDSI's operand is one unsigned
   byte, i8085_inst.c). Same liveness as [xor-a]. adr/0039. */
            try_fold_8085_addr_pair(lines, drop, i, d_live, e_live, f_live,
                                    "ldsi-addr", "\tadd\thl,sp\n",
                                    "\tld\thl,%d\n", "\tld\tde,sp+%d\n");
            /* [ldhi-addr] LDSI's sibling. `ld de,N; add hl,de` becomes `ld de,hl+N; ex de,hl` (LDHI, 3 B, 14 c).
   Same hazards: D and E dead after (the original leaves DE = N, the rewrite the OLD HL); F dead (`add
   hl,de` writes carry); N in 0..255, which fails often here (bench constants such as 13849). adr/0077. */
            try_fold_8085_addr_pair(lines, drop, i, d_live, e_live, f_live,
                                    "ldhi-addr", "\tadd\thl,de\n",
                                    "\tld\tde,%d\n", "\tld\tde,hl+%d\n");
            /* [z80n-add-a] z80n only. `ld e,a; ld d,0; add hl,de` (4 B, 22 c, spends DE) becomes `add hl,a` (ED 31,
   2 B, 8 c). Needs D and E dead after (the zero-extended value stops existing), F dead (`add hl,a`
   writes no flags), and A preserved between the pair and the add with D/E unread there
   (zn_widen_pair_for walks that window). adr/0078. */
            if (IS_Z80N()
                && !d_live && !e_live && !f_live
                && !drop[i] && !strcmp(lines[i], "\tadd\thl,de\n")) {
                int p = zn_widen_pair_for(lines, i, drop);
                if (p >= 0) {
                    char *nl = strdup("\tadd\thl,a\n");
                    if (nl) {
                        free(lines[i]); lines[i] = nl;
                        drop[p] = drop[p + 1] = 1;
                    }
                }
            }
            fold_de_pool_remat_add(lines, drop, i, d_live, e_live);
            /* [idx-rmw-de] Indexed word RMW. The old form parks the address in BC because the word load walks the
   value through HL (the A→HL reader) and strands it, then rebuilds HL from BC to store back:
     ld bc,hl; ld a,(hl+); ld h,(hl); ld l,a; inc hl; ex de,hl; ld hl,bc; ld (hl),e; inc hl; ld (hl),d
   Once the address is in HL and not consumed by the load, `dec hl` recovers it:
     ld e,(hl); inc hl; ld d,(hl); dec hl; inc de; ld (hl),e; inc hl; ld (hl),d   (8 B against 14, no BC)
   B, C, D and E must be dead after (the old form left DE holding the incremented value). No flag
   condition. ADR 0088 sized this census site; this is an exact 10-line match, not a general change. */
            if (!b_live && !c_live
                && !d_live && !e_live
                && i >= 9 && !drop[i] && !drop[i-1] && !drop[i-2] && !drop[i-3]
                && !drop[i-4] && !drop[i-5] && !drop[i-6] && !drop[i-7]
                && !drop[i-8] && !drop[i-9]
                && !strcmp(lines[i],   "\tld\t(hl),d\n")
                && !strcmp(lines[i-1], "\tinc\thl\n")
                && !strcmp(lines[i-2], "\tld\t(hl),e\n")
                && !strcmp(lines[i-3], "\tld\thl,bc\n")
                && !strcmp(lines[i-4], "\tex\tde,hl\n")
                && !strcmp(lines[i-5], "\tinc\thl\n")
                && !strcmp(lines[i-6], "\tld\tl,a\n")
                && !strcmp(lines[i-7], "\tld\th,(hl)\n")
                && !strcmp(lines[i-8], "\tld\ta,(hl+)\n")
                && !strcmp(lines[i-9], "\tld\tbc,hl\n")) {
                static const char *repl[8] = {
                    "\tld\te,(hl)\n", "\tinc\thl\n", "\tld\td,(hl)\n",
                    "\tdec\thl\n",    "\tinc\tde\n", "\tld\t(hl),e\n",
                    "\tinc\thl\n",    "\tld\t(hl),d\n",
                };
                char *nl[8];
                int ok = 1;
                for (int k = 0; k < 8; k++) {
                    nl[k] = strdup(repl[k]);
                    if (!nl[k]) ok = 0;
                }
                if (ok) {
                    for (int k = 0; k < 8; k++) {
                        free(lines[i - 9 + k]); lines[i - 9 + k] = nl[k];
                    }
                    drop[i] = drop[i - 1] = 1;
                } else {
                    for (int k = 0; k < 8; k++) free(nl[k]);
                }
            }
            /* [inc-mem] `ld a,(hl); inc a; ld (hl),a` becomes `inc (hl)` —
               3 bytes and 18 cycles down to 1 and 11 — and the `(ix+d)` form
               goes from 7 bytes and 42 cycles to 3 and 23. One condition: A
               must be DEAD after, because the rewrite no longer leaves the new
               value there. Flags are NOT a condition — the two are the same
               8-bit INC and set the same bits, carry included (untouched).
               adr/0080. */
            char mem[64];
            const char *op = im_rmw_triple(lines, i, drop, mem, sizeof mem);
            unsigned char *seen = op ? calloc((size_t)(n > 0 ? n : 1), 1) : NULL;
            int a_dead = seen && !im_a_live_walk(lines, n, i + 1, seen, 0);
            free(seen);
            if (op && a_dead) {
                char buf[80];
                snprintf(buf, sizeof buf, "\t%s\t%s\n", op, mem);
                char *nl = strdup(buf);
                if (nl) {
                    free(lines[i]); lines[i] = nl;
                    drop[i - 1] = drop[i - 2] = 1;
                }
            }
            /* [de-widen] `ld e,S; ld d,0; ld hl,de` is the widen done in the wrong register (load_to_de stages the
   byte, then gen_add's `add hl,bc` arm wants it in HL): `ld l,S; ld h,0` is 2 B and 8 c cheaper. Needs
   D and E dead after (the rewrite stops defining DE); no flag condition. S may be H or L, `(hl)` or
   `(ix+d)`; it is an ALLOWLIST (dw_operand_ok), since `ld e,ixh` has no `ld l,ixh`. adr/0085. */
            if (!d_live && !e_live
                && i >= 2 && !drop[i] && !drop[i - 1] && !drop[i - 2]
                && !strcmp(lines[i], "\tld\thl,de\n")
                && !strcmp(lines[i - 1], "\tld\td,0\n")
                && !strncmp(lines[i - 2], "\tld\te,", 6)
                && dw_operand_ok(lines[i - 2] + 6)) {
                char buf[80];
                const char *src = lines[i - 2] + 6;
                if (strlen(src) < sizeof buf - 8) {
                    int same = !strcmp(src, "l\n");   /* `ld l,l` is a no-op */
                    if (same) snprintf(buf, sizeof buf, "\tld\th,0\n");
                    else      snprintf(buf, sizeof buf, "\tld\tl,%s", src);
                    char *a = strdup(buf), *b = strdup("\tld\th,0\n");
                    if (a && b) {
                        free(lines[i - 2]); lines[i - 2] = a;
                        free(lines[i - 1]); lines[i - 1] = b;
                        drop[i] = 1;
                        if (same) drop[i - 1] = 1;
                        /* The copy is gone, so its read of DE must not be
                           folded into the liveness above it — the two rewritten
                           lines carry their own effects when the walk reaches
                           them. */
                        continue;
                    }
                    free(a); free(b);
                }
            }
            /* A call to compiled C code neither reads the flags nor preserves
               them — the same fact about BC that [bc-call] rests on, and the
               same `_sym` discriminator, so an asm-linkage call stays a reader.
               Checked first: xora_line_reads_f calls every branch a reader. */
            if (xline_c_call(lines[i])) f_live = 0;
            else if (xline_l_call(lines[i]))   f_live = 0;
            /* [bc-flow] An UNCONDITIONAL branch to a label in this function
               reads no flags — take the target's. A conditional one reads F by
               definition and stays a reader. */
            else if (bcflow && !strchr(lines[i], ',')
                     && xline_branch_target(lines[i], bftgt, sizeof bftgt)) {
                int tf = 1;
                for (int k = 0; k < nlbl; k++)
                    if (!strcmp(lbl[k], bftgt)) { tf = lf[k]; break; }
                f_live = tf;
            }
            else if (xora_line_reads_f(lines[i]))   f_live = 1;
            else if (e.is_boundary)            f_live = 0;   /* bare ret: F dead */
            else if (e.writes & IR_R_F)        f_live = 0;
            int rb = e.b_read, rc = e.c_read, wb = e.b_write, wc = e.c_write;
            int park = e.park, boundary = e.is_boundary, call = e.is_call;
            /* `ret` (boundary): BC is dead at exit (long result ABI is DE:HL),
               so a park before it is droppable. A branch/call (`call`): BC may
               be read by a successor — treat as LIVE so only a park overwritten
               by straight-line code before the next branch is dropped. */
            /* BC is dead at a return; DE is not (result ABI DE:HL) — e.d_read
               already says so, so route both through the same update below. */
            if (boundary) { b_live = c_live = 0; }
            /* [bc-call] A branch's successor may read BC; a call to a compiled
               C function cannot — see xline_c_call. Everything else (a jump, an
               asm-linkage call, a conditional call) stays conservative. */
            else if (call && xline_call_bc_kills(lines[i]))
                          { b_live = c_live = 0; }
            /* [bc-flow] A branch to a label in this function is not a black
               box: take the liveness the fixpoint computed for its target (plus
               the fall-through for a conditional, and B for djnz). */
            else if (call && bcflow
                     && xline_branch_target(lines[i], bftgt, sizeof bftgt)) {
                int tb = 1, tc = 1;
                for (int k = 0; k < nlbl; k++)
                    if (!strcmp(lbl[k], bftgt)) { tb = lb[k]; tc = lc[k]; break; }
                int cond = strchr(lines[i], ',') != NULL;
                int dj   = !strncmp(lines[i] + 1, "djnz", 4);
                b_live = (cond || dj) ? (tb | b_live) : tb;
                c_live = cond ? (tc | c_live) : tc;
                if (dj) b_live = 1;
            }
            /* `ret cc`: BC is dead on the taken edge (as at a bare ret), and the
               fall-through sees the state already computed from below. */
            else if (call && !strncmp(lines[i], "\tret\t", 5)
                     && !opt_disabled("ret-cc-bc")) { }
            else if (call){ b_live = c_live = 1; }
            else if (park) {
                if (!b_live && !c_live) drop[i] = 1;
                b_live = c_live = 0;               /* park defines BC */
            } else {
                b_live = rb ? 1 : (wb ? 0 : b_live);
                c_live = rc ? 1 : (wc ? 0 : c_live);
            }
            /* [de-flow] A branch to a label in this function is not a black
               box for DE either: take the liveness the fixpoint computed for its
               target, plus the fall-through for a conditional. A call and a
               `ret` are NOT covered -- both genuinely read DE (argument and
               result ABI), which is why this is branch-only. */
            if (deflow && !e.is_boundary
                && xline_branch_target(lines[i], bftgt, sizeof bftgt)) {
                int td = 1, te = 1;
                for (int k = 0; k < nlbl; k++)
                    if (!strcmp(lbl[k], bftgt)) { td = ldl[k]; te = lel[k]; break; }
                int cond = strchr(lines[i], ',') != NULL;
                d_live = cond ? (td | d_live) : td;
                e_live = cond ? (te | e_live) : te;
            } else {
                d_live = e.d_read ? 1 : (e.d_write ? 0 : d_live);
                e_live = e.e_read ? 1 : (e.e_write ? 0 : e_live);
            }
        }
        for (int k = 0; k < nlbl; k++) free(lbl[k]);
        free(lbl); free(lb); free(lc); free(lf); free(ldl); free(lel);
        fold_sp_addr_ofs(lines, drop, n);
    }
    for (int i = 0; i < n; i++) {
        if (!drop || !drop[i]) fputs(lines[i], out);
        free(lines[i]);
    }
    free(lines); free(drop);
}

/* ---- branch-to-return: `jp [cc,]L_bb_N` where BB N's body is a bare `ret` -- */
/* A one-armed `if` renders as `jp z,L; <then>; L: ret` and nothing recovers it: pass 0 threads only
   `jp`-trampolines and copt cannot prove L dies. When the target is a BARE `ret` the branch IS the
   return: `jp cc,L` -> `ret cc`, `jp L` -> `ret` (3 B -> 1 B, no tick cost); pass 2 then drops the
   label. No frameless gate is needed (a framed return starts `ld sp,ix`, an interrupt one with the
   pops, `__critical` with `ei`). Conditions are nz/z/nc/c only: gbz80 has no P/V flag and Rabbit
   reassigned those opcodes. */
static int is_bare_ret_line(const char *l)
{
    return !strcmp(l, "\tret\n") || !strcmp(l, "\tret\r\n") || !strcmp(l, "\tret");
}

/* `\tjp\t[cc,]L_f<i>_bb_<n>\n` -> condition ("" when unconditional) + BB number.
   The operand must be the whole rest of the line, so the rewrite can replace it
   outright. */
static int retthread_parts(const char *l, char *cc, size_t ccsz, int *bb)
{
    if (strncmp(l, "\tjp\t", 4) != 0) return 0;
    const char *p = l + 4;
    cc[0] = '\0';
    const char *comma = strchr(p, ',');
    if (comma) {
        size_t n = (size_t)(comma - p);
        if (n == 0 || n >= ccsz) return 0;
        memcpy(cc, p, n); cc[n] = '\0';
        if (strcmp(cc, "nz") && strcmp(cc, "z") && strcmp(cc, "nc") && strcmp(cc, "c"))
            return 0;                            /* po/pe/p/m: no portable ret */
        p = comma + 1;
    }
    if (strncmp(p, "L_f", 3) != 0) return 0;
    const char *u = strstr(p, "_bb_");
    if (!u || u[4] < '0' || u[4] > '9') return 0;
    int n = 0; const char *q = u + 4;
    while (*q >= '0' && *q <= '9') n = n * 10 + (*q++ - '0');
    while (*q == '\r') q++;
    if (*q != '\n' && *q != '\0') return 0;      /* trailing junk/comment */
    *bb = n;
    return 1;
}

/* ---- tail merging (cross-jumping) --------------------------------------- */
/* Minimum BYTES one merge must save. The `jp` costs ~10 T per execution and
   saves its bytes once, so this floor is a floor on the bytes-per-cycle rate. */
static int tm_mingain = -1;
static int tail_merge_min_gain(void)
{
    if (tm_mingain < 0) {
        const char *e = getenv("IR_TM_MINGAIN");
        tm_mingain = (e && e[0]) ? atoi(e) : 1;
        if (tm_mingain < 1) tm_mingain = 1;
    }
    return tm_mingain;
}

/* An instruction line: indented, lowercase mnemonic, not a directive. */
static int tm_is_insn(const char *l)
{
    const char *s = l;
    while (*s == '\t' || *s == ' ') s++;
    if (s == l) return 0;                        /* column 0: label / defc */
    if (*s < 'a' || *s > 'z') return 0;
    if (!strncmp(s, "def", 3)) return 0;
    return 1;
}

/* A run may not span this line: control can arrive at a label, and data
   directives are not code. C_LINE, blanks and comments are transparent. */
static int tm_is_barrier(const char *l)
{
    if (l[0] == '\n' || l[0] == '\r' || l[0] == ';' || l[0] == '\0') return 0;
    if (l[0] != '\t' && l[0] != ' ') return 1;   /* column 0 => label or defc */
    const char *s = l;
    while (*s == '\t' || *s == ' ') s++;
    if (!strncmp(s, "C_LINE", 6)) return 0;
    if (*s >= 'a' && *s <= 'z' && strncmp(s, "def", 3)) return 0;  /* instruction */
    return 1;                                    /* defb/defw/SECTION/... */
}

/* `ret`, `jp X`, `jr X`, `jp (hl)` — but not `ret cc`, `jp cc,X` or `djnz`.
   Spelled out, not pattern-matched: getting it wrong is a silent miscompile. */
static int tm_is_uncond_term(const char *l)
{
    const char *s = l;
    while (*s == '\t' || *s == ' ') s++;
    if (!strncmp(s, "ret", 3)) {
        const char *p = s + 3;
        while (*p == '\t' || *p == ' ') p++;
        return (*p == '\n' || *p == '\r' || *p == '\0' || *p == ';');
    }
    if (strncmp(s, "jp", 2) && strncmp(s, "jr", 2)) return 0;
    const char *p = s + 2;
    if (*p != '\t' && *p != ' ') return 0;        /* `jrxx`, not `jr` */
    while (*p == '\t' || *p == ' ') p++;
    /* a condition code is exactly the text before a comma */
    const char *c = strchr(p, ',');
    if (c) {
        size_t n = (size_t)(c - p);
        if (n <= 2) return 0;                     /* z/nz/c/nc/p/m/pe/po */
    }
    return 1;
}

/* LOWER bound on a line's encoded size, min over the supported CPUs — the
   opposite of relax_line_size. Under-charging costs merges, never bytes. */
static int tm_line_size_lo(const char *l)
{
    const char *s = l;
    while (*s == '\t' || *s == ' ') s++;
    const char *e = s;
    while (*e && *e != '\t' && *e != ' ' && *e != '\n') e++;
    size_t n = (size_t)(e - s);
    const char *arg = e;
    while (*arg == '\t' || *arg == ' ') arg++;
    #define MNL(x) (n == strlen(x) && !strncmp(s, x, n))
    if (MNL("jp") || MNL("call")) return 3;
    if (MNL("jr") || MNL("djnz")) return 2;
    if (MNL("bit") || MNL("set") || MNL("res") || MNL("sla") || MNL("sra")
        || MNL("srl") || MNL("rl") || MNL("rr") || MNL("rlc") || MNL("rrc")
        || MNL("neg") || MNL("ldi") || MNL("ldir") || MNL("ldd") || MNL("lddr")
        || MNL("exx") || MNL("swap") || MNL("in") || MNL("out"))
        return 2;
    if (MNL("ld")) {
        /* `ld r,r'` is 1; anything with an immediate, a memory operand or an
           index register is at least 2. */
        if (strchr(arg, '(') || strchr(arg, '+')) return 2;
        const char *c = strchr(arg, ',');
        if (c && ((c[1] >= 'a' && c[1] <= 'l') || c[1] == 'h')) return 1;
        return 2;
    }
    #undef MNL
    return 1;                                    /* the safe floor */
}

/* Does anything between adjacent instructions `a` and `b` block a run? */
static int tm_blocked_between(char **lines, long a, long b)
{
    for (long i = a + 1; i < b; i++)
        if (tm_is_barrier(lines[i])) return 1;
    return 0;
}

#define TM_MAXD 64

/* The label already defined immediately above line `li`, if any. Tail merging
   should REUSE it rather than mint a second name for the same address: two
   labels on one address is a hazard for every later pass (block layout has to
   move them as a set), and threading/label-elision ran long before us so they
   cannot clean it up. */
static const char *tm_label_above(char **lines, long li, char *buf, size_t bufsz)
{
    for (long j = li - 1; j >= 0; j--) {
        const char *l = lines[j];
        if (!l[0] || l[0] == '\n' || l[0] == '\r' || l[0] == ';') continue;
        if (l[0] == '\t' || l[0] == ' ') return NULL;    /* an instruction */
        const char *e = l;
        while ((*e >= 'A' && *e <= 'Z') || (*e >= 'a' && *e <= 'z')
               || (*e >= '0' && *e <= '9') || *e == '_' || *e == '.' || *e == '$')
            e++;
        if (e == l || *e != ':') return NULL;
        const char *t = e + 1;
        while (*t == '\r') t++;
        if (*t != '\n' && *t != '\0') return NULL;
        size_t n = (size_t)(e - l);
        if (n == 0 || n >= bufsz) return NULL;
        memcpy(buf, l, n); buf[n] = '\0';
        return buf;
    }
    return NULL;
}

/* Is every ordinal of the run [k-d+1, k] still unclaimed? */
static int tm_range_free(const int *used, long k, int d)
{
    for (long q = k - d + 1; q <= k; q++)
        if (q < 0 || used[q]) return 0;
    return 1;
}

/* A line that is a code label: column 0, `name:` and nothing else. */
static int tm_label_name(const char *l, char *buf, size_t bufsz)
{
    if (!l[0] || l[0] == '\t' || l[0] == ' ' || l[0] == ';' || l[0] == '\n'
        || l[0] == '.') return 0;
    const char *e = l;
    while ((*e >= 'A' && *e <= 'Z') || (*e >= 'a' && *e <= 'z')
           || (*e >= '0' && *e <= '9') || *e == '_' || *e == '$')
        e++;
    if (e == l || *e != ':') return 0;
    const char *t = e + 1;
    while (*t == '\r') t++;
    if (*t != '\n' && *t != '\0') return 0;
    size_t n = (size_t)(e - l);
    if (n >= bufsz) return 0;
    memcpy(buf, l, n); buf[n] = '\0';
    return 1;
}

/* Index of the instruction `back` instructions before line `i` (0 = i itself),
   skipping blanks, comments and C_LINE; -1 if a label, directive or the start
   of the function comes first. */
static long tm_insn_back(char **lines, long i, int back)
{
    long j = i;
    for (;;) {
        if (j < 0) return -1;
        if (tm_is_insn(lines[j])) {
            if (back-- == 0) return j;
        } else if (tm_is_barrier(lines[j])) {
            return -1;
        }
        j--;
    }
}

/* Do the `want` instructions ending at line a match those ending at line b? */
static int tm_tails_equal(char **lines, long a, long b, int want)
{
    for (int k = 0; k < want; k++) {
        long x = tm_insn_back(lines, a, k), y = tm_insn_back(lines, b, k);
        if (x < 0 || y < 0 || strcmp(lines[x], lines[y])) return 0;
    }
    return 1;
}

/* [tm-fallthrough] A run that FALLS INTO a label does not end at a terminator, so it cannot merge with an
   identical run ending `jp label`. When such a partner exists (another `jp label` preceded by the same
   `min` instructions) make the fall-through explicit so the two compare equal; the jump is dropped at
   emit if it stays directly above its label. Deliberately narrow: a broad version merged many small tails
   and pushed conditional branches out of `jr` range. IR_TM_FT_MIN sets the shared-instruction
   threshold (default 10). */
static char *tm_make_fallthrough_explicit(char ***plines, int *pn)
{
    if (opt_disabled("tm-fallthrough") || opt_disabled("jp-next")) return NULL;
    int min = 10;
    const char *e = getenv("IR_TM_FT_MIN");
    if (e && e[0]) min = atoi(e);
    if (min < 2) min = 2;
    char **lines = *plines;
    int n = *pn, extra = 0;
    char lab[200];
    int *ins = calloc((size_t)(n > 0 ? n : 1), sizeof *ins);
    if (!ins) return NULL;
    int prev_insn = -1;                           /* index of the last code line */
    for (int i = 0; i < n; i++) {
        if (tm_label_name(lines[i], lab, sizeof lab)) {
            if (prev_insn >= 0 && !tm_is_uncond_term(lines[prev_insn])) {
                /* look for another run that ends `jp lab` with the same tail */
                for (int q = 0; q < n; q++) {
                    const char *t = lines[q];
                    if (q == prev_insn || (*t != '\t' && *t != ' ')) continue;
                    while (*t == '\t' || *t == ' ') t++;
                    if (strncmp(t, "jp", 2) || (t[2] != '\t' && t[2] != ' ')) continue;
                    t += 2;
                    while (*t == '\t' || *t == ' ') t++;
                    size_t m = strlen(lab);
                    if (strncmp(t, lab, m) || (t[m] != '\n' && t[m] != '\r' && t[m] != '\0'))
                        continue;
                    long qb = tm_insn_back(lines, q, 1);   /* instruction before the jp */
                    if (qb < 0) continue;
                    if (tm_tails_equal(lines, prev_insn, qb, min)) {
                        ins[prev_insn] = 1;
                        extra++;
                        break;
                    }
                }
            }
            prev_insn = -1;
        } else if (tm_is_insn(lines[i])) {
            prev_insn = i;
        } else if (tm_is_barrier(lines[i])) {
            prev_insn = -1;
        }
    }
    if (!extra) { free(ins); return NULL; }
    char **nl = malloc((size_t)(n + extra) * sizeof *nl);
    char *flag = calloc((size_t)(n + extra), 1);
    if (!nl || !flag) { free(nl); free(flag); free(ins); return NULL; }
    int k = 0;
    for (int i = 0; i < n; i++) {
        nl[k++] = lines[i];
        if (!ins[i]) continue;
        int j = i + 1;
        while (j < n && !tm_label_name(lines[j], lab, sizeof lab)) j++;
        char *jl = malloc(strlen(lab) + 8);
        if (!jl) continue;
        sprintf(jl, "\tjp\t%s\n", lab);
        flag[k] = 1;
        nl[k++] = jl;
    }
    free(ins);
    free(lines);
    *plines = nl;
    *pn = k;
    return flag;
}

/* Is line i, a `jp L`, followed (past blanks, comments and C_LINE) by `L:`? */
static int tm_jp_above_label(char **lines, long n, long i)
{
    char tgt[200], lab[200];
    const char *p = lines[i];
    while (*p == '\t' || *p == ' ') p++;
    if (strncmp(p, "jp", 2)) return 0;
    p += 2;
    while (*p == '\t' || *p == ' ') p++;
    size_t m = 0;
    while (p[m] && p[m] != '\n' && p[m] != '\r' && p[m] != ' ' && p[m] != '\t'
           && m + 1 < sizeof tgt) { tgt[m] = p[m]; m++; }
    tgt[m] = '\0';
    for (long j = i + 1; j < n; j++) {
        const char *l = lines[j];
        if (!l[0] || l[0] == '\n' || l[0] == '\r' || l[0] == ';') continue;
        if (tm_label_name(l, lab, sizeof lab)) return !strcmp(lab, tgt);
        if (tm_is_barrier(l)) return 0;
    }
    return 0;
}

/* Tail merging: an identical run of instructions ending at an UNCONDITIONAL terminator is kept once and
   every other copy becomes a `jp` to it. Two rules, both of which miscompile if broken: the terminator
   must be UNCONDITIONAL (replacing a conditional tail redirects its fall-through too), and per-function
   only (`#pragma codeseg` and NONBANKED put two functions of a module in different BANKS, where a
   cross-function `jp` breaks). Runs after the peepholes and before relaxation. A byte-for-cycle trade:
   the bytes are saved once, the ~10 T of the `jp` is paid per execution.
   Regression: test/suites/long_ir/tailmerge.c. */
static void filter_tail_merge(FILE *out, FILE *src, const Func *f)
{
    (void)f;
    char buf[1024];
    char **lines;
    int n_lines;
    rewind(src);
    if (!slurp_lower_lines(src, &lines, &n_lines)) goto verbatim;
    char *tm_inserted = tm_make_fallthrough_explicit(&lines, &n_lines);
    long n = n_lines;
    long *code = malloc((size_t)(n > 0 ? n : 1) * sizeof *code);
    if (!code) { for (long i = 0; i < n; i++) free(lines[i]);
                 free(lines); lines = NULL; goto verbatim; }
    long nc = 0;
    for (long i = 0; i < n; i++)
        if (tm_is_insn(lines[i])) code[nc++] = i;

    /* maxd[k]: how many instructions ending at code ordinal k a run may cover. */
    int *maxd = calloc((size_t)(nc > 0 ? nc : 1), sizeof *maxd);
    int *used = calloc((size_t)(nc > 0 ? nc : 1), sizeof *used);
    long *jmp = malloc((size_t)(nc > 0 ? nc : 1) * sizeof *jmp);   /* run start -> label */
    long *jend= malloc((size_t)(nc > 0 ? nc : 1) * sizeof *jend);  /* run start -> last */
    int  *lab = calloc((size_t)(nc > 0 ? nc : 1), sizeof *lab);    /* label id at ordinal */
    if (!maxd || !used || !jmp || !jend || !lab) {
        free(maxd); free(used); free(jmp); free(jend); free(lab); free(code);
        for (long i = 0; i < n; i++) free(lines[i]);
        free(lines); lines = NULL; goto verbatim;
    }
    for (long k = 0; k < nc; k++) { jmp[k] = -1; jend[k] = -1; lab[k] = 0; }
    /* An `ASMPC+n` skip jumps over the next one or two instructions by byte
       count. A run that starts inside that span would replace the skipped
       bytes with a `jp`, and the skip would land inside it. */
    char *inskip = calloc((size_t)(nc > 0 ? nc : 1), 1);
    if (!inskip) {
        free(maxd); free(used); free(jmp); free(jend); free(lab); free(code);
        for (long i = 0; i < n; i++) free(lines[i]);
        free(lines); lines = NULL; goto verbatim;
    }
    for (long k = 0; k < nc; k++)
        if (strstr(lines[code[k]], "ASMPC+"))
            for (long q = k + 1; q <= k + 2 && q < nc; q++) inskip[q] = 1;
    for (long k = 0; k < nc; k++) {
        if (!tm_is_uncond_term(lines[code[k]])) { maxd[k] = 0; continue; }
        int d = 1;
        while (k - d >= 0 && d < TM_MAXD
               && !tm_blocked_between(lines, code[k - d], code[k - d + 1]))
            d++;
        maxd[k] = d;
    }

    /* Deepest first, so every tail merges at the longest suffix it shares. */
    /* A run's WHOLE range must be free, not just its terminator: an earlier,
       deeper merge can have consumed ordinals in the middle of this one, and
       two overlapping deletions would drop a label or a jump. */
    #define TM_RANGE_FREE(k, d) tm_range_free(used, (k), (d))
    int nlab = 0;
    for (int d = TM_MAXD; d >= 1; d--) {
        for (long i = 0; i < nc; i++) {
            if (maxd[i] < d || !TM_RANGE_FREE(i, d) || inskip[i - d + 1]) continue;
            /* price the run once; a lower bound, so a merge only happens when
               it certainly pays */
            int bytes = 0;
            for (int j = 0; j < d; j++) bytes += tm_line_size_lo(lines[code[i - j]]);
            if (bytes - 3 < tail_merge_min_gain()) continue;
            long grp[64]; int ng = 0;
            long last_end = i;                   /* keep runs disjoint */
            for (long j = i + 1; j < nc && ng < 64; j++) {
                if (maxd[j] < d || !TM_RANGE_FREE(j, d) || inskip[j - d + 1]) continue;
                int eq = 1;
                for (int q = 0; q < d; q++)
                    if (strcmp(lines[code[i - q]], lines[code[j - q]])) { eq = 0; break; }
                if (!eq) continue;
                if (j - d + 1 <= last_end) continue;   /* overlaps a kept run */
                grp[ng++] = j; last_end = j;
            }
            if (!ng) continue;
            nlab++;
            lab[i - d + 1] = nlab;               /* survivor keeps the code */
            for (long q = i - d + 1; q <= i; q++) used[q] = 1;
            for (int g = 0; g < ng; g++) {
                long j = grp[g];
                jmp[j - d + 1] = nlab;
                jend[j - d + 1] = j;
                for (long q = j - d + 1; q <= j; q++) used[q] = 1;
            }
        }
    }

    free(inskip);

    /* Emit. A merged run's lines are dropped and replaced by one `jp`; the only
       non-instruction lines inside a run are C_LINE markers, which go with it. */
    /* label id -> an existing name to reuse, or "" to mint one */
    char (*labnm)[64] = calloc((size_t)(nlab + 1), sizeof *labnm);
    if (labnm) {
        for (long k = 0; k < nc; k++) {
            if (!lab[k]) continue;
            char b[64];
            const char *ex = tm_label_above(lines, code[k], b, sizeof b);
            if (ex) snprintf(labnm[lab[k]], sizeof labnm[lab[k]], "%s", ex);
        }
    }
    long *runend = malloc((size_t)(n > 0 ? n : 1) * sizeof *runend);
    int  *isstart = calloc((size_t)(n > 0 ? n : 1), sizeof *isstart);
    int  *labat = calloc((size_t)(n > 0 ? n : 1), sizeof *labat);
    if (runend && isstart && labat) {
        for (long k = 0; k < nc; k++) {
            if (lab[k]) labat[code[k]] = lab[k];
            if (jmp[k] >= 0) {
                isstart[code[k]] = jmp[k];
                runend[code[k]] = code[jend[k]];
            }
        }
        long skip_to = -1;
        for (long i = 0; i < n; i++) {
            if (i <= skip_to) continue;
            if (labat[i] && !(labnm && labnm[labat[i]][0]))
                fprintf(out, "L_f%d_tm_%d:\n", L.func_emit_idx, labat[i]);
            if (isstart[i]) {
                if (labnm && labnm[isstart[i]][0])
                    fprintf(out, "\tjp\t%s\n", labnm[isstart[i]]);
                else
                    fprintf(out, "\tjp\tL_f%d_tm_%d\n",
                            L.func_emit_idx, isstart[i]);
                skip_to = runend[i];
                continue;
            }
            if (tm_inserted && tm_inserted[i] && tm_jp_above_label(lines, n, i))
                continue;                  /* the explicit fall-through was not needed */
            fputs(lines[i], out);
        }
    } else {
        for (long i = 0; i < n; i++) {
            if (tm_inserted && tm_inserted[i] && tm_jp_above_label(lines, n, i))
                continue;
            fputs(lines[i], out);
        }
    }
    free(tm_inserted);
    #undef TM_RANGE_FREE
    free(runend); free(isstart); free(labat); free(labnm);
    free(maxd); free(used); free(jmp); free(jend); free(lab); free(code);
    for (long i = 0; i < n; i++) free(lines[i]);
    free(lines);
    return;
verbatim:
    rewind(src);
    while (fgets(buf, sizeof buf, src)) fputs(buf, out);
}

/* ---- block layout: delete a jump by moving its target under it ----------- */
/* A label DEFINITION line, `name:` or bare `name` at column 0. Returns the name
   length, or 0. */
static size_t bl_label_name(const char *l, const char **np)
{
    if (l[0] == '\t' || l[0] == ' ' || l[0] == ';' || l[0] == '\n'
        || l[0] == '\r' || l[0] == '\0')
        return 0;
    const char *s = l;
    if (*s == '.') s++;                       /* `.fn` function entry */
    if (!((*s >= 'A' && *s <= 'Z') || (*s >= 'a' && *s <= 'z') || *s == '_'))
        return 0;
    const char *e = s;
    while ((*e >= 'A' && *e <= 'Z') || (*e >= 'a' && *e <= 'z')
           || (*e >= '0' && *e <= '9') || *e == '_' || *e == '.' || *e == '$')
        e++;
    const char *t = e;
    if (*t == ':') t++;
    while (*t == '\r') t++;
    if (*t != '\n' && *t != '\0') return 0;   /* `defc X = Y`, data, etc. */
    *np = s;
    return (size_t)(e - s);
}

/* `\tjp\tTARGET\n` / `\tjr\tTARGET\n`, unconditional only. */
static int bl_uncond_jump(const char *l, const char **tp, size_t *tn)
{
    if (strncmp(l, "\tjp\t", 4) && strncmp(l, "\tjr\t", 4)) return 0;
    const char *p = l + 4;
    if (strchr(p, ',')) return 0;                    /* conditional */
    const char *e = p;
    while ((*e >= 'A' && *e <= 'Z') || (*e >= 'a' && *e <= 'z')
           || (*e >= '0' && *e <= '9') || *e == '_' || *e == '.' || *e == '$')
        e++;
    const char *t = e;
    while (*t == '\r') t++;
    if (*t != '\n' && *t != '\0') return 0;          /* `jp (hl)`, expressions */
    if (e == p) return 0;
    *tp = p; *tn = (size_t)(e - p);
    return 1;
}

static int bl_is_uncond_term(const char *l)
{
    return tm_is_uncond_term(l);
}

/* ---- loop rotation: move the test of a top-tested loop to the bottom ------ */
/* blank, comment and C_LINE lines carry no code */
static int lr_skip(const char *l)
{
    return l[0] == '\n' || l[0] == '\r' || l[0] == ';' || l[0] == '\0'
        || (!tm_is_insn(l) && !tm_is_barrier(l));
}

static const char *lr_invert(const char *cc, size_t n)
{
    static const char *const pair[][2] = { {"z", "nz"}, {"c", "nc"},
                                           {"m", "p"},  {"pe", "po"} };
    for (size_t k = 0; k < sizeof pair / sizeof pair[0]; k++) {
        if (strlen(pair[k][0]) == n && !strncmp(cc, pair[k][0], n)) return pair[k][1];
        if (strlen(pair[k][1]) == n && !strncmp(cc, pair[k][1], n)) return pair[k][0];
    }
    return NULL;
}

/* `\tjp\tCC,NAME\n` -> cc and name, or 0 */
static int lr_cond_jp(const char *l, const char **ccp, size_t *ccn,
                      const char **tp, size_t *tn)
{
    if (strncmp(l, "\tjp\t", 4)) return 0;
    const char *c = strchr(l + 4, ',');
    if (!c) return 0;
    const char *e = c + 1;
    while ((*e >= 'A' && *e <= 'Z') || (*e >= 'a' && *e <= 'z')
           || (*e >= '0' && *e <= '9') || *e == '_' || *e == '.' || *e == '$')
        e++;
    const char *t = e;
    while (*t == '\r') t++;
    if (e == c + 1 || (*t != '\n' && *t != '\0')) return 0;
    *ccp = l + 4; *ccn = (size_t)(c - (l + 4));
    *tp = c + 1; *tn = (size_t)(e - (c + 1));
    return 1;
}

static int lr_run_has(char **L, long n, long s, const char *nm, size_t nl)
{
    for (long q = s; q < n; q++) {
        if (L[q][0] == '\n' || L[q][0] == '\r') continue;
        const char *np; size_t l2 = bl_label_name(L[q], &np);
        if (!l2) break;
        if (l2 == nl && !strncmp(np, nm, nl)) return 1;
    }
    return 0;
}

static int lr_try_one(char ***Lp, long *np_)
{
    char **L = *Lp; long n = *np_;
    for (long h = 0; h < n; h++) {
        const char *hn; size_t hl = bl_label_name(L[h], &hn);
        if (!hl || L[h][0] == '.') continue;
        if (h > 0) {                                 /* first label of its run */
            long p = h - 1;
            while (p >= 0 && (L[p][0] == '\n' || L[p][0] == '\r')) p--;
            const char *q;
            if (p >= 0 && bl_label_name(L[p], &q)) continue;
        }
        long he = h;                                  /* last label of the run */
        for (long q = h + 1; q < n; q++) {
            const char *z;
            if (L[q][0] == '\n' || L[q][0] == '\r') continue;
            if (!bl_label_name(L[q], &z)) break;
            if (L[q][0] == '.') { he = -1; break; }
            he = q;
        }
        if (he < 0) continue;
        /* the test: straight-line code up to one conditional jp */
        long c = -1; const char *cc = NULL, *xn = NULL; size_t ccn = 0, xl = 0;
        for (long q = he + 1; q < n && q < he + 40; q++) {
            if (L[q][0] == '\n' || L[q][0] == '\r' || L[q][0] == ';') continue;
            if (tm_is_barrier(L[q])) break;
            if (!tm_is_insn(L[q])) continue;
            if (lr_cond_jp(L[q], &cc, &ccn, &xn, &xl)) { c = q; break; }
            const char *s = L[q] + 1;
            if (!strncmp(s, "jp", 2) || !strncmp(s, "jr", 2) || !strncmp(s, "djnz", 4)
                || !strncmp(s, "ret", 3) || !strncmp(s, "rst", 3) || !strncmp(s, "halt", 4))
                break;
        }
        if (c < 0) continue;
        const char *inv = lr_invert(cc, ccn);
        if (!inv) continue;
        /* the body ends in `jp H` with the exit label right behind it */
        long b = -1;
        for (long q = c + 1; q < n; q++) {
            const char *z;
            if (tm_is_barrier(L[q]) && !bl_label_name(L[q], &z)) break;
            const char *tp; size_t tn;
            if (!bl_uncond_jump(L[q], &tp, &tn) || strncmp(L[q], "\tjp\t", 4)) continue;
            if (!lr_run_has(L, n, h, tp, tn) || tp[tn] == ',') continue;
            long s = q + 1;
            while (s < n && lr_skip(L[s])) s++;
            if (s < n && lr_run_has(L, n, s, xn, xl)) { b = q; break; }
        }
        if (b < 0) continue;
        /* A conditional branch back to H is already a bottom test, and often a
           short one: moving H to the far end of the body would stretch it. */
        int cond_back = 0;
        for (long q = c + 1; q < b && !cond_back; q++) {
            if (!tm_is_insn(L[q])) continue;
            if (strncmp(L[q], "\tjp\t", 4) && strncmp(L[q], "\tjr\t", 4)
                && strncmp(L[q], "\tdjnz\t", 6)) continue;
            const char *cm = strrchr(L[q], ',');
            const char *tn_ = cm ? cm + 1 : strrchr(L[q], '\t') + 1;
            if (!cm && strncmp(L[q], "\tdjnz\t", 6)) continue;   /* unconditional */
            size_t tl_ = strcspn(tn_, "\r\n; ");
            if (lr_run_has(L, n, h, tn_, tl_)) cond_back = 1;
        }
        if (cond_back) continue;
        /* nothing falls into the exit label from before a `jp` we keep, and a
           fresh body label must be unused */
        char bname[160];
        if (hl + 4 >= sizeof bname) continue;
        memcpy(bname, hn, hl); memcpy(bname + hl, "_rb", 4);
        int clash = 0;
        for (long q = 0; q < n && !clash; q++)
            if (strstr(L[q], bname)) clash = 1;
        if (clash) continue;
        /* does anything fall into H? */
        int falls = 1;
        for (long q = h - 1; q >= 0; q--) {
            if (L[q][0] == '\n' || L[q][0] == '\r' || L[q][0] == ';') continue;
            if (tm_is_insn(L[q])) { falls = !bl_uncond_jump(L[q], &(const char *){0}, &(size_t){0})
                                            && !tm_is_uncond_term(L[q]); break; }
            if (tm_is_barrier(L[q])) { const char *z; if (bl_label_name(L[q], &z)) continue; }
            break;
        }
        char **N = malloc((size_t)(n + 4) * sizeof *N);
        if (!N) return 0;
        long m = 0; int ok = 1;
        #define LR_PUT(s) do { char *d_ = (s); if (!d_) ok = 0; else N[m++] = d_; } while (0)
        for (long q = 0; q < h; q++) LR_PUT(strdup(L[q]));
        if (falls) {
            char t[200]; snprintf(t, sizeof t, "\tjp\t%.*s\n", (int)hl, hn);
            LR_PUT(strdup(t));
        }
        { char t[200]; snprintf(t, sizeof t, "%s:\n", bname); LR_PUT(strdup(t)); }
        for (long q = c + 1; q < b; q++) LR_PUT(strdup(L[q]));
        for (long q = h; q < c; q++) LR_PUT(strdup(L[q]));
        { char t[300]; snprintf(t, sizeof t, "\tjp\t%s,%s\n", inv, bname); LR_PUT(strdup(t)); }
        for (long q = b + 1; q < n; q++) LR_PUT(strdup(L[q]));
        #undef LR_PUT
        if (!ok) { for (long q = 0; q < m; q++) free(N[q]); free(N); return 0; }
        for (long q = 0; q < n; q++) free(L[q]);
        free(L);
        *Lp = N; *np_ = m;
        return 1;
    }
    return 0;
}

/* Loop rotation: `H: test; jp cc,X; body; jp H; X:` runs one `jp` per trip. Lay it out as
   `jp H; B: body; H: test; jp !cc,B; X:` instead: the same jumps, entered at the test, with the back
   edge being the test's own branch. Nothing is copied, so the size is unchanged (the entry jump
   replaces the back jump and is dropped when nothing falls into H). `continue` still lands on H. */
static void filter_loop_rotate(FILE *out, FILE *src)
{
    char **L; int n_lines;
    rewind(src);
    if (!slurp_lower_lines(src, &L, &n_lines)) {
        rewind(src);
        char buf[1024];
        while (fgets(buf, sizeof buf, src)) fputs(buf, out);
        return;
    }
    long n = n_lines;
    for (int pass = 0; pass < 256; pass++) {
        if (!lr_try_one(&L, &n)) break;
    }
    for (long i = 0; i < n; i++) { fputs(L[i], out); free(L[i]); }
    free(L);
}

static int rearb_line_bytes(const char *l);
/* Block layout: blocks are lowered in IR order, so a block whose only entry is one `jp` still sits where it
   was numbered and the jump is pure overhead. Move that block's TRACE (itself plus what it falls into, up
   to the first unconditional terminator) under the jump. Each condition is a way to miscompile: the
   target's labels have exactly ONE reference between them and nothing falls through into them; a trace head
   can carry SEVERAL labels (tail merging adds `L_f7_tm_1:` under `L_f7_bb_4:`), so references are summed
   over all of them and they all travel; the trace must END in an unconditional terminator. Runs after
   tail merging and before branch relaxation. */
static void filter_block_layout(FILE *out, FILE *src)
{
    char buf[1024];
    char **L;
    int n_lines;
    rewind(src);
    if (!slurp_lower_lines(src, &L, &n_lines)) goto verbatim;
    long n = n_lines;
    long *jmp_to = malloc((size_t)(n > 0 ? n : 1) * sizeof *jmp_to);
    long *jmp_end = malloc((size_t)(n > 0 ? n : 1) * sizeof *jmp_end);
    int  *claimed = calloc((size_t)(n > 0 ? n : 1), sizeof *claimed);
    if (!jmp_to || !jmp_end || !claimed) {
        free(jmp_to); free(jmp_end); free(claimed);
        for (long i = 0; i < n; i++) free(L[i]);
        free(L); L = NULL; goto verbatim;
    }
    for (long i = 0; i < n; i++) { jmp_to[i] = -1; jmp_end[i] = -1; }

    for (long i = 0; i < n; i++) {
        const char *tp; size_t tn;
        if (!bl_uncond_jump(L[i], &tp, &tn)) continue;
        /* find the target's definition */
        long li = -1;
        for (long j = 0; j < n; j++) {
            const char *np; size_t nl = bl_label_name(L[j], &np);
            if (nl == tn && !strncmp(np, tp, tn)) { li = j; break; }
        }
        if (li < 0) continue;
        /* walk back over the alias run so every label on this address moves */
        while (li > 0) {
            const char *np;
            if (L[li - 1][0] == '\n' || L[li - 1][0] == '\r') { li--; continue; }
            if (!bl_label_name(L[li - 1], &np)) break;
            if (L[li - 1][0] == '.') break;              /* function entry */
            li--;
        }
        /* one reference in total across the alias run, and it is our jump */
        long nref = 0;
        for (long j = li; j < n; j++) {
            const char *np0; size_t nl = bl_label_name(L[j], &np0);
            if (!nl) { if (L[j][0] == '\n' || L[j][0] == '\r') continue; break; }
            /* np0 points INTO the definition line and is not terminated there —
               copy it out before using it as a search string. */
            char nbuf[128];
            if (nl >= sizeof nbuf) { nref = 2; break; }
            memcpy(nbuf, np0, nl); nbuf[nl] = '\0';
            const char *np = nbuf;
            for (long k = 0; k < n; k++) {
                if (!tm_is_insn(L[k]) && strncmp(L[k], "defc", 4)) continue;
                const char *q = L[k];
                while ((q = strstr(q, np)) != NULL) {
                    char before = (q == L[k]) ? ' ' : q[-1];
                    char after  = q[nl];
                    int wordish = (before >= 'A' && before <= 'Z')
                               || (before >= 'a' && before <= 'z')
                               || (before >= '0' && before <= '9')
                               || before == '_' || before == '.';
                    int wafter  = (after >= 'A' && after <= 'Z')
                               || (after >= 'a' && after <= 'z')
                               || (after >= '0' && after <= '9')
                               || after == '_' || after == '.' || after == '$';
                    if (!wordish && !wafter) nref++;
                    q += nl;
                }
            }
        }
        if (nref != 1) continue;
        /* nothing may fall through into the trace head */
        int falls = 0;
        for (long j = li - 1; j >= 0; j--) {
            if (!L[j][0] || L[j][0] == '\n' || L[j][0] == '\r' || L[j][0] == ';')
                continue;
            if (tm_is_insn(L[j])) {
                falls = !bl_is_uncond_term(L[j]);
                break;
            }
            { const char *np; if (bl_label_name(L[j], &np)) continue; }
            falls = 1; break;                   /* directive / data */
        }
        if (falls) continue;
        /* the trace runs to the first UNCONDITIONAL terminator */
        long end = -1;
        for (long j = li; j < n; j++) {
            if (tm_is_barrier(L[j]) && !bl_label_name(L[j], &(const char *){0}))
                break;                          /* SECTION / data */
            if (!tm_is_insn(L[j])) continue;
            if (bl_is_uncond_term(L[j])) { end = j; break; }
        }
        if (end < 0) continue;
        if (i >= li && i <= end) continue;       /* the jump is inside its trace */
        int busy = claimed[i];
        for (long j = li; j <= end && !busy; j++) busy = claimed[j];
        if (busy) continue;
        jmp_to[i] = li; jmp_end[i] = end;
        claimed[i] = 1;
        for (long j = li; j <= end; j++) claimed[j] = 1;
    }

    /* A jump over a trace nothing falls into: `jp T; <trace>; T:`. Move the trace
       out of the way, behind the next unconditional terminator after T, and the
       jump lands on its own target. */
    long *hop_dst = malloc((size_t)(n > 0 ? n : 1) * sizeof *hop_dst);  /* by jump */
    long *hop_end = malloc((size_t)(n > 0 ? n : 1) * sizeof *hop_end);
    long *hop_at  = malloc((size_t)(n > 0 ? n : 1) * sizeof *hop_at);   /* by dest */
    long *hop_ato = malloc((size_t)(n > 0 ? n : 1) * sizeof *hop_ato);
    long *hop_pos = malloc((size_t)(n + 1) * sizeof *hop_pos);     /* byte offset of each line */
    if (hop_pos) {
        hop_pos[0] = 0;
        for (long i = 0; i < n; i++) {
            int b = rearb_line_bytes(L[i]);
            const char *jt; size_t jn;
            if (bl_uncond_jump(L[i], &jt, &jn) || (!strncmp(L[i], "\tjp\t", 4))) b = 3;
            hop_pos[i + 1] = hop_pos[i] + b;
        }
    }
    long hop_nlab = 0;
    long *hop_labln = malloc((size_t)(n > 0 ? n : 1) * sizeof *hop_labln);
    const char **hop_labnm = malloc((size_t)(n > 0 ? n : 1) * sizeof *hop_labnm);
    size_t *hop_lablen = malloc((size_t)(n > 0 ? n : 1) * sizeof *hop_lablen);
    if (hop_labln && hop_labnm && hop_lablen) {
        for (long i = 0; i < n; i++) {
            const char *nm; size_t nl = bl_label_name(L[i], &nm);
            if (nl) { hop_labln[hop_nlab] = i; hop_labnm[hop_nlab] = nm; hop_lablen[hop_nlab] = nl; hop_nlab++; }
        }
    }
    if (hop_dst && hop_end && hop_at && hop_ato) {
        for (long i = 0; i < n; i++) { hop_dst[i] = -1; hop_at[i] = -1; hop_end[i] = -1; hop_ato[i] = -1; }
        if (!opt_disabled("block-layout-hop"))
        for (long i = 0; i < n; i++) {
            const char *tp; size_t tn;
            if (claimed[i] || !bl_uncond_jump(L[i], &tp, &tn)) continue;
            long ts = i + 1;                                  /* trace head */
            while (ts < n && (L[ts][0] == '\n' || L[ts][0] == '\r')) ts++;
            const char *np;
            if (ts >= n || !bl_label_name(L[ts], &np)) continue;
            long te = -1, k = ts;                             /* trace end */
            for (; k < n; k++) {
                if (tm_is_barrier(L[k]) && !bl_label_name(L[k], &np)) break;
                if (!tm_is_insn(L[k])) continue;
                if (bl_is_uncond_term(L[k])) { te = k; break; }
            }
            if (te < 0) continue;
            long ls = te + 1;                                 /* the target's run */
            while (ls < n && (L[ls][0] == '\n' || L[ls][0] == '\r')) ls++;
            int hit = 0;
            for (long q = ls; q < n && bl_label_name(L[q], &np); q++) {
                size_t nl = bl_label_name(L[q], &np);
                if (nl == tn && !strncmp(np, tp, tn)) { hit = 1; break; }
            }
            if (!hit) continue;
            int busy = 0;
            for (long j = i; j <= te && !busy; j++) busy = claimed[j];
            if (busy) continue;
            /* destination: behind the first unconditional terminator at or after the target */
            long d = -1;
            for (long j = ls; j < n; j++) {
                if (tm_is_barrier(L[j]) && !bl_label_name(L[j], &np)) break;
                if (!tm_is_insn(L[j])) continue;
                if (bl_is_uncond_term(L[j])) { d = j; break; }
            }
            if (d < 0) continue;
            /* instructions straight after it carry no label: dead code, which the
               trace must stay behind so a later sweep still sees it follow a jump */
            while (d + 1 < n && tm_is_insn(L[d + 1]) && !bl_label_name(L[d + 1], &np)) d++;
            if (claimed[d] || hop_at[d] >= 0) continue;
            /* A short `jr` must stay short. Moving the trace changes the distance of
               every branch whose span crosses the old or the new place of the trace
               (and of the branches to the trace itself); one pushed out of jr reach
               is relaxed to a `jp cc`, which costs more on every iteration of a loop
               test than the jump removed saves. Estimate bytes before and after for
               every branch. */
            if (hop_pos && hop_nlab > 0) {
                long szT = hop_pos[te + 1] - hop_pos[ts];
                long szJ = hop_pos[i + 1] - hop_pos[i];
                long newTpos = hop_pos[d + 1] - szT - szJ;
                int far_ref = 0;
                #define HOP_NEWPOS(x) ((x) < i ? hop_pos[x] \
                    : ((x) >= ts && (x) <= te) ? newTpos + (hop_pos[x] - hop_pos[ts]) \
                    : ((x) <= d) ? hop_pos[x] - szT - szJ : hop_pos[x] - szJ)
                for (long r = 0; r < n && !far_ref; r++) {
                    if (r == i || !tm_is_insn(L[r])) continue;
                    if (strncmp(L[r], "\tjp\t", 4) && strncmp(L[r], "\tjr\t", 4)
                        && strncmp(L[r], "\tdjnz\t", 7)) continue;
                    const char *cp = strrchr(L[r], ',');
                    const char *op = cp ? cp + 1 : strchr(L[r] + 1, '\t');
                    if (!op) continue;
                    if (!cp) op++;
                    char tn[128]; size_t tl = 0;
                    while (op[tl] && op[tl] != '\n' && op[tl] != '\r' && op[tl] != ' '
                           && op[tl] != '\t' && op[tl] != ';' && tl + 1 < sizeof tn) { tn[tl] = op[tl]; tl++; }
                    tn[tl] = '\0';
                    long t = -1;
                    for (long k = 0; k < hop_nlab; k++)
                        if (hop_lablen[k] == tl && !strncmp(hop_labnm[k], tn, tl)) { t = hop_labln[k]; break; }
                    if (t < 0) continue;
                    long oldd = hop_pos[t] - hop_pos[r]; if (oldd < 0) oldd = -oldd;
                    long nr = HOP_NEWPOS(r), nt = HOP_NEWPOS(t);
                    long newd = nt - nr; if (newd < 0) newd = -newd;
                    if (oldd <= 64 && newd > 64) far_ref = 1;
                }
                #undef HOP_NEWPOS
                if (far_ref) continue;
            }
            hop_dst[i] = d; hop_end[i] = te;
            hop_at[d] = ts; hop_ato[d] = te;
            for (long j = i; j <= te; j++) claimed[j] = 1;
            claimed[d] = 1;
        }
    }
    /* emit: a moved trace replaces its jump, and is skipped where it was */
    int *skip = calloc((size_t)(n > 0 ? n : 1), sizeof *skip);
    if (skip) {
        for (long i = 0; i < n; i++) {
            if (jmp_to[i] >= 0)
                for (long j = jmp_to[i]; j <= jmp_end[i]; j++) skip[j] = 1;
            if (hop_dst && hop_dst[i] >= 0)
                for (long j = i; j <= hop_end[i]; j++) skip[j] = 1;
        }
        for (long i = 0; i < n; i++) {
            if (skip[i]) continue;
            if (jmp_to[i] >= 0) {
                for (long j = jmp_to[i]; j <= jmp_end[i]; j++) fputs(L[j], out);
                continue;
            }
            fputs(L[i], out);
            if (hop_at && hop_at[i] >= 0)
                for (long j = hop_at[i]; j <= hop_ato[i]; j++) fputs(L[j], out);
        }
        free(skip);
    } else {
        for (long i = 0; i < n; i++) fputs(L[i], out);
    }
    free(hop_dst); free(hop_end); free(hop_at); free(hop_ato); free(hop_pos); free(hop_labln); free(hop_labnm); free(hop_lablen);
    free(jmp_to); free(jmp_end); free(claimed);
    for (long i = 0; i < n; i++) free(L[i]);
    free(L);
    return;
verbatim:
    rewind(src);
    while (fgets(buf, sizeof buf, src)) fputs(buf, out);
}

/* ---- drop a pair load nobody reads ---------------------------------------- */
/* `ld hl,sym` whose HL is overwritten, in straight-line code, before anything
   reads it. Only an address, an immediate, a register or a frame slot is
   dropped: another memory source might be a volatile read. */
static int dpl_mnemonic(const char *l, char *mn, size_t cap)
{
    if (l[0] != '\t') return 0;
    const char *p = l + 1;
    size_t k = 0;
    while (*p && *p != '\t' && *p != ' ' && *p != '\n' && k + 1 < cap) mn[k++] = *p++;
    mn[k] = 0;
    return k > 0;
}

/* The register pairs named in a line's operands: bit 0 = hl/h/l, 1 = de/d/e,
   2 = bc/b/c. An identifier is a register only when it IS one (`h`, `de`); a
   symbol or a number never is. */
static int dpl_mentions(const char *args)
{
    int m = 0;
    for (const char *p = args; *p; ) {
        if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || *p == '_'
            || *p == '.' || (*p >= '0' && *p <= '9') || *p == '$') {
            const char *e = p;
            while ((*e >= 'a' && *e <= 'z') || (*e >= 'A' && *e <= 'Z')
                   || (*e >= '0' && *e <= '9') || *e == '_' || *e == '.'
                   || *e == '$' || *e == '\'')
                e++;
            size_t n = (size_t)(e - p);
            #define DPL_IS(s) (n == strlen(s) && !strncmp(p, s, n))
            if (DPL_IS("hl") || DPL_IS("h") || DPL_IS("l") || DPL_IS("hl'")) m |= 1;
            else if (DPL_IS("de") || DPL_IS("d") || DPL_IS("e")) m |= 2;
            else if (DPL_IS("bc") || DPL_IS("b") || DPL_IS("c")) m |= 4;
            else if (n > 0 && p[n - 1] == '\'') m |= 7;   /* shadow register */
            #undef DPL_IS
            p = e;
        } else p++;
    }
    return m;
}

static void drop_dead_pair_loads(char **L, long n, char *dead)
{
    static const char *plain[] = {"ld", "push", "pop", "add", "adc", "sub", "sbc",
        "and", "or", "xor", "cp", "inc", "dec", "ex", "neg", "cpl", "rla", "rra",
        "rlca", "rrca", "rl", "rr", "rlc", "rrc", "sla", "sra", "srl", "bit",
        "res", "set", "scf", "ccf", "daa", NULL};
    if (opt_disabled("dead-pair-load")) return;
    for (long i = 0; i < n; i++) {
        char mn[16];
        if (!dpl_mnemonic(L[i], mn, sizeof mn) || strcmp(mn, "ld")) continue;
        const char *a = L[i] + 1 + strlen(mn);
        while (*a == '\t' || *a == ' ') a++;
        int bit = !strncmp(a, "hl,", 3) ? 1 : !strncmp(a, "de,", 3) ? 2
                : !strncmp(a, "bc,", 3) ? 4 : 0;
        if (!bit) continue;
        const char *src = a + 3;
        int reg_src = (!strncmp(src, "hl\n", 3) || !strncmp(src, "de\n", 3)
                       || !strncmp(src, "bc\n", 3));
        int frame_src = (!strncmp(src, "(ix", 3) || !strncmp(src, "(iy", 3));
        if (!(reg_src || frame_src || *src == '_' || *src == 'i'
              || (*src >= '0' && *src <= '9') || *src == '-'))
            continue;
        if (strchr(src, ';')) continue;
        if (!frame_src && strchr(src, '(')) continue;
        int killed = 0;
        for (long j = i + 1; j < n && j < i + 40; j++) {
            const char *l = L[j];
            if (l[0] == '\n' || l[0] == ';' || !strncmp(l, "\tC_LINE", 7)) continue;
            if (dead[j]) continue;
            char m2[16];
            if (!dpl_mnemonic(l, m2, sizeof m2)) break;      /* label or directive */
            int ok = 0;
            for (int k = 0; plain[k]; k++) if (!strcmp(plain[k], m2)) { ok = 1; break; }
            if (!ok) break;
            const char *args = l + 1 + strlen(m2);
            int men = dpl_mentions(args);
            if (!(men & bit)) continue;
            /* a whole write that reads nothing of the pair kills the load.
               `pop hl'` (and `bc'` / `de'`) is a different register. */
            if (!strcmp(m2, "pop")) {
                const char *r = args; while (*r == '\t' || *r == ' ') r++;
                const char *pair = bit == 1 ? "hl" : bit == 2 ? "de" : "bc";
                if (pair_operand_exact(r, pair)) killed = 1;
            } else if (!strcmp(m2, "ld")) {
                const char *r = args; while (*r == '\t' || *r == ' ') r++;
                int tgt = !strncmp(r, "hl,", 3) ? 1 : !strncmp(r, "de,", 3) ? 2
                        : !strncmp(r, "bc,", 3) ? 4 : 0;
                if (tgt == bit && !(dpl_mentions(r + 3) & bit)) killed = 1;
            }
            break;
        }
        if (killed) dead[i] = 1;
    }
}

/* ---- delete an unconditional jump to the label that follows it ----------- */
/* ---- jump threading after tail merging ------------------------------------
   Tail merging leaves `L_bb_4:` holding just `jp L_tm_1`, and every `jp L_bb_4`
   then pays a second jump. Send each jump to a label whose block is a lone
   unconditional `jp` straight to that jump's final target. The trampoline and
   its label stay, because code may still fall into it. Runs before block
   layout, whose single-reference test then sees the lower counts.
   `--opt-disable=tm-thread` opts out. */
typedef struct {
    const char *name; size_t len;      /* the trampoline's label */
    const char *to; size_t to_len;     /* where its jp goes */
    long first, jp;                    /* first label line of its run, and the jp */
} TmThr;

/* True when `name` appears in `line` as a whole identifier. */
static int tmthr_mentions(const char *line, const char *name, size_t len)
{
    char key[256];
    if (len >= sizeof key) return 1;                 /* too long to test: keep it */
    memcpy(key, name, len);
    key[len] = 0;
    for (const char *p = line; (p = strstr(p, key)) != NULL; p++) {
        char before = p > line ? p[-1] : ' ', after = p[len];
        int id_b = (before >= 'A' && before <= 'Z') || (before >= 'a' && before <= 'z')
                || (before >= '0' && before <= '9') || before == '_' || before == '.'
                || before == '$';
        int id_a = (after >= 'A' && after <= 'Z') || (after >= 'a' && after <= 'z')
                || (after >= '0' && after <= '9') || after == '_' || after == '.'
                || after == '$';
        if (!id_b && !id_a) return 1;
    }
    return 0;
}

/* Index of the line defining label `name`, or -1. */
static long tmthr_label_line(char **L, long n, const char *name, size_t len)
{
    for (long i = 0; i < n; i++) {
        const char *q;
        size_t ql = bl_label_name(L[i], &q);
        if (ql == len && !strncmp(q, name, len)) return i;
    }
    return -1;
}

/* Would a `jr` at line `from` reach the label at line `to`? Same measure as the
   relax pass: the bytes between the two lines, <= 126. */
static int tmthr_jr_fits(const int *size, long from, long to)
{
    long lo = (to > from) ? from + 1 : to, hi = (to > from) ? to : from;
    long span = 0;
    for (long k = lo; k < hi && span <= 126; k++) span += size[k];
    return span <= 126;
}

/* An unconditional transfer of control: nothing falls through it. */
static int tmthr_no_fallthrough(const char *l)
{
    const char *tp; size_t tn;
    return !strcmp(l, "\tret\n") || !strncmp(l, "\tjp\t(", 6)
        || bl_uncond_jump(l, &tp, &tn);
}

static int tmthr_find(const TmThr *t, int n, const char *s, size_t len)
{
    for (int i = 0; i < n; i++)
        if (t[i].len == len && !strncmp(t[i].name, s, len)) return i;
    return -1;
}

static void filter_thread_trampolines(FILE *out, FILE *src, const Func *f)
{
    char **L;
    int n_lines;
    rewind(src);
    if (opt_disabled("tm-thread") || !slurp_lower_lines(src, &L, &n_lines)) {
        rewind(src);
        copy_lower_stream(out, src);
        return;
    }
    long n = n_lines;
    TmThr *t = calloc((size_t)(n > 0 ? n : 1), sizeof *t);
    char **nw = calloc((size_t)(n > 0 ? n : 1), sizeof *nw);   /* rewritten jumps */
    int *size = malloc((size_t)(n > 0 ? n : 1) * sizeof *size);
    relax_note_fn(f);
    if (size)
        for (long i = 0; i < n; i++) size[i] = relax_line_size(L[i]);
    int nt = 0;
    if (t && nw) {
        for (long i = 0; i < n; i++) {
            const char *np;
            size_t nl = bl_label_name(L[i], &np);
            if (!nl || strncmp(np, "L_f", 3)) continue;     /* function-local only */
            /* The run of labels ending at the first real line. */
            long j = i + 1;
            while (j < n) {
                const char *q;
                if (L[j][0] == '\n' || L[j][0] == ';' || !strncmp(L[j], "\tC_LINE", 7)
                    || bl_label_name(L[j], &q)) { j++; continue; }
                break;
            }
            const char *tp; size_t tn;
            if (j >= n || strncmp(L[j], "\tjp\t", 4) || !bl_uncond_jump(L[j], &tp, &tn))
                continue;
            if (tn == nl && !strncmp(tp, np, nl)) continue;       /* jp to itself */
            t[nt].name = np; t[nt].len = nl; t[nt].to = tp; t[nt].to_len = tn;
            t[nt].first = i; t[nt].jp = j;
            nt++;
        }
        for (long i = 0; i < n; i++) {
            const char *p = L[i];
            if (strncmp(p, "\tjp\t", 4)) continue;
            p += 4;
            const char *c = strchr(p, ',');
            const char *lab = c ? c + 1 : p;
            const char *e = lab;
            while ((*e >= 'A' && *e <= 'Z') || (*e >= 'a' && *e <= 'z')
                   || (*e >= '0' && *e <= '9') || *e == '_' || *e == '.' || *e == '$')
                e++;
            if ((*e != '\n' && *e != '\r' && *e != '\0') || e == lab) continue;
            const char *cur = lab; size_t cl = (size_t)(e - lab);
            int hops = 0, k;
            while (hops < 8 && (k = tmthr_find(t, nt, cur, cl)) >= 0) {
                cur = t[k].to; cl = t[k].to_len; hops++;
            }
            if (!hops || hops >= 8) continue;               /* none, or a cycle */
            /* A conditional jump that fits a `jr` to the trampoline but not to
               the final target would grow to a `jp cc` (dearer when it falls
               through), so leave it. */
            if (c && size) {
                long io = tmthr_label_line(L, n, lab, (size_t)(e - lab));
                long in = tmthr_label_line(L, n, cur, cl);
                if (io >= 0 && tmthr_jr_fits(size, i, io)
                    && !(in >= 0 && tmthr_jr_fits(size, i, in)))
                    continue;
            }
            size_t pre = (size_t)(lab - L[i]);
            char *nl2 = malloc(pre + cl + 2);
            if (!nl2) continue;
            memcpy(nl2, L[i], pre);
            memcpy(nl2 + pre, cur, cl);
            nl2[pre + cl] = '\n'; nl2[pre + cl + 1] = 0;
            nw[i] = nl2;                  /* `cur` reads L[], so swap at the end */
        }
    }
    /* A trampoline that nothing references any more and nothing falls into
       is dead code: drop its labels and its jump. */
    char *gone = (t && nw) ? calloc((size_t)(n > 0 ? n : 1), 1) : NULL;
    if (gone) {
        for (int k = 0; k < nt; k++) {
            long run = t[k].first;
            while (run > 0 && gone[run - 1] == 0) {          /* walk back over its label run */
                const char *q;
                if (bl_label_name(L[run - 1], &q)) run--; else break;
            }
            long p = run - 1;
            while (p >= 0 && (L[p][0] == '\n' || L[p][0] == ';'
                              || !strncmp(L[p], "\tC_LINE", 7))) p--;
            if (p >= 0 && !tmthr_no_fallthrough(nw[p] ? nw[p] : L[p])) continue;
            int refd = 0;
            for (long i = run; i <= t[k].jp && !refd; i++) {
                const char *q;
                if (!bl_label_name(L[i], &q)) continue;
                size_t ql = bl_label_name(L[i], &q);
                for (long m = 0; m < n && !refd; m++) {
                    const char *r;
                    if (bl_label_name(L[m], &r)) continue;
                    if (tmthr_mentions(nw[m] ? nw[m] : L[m], q, ql)) refd = 1;
                }
            }
            if (refd) continue;
            for (long i = run; i <= t[k].jp; i++) {
                const char *q;
                if (bl_label_name(L[i], &q) || i == t[k].jp) gone[i] = 1;
            }
        }
    }
    for (long i = 0; i < n; i++) {
        if (gone && gone[i]) continue;
        fputs(nw && nw[i] ? nw[i] : L[i], out);
    }
    free(gone);
    free(size);
    for (long i = 0; i < n; i++) { free(L[i]); if (nw) free(nw[i]); }
    free(L);
    free(t);
    free(nw);
}

/* Drop a `jp X` directly above `X:` (blank, comment, debug and label lines
   may sit between). */
static void filter_jump_to_next(FILE *out, FILE *src)
{
    char buf[1024];
    char **L;
    int n_lines;
    rewind(src);
    if (!slurp_lower_lines(src, &L, &n_lines)) goto verbatim;
    long n = n_lines;
    /* An unconditional jump straight after another one, with no label
       between, can never run. */
    char *dead = calloc((size_t)n + 1, 1);
    if (dead) drop_dead_pair_loads(L, n, dead);
    if (dead) {
        int after_jump = 0;
        for (long i = 0; i < n; i++) {
            const char *tp; size_t tn;
            if (L[i][0] == '\n' || L[i][0] == '\r' || L[i][0] == ';'
                || !strncmp(L[i], "\tC_LINE", 7))
                continue;
            if (bl_label_name(L[i], &tp)) { after_jump = 0; continue; }
            if (bl_uncond_jump(L[i], &tp, &tn)) {
                if (after_jump) dead[i] = 1;
                after_jump = 1;
            } else
                after_jump = 0;
        }
    }
    for (long i = 0; i < n; i++) {
        const char *tp; size_t tn;
        int drop = 0;
        if (dead && dead[i]) continue;
        if (bl_uncond_jump(L[i], &tp, &tn)) {
            for (long j = i + 1; j < n && !drop; j++) {
                const char *np; size_t nl;
                if (L[j][0] == '\n' || L[j][0] == '\r' || L[j][0] == ';'
                    || !strncmp(L[j], "\tC_LINE", 7))
                    continue;
                if (dead && dead[j]) continue;
                nl = bl_label_name(L[j], &np);
                if (!nl) break;                    /* an instruction or directive */
                if (nl == tn && !strncmp(np, tp, tn)) drop = 1;
            }
        }
        if (!drop) fputs(L[i], out);
    }
    free(dead);
    for (long i = 0; i < n; i++) free(L[i]);
    free(L);
    return;
verbatim:
    rewind(src);
    while (fgets(buf, sizeof buf, src)) fputs(buf, out);
}

static void emit_dropping_dead_bb_labels(FILE *out, FILE *rout, int max_bb,
                                         const Func *f)
{
    char line[1024];
    char *ref = (max_bb >= 0) ? calloc((size_t)max_bb + 1, 1) : NULL;
    char *retlab = (max_bb >= 0) ? calloc((size_t)max_bb + 1, 1) : NULL;
    int *thr = (max_bb >= 0) ? malloc(((size_t)max_bb + 1) * sizeof(int)) : NULL;
    if (!ref || !thr || !retlab) {               /* OOM: copy verbatim */
        free(ref); free(thr); free(retlab);
        rewind(rout);
        while (fgets(line, sizeof line, rout)) fputs(line, out);
        return;
    }
    /* Branch relaxation runs LAST: threading, dead-label elision and the
       peepholes below all change the span a `jr` has to reach, so measuring
       before them would be measuring the wrong function. `fout` is the real
       destination for everything downstream of here. */
    FILE *relax = !IS_808x() ? tmpfile() : NULL;   /* 8080/8085 have no `jr` at all */
    FILE *fout = relax ? relax : out;
    /* the jump-to-next filter runs last, before relaxation */
    FILE *jn_dest = fout;
    FILE *jnf = opt_disabled("jp-next") ? NULL : tmpfile();
    if (jnf) fout = jnf;
    for (int i = 0; i <= max_bb; i++) thr[i] = -1;
    /* Pass 0: jump-threading map. A run of one or more bare labels
       `L_f..._bb_<n>:` whose first following instruction is an UNCONDITIONAL
       `jp L_f..._bb_<m>` (no `,`) are jp-only trampolines: thread every n->m.
       Operand rewrite only — the trampoline body stays (its fall-through
       predecessors still need it), so this is sound even when a label is reached
       by fall-through (unlike a defc alias). No-op directive/blank/comment lines
       between the labels and the `jp` are skipped (C_LINE markers etc.). */
    rewind(rout);
    int pend[64], npend = 0;
    while (fgets(line, sizeof line, rout)) {
        if (strncmp(line, "\tC_LINE", 7) == 0 || line[0] == '\n'
            || line[0] == '\r' || line[0] == ';')
            continue;
        if (line[0] == 'L') {                     /* a bb label def? keep collecting */
            char *p = strstr(line, "_bb_");
            if (p && p[4] >= '0' && p[4] <= '9') {
                int n = 0; char *q = p + 4;
                while (*q >= '0' && *q <= '9') n = n * 10 + (*q++ - '0');
                if (*q == ':' && (q[1] == '\n' || q[1] == '\0') && n <= max_bb
                    && npend < 64)
                    pend[npend++] = n;
            }
            continue;
        }
        /* first real instruction after the label run */
        if (npend > 0 && strncmp(line, "\tjp\t", 4) == 0 && !strchr(line, ',')) {
            char *p = strstr(line, "_bb_");
            if (p && p[4] >= '0' && p[4] <= '9') {
                int m = 0; char *q = p + 4;
                while (*q >= '0' && *q <= '9') m = m * 10 + (*q++ - '0');
                for (int k = 0; k < npend; k++) thr[pend[k]] = m;
            }
        }
        /* Same walk, second map: a label run whose first instruction is a bare
           `ret` marks those BBs for the branch-to-return rewrite below. */
        else if (npend > 0 && is_bare_ret_line(line)) {
            for (int k = 0; k < npend; k++) retlab[pend[k]] = 1;
        }
        npend = 0;
    }
    /* Also fold defc bb-aliases (`defc L_f<idx>_bb_<X> = L_f<idx>_bb_<Y>`) into the
       threading map. The defc makes L_X and L_Y the SAME address, so rewriting a
       `jp [cc,]L_X` operand to L_Y is binary-identical — but it exposes the real
       target to copt, surfacing more jump-over-next-label inversions (#JI) and
       cross-label peepholes that the alias would otherwise hide. Only when X has no
       trampoline thread already. */
    rewind(rout);
    while (fgets(line, sizeof line, rout)) {
        if (strncmp(line, "defc L_f", 8) != 0) continue;
        char *lp = strstr(line, "_bb_");
        if (!lp || lp[4] < '0' || lp[4] > '9') continue;
        int X = 0; char *q = lp + 4;
        while (*q >= '0' && *q <= '9') X = X * 10 + (*q++ - '0');
        char *eq = strchr(q, '=');
        if (!eq) continue;
        char *rp = strstr(eq, "_bb_");
        if (!rp || rp[4] < '0' || rp[4] > '9') continue;
        int Y = 0; q = rp + 4;
        while (*q >= '0' && *q <= '9') Y = Y * 10 + (*q++ - '0');
        if (X >= 0 && X <= max_bb && Y >= 0 && Y <= max_bb && X != Y
            && thr[X] < 0)
            thr[X] = Y;
    }
    for (int i = 0; i <= max_bb; i++) {           /* resolve transitively */
        int t = thr[i], hops = 0;
        while (t >= 0 && t <= max_bb && thr[t] >= 0 && thr[t] != t
               && hops <= max_bb) { t = thr[t]; hops++; }
        if (hops > max_bb) thr[i] = -1;           /* cycle → don't thread */
        else if (t >= 0) thr[i] = t;
    }
    /* Pass 0c: decide the rewrite PER LINE, once, so passes 1 and 2 agree (the line index is the shared
       key). One line of lookahead, because two adjacent shapes are handled better downstream:
         `jp cc,L_ret` + `jp X`    copt inverts the pair to one `jp !cc,X` (beats `ret cc` + `jp X`);
         `jp cc,L_ret` + `L_ret:`  copt deletes a jump to the next label.
       The first pair is vetoed from both sides, so an unconditional candidate preceded by a conditional
       `jp` is left alone. A standalone `jp L_ret` still converts. */
    long nlines = 0;
    rewind(rout);
    while (fgets(line, sizeof line, rout)) nlines++;
    char *conv = calloc((size_t)(nlines > 0 ? nlines : 1), 1);
    if (conv) {
        long idx = 0, cand = -1;
        int cand_tgt = -1, cand_cond = 0, prev_cond_jp = 0;
        int prev_cond_tgt = -1, cand_prev_tgt = -1;
        rewind(rout);
        while (fgets(line, sizeof line, rout)) {
            long here = idx++;
            /* No code, and not adjacency for the lookahead: markers, blanks,
               comments, and the defc aliases pass 2 defers. */
            if (strncmp(line, "\tC_LINE", 7) == 0 || line[0] == '\n'
                || line[0] == '\r' || line[0] == ';'
                || strncmp(line, "defc L_f", 8) == 0)
                continue;
            if (cand >= 0) {                      /* resolve the pending candidate */
                int veto = 0;
                if (cand_cond == 1 && strncmp(line, "\tjp\t", 4) == 0 && !strchr(line, ','))
                    veto = 1;                     /* invert-me pair: leave to copt */
                if (line[0] == 'L') {             /* jump to the very next label? */
                    char *p = strstr(line, "_bb_");
                    if (p && p[4] >= '0' && p[4] <= '9') {
                        int n = 0; char *q = p + 4;
                        while (*q >= '0' && *q <= '9') n = n * 10 + (*q++ - '0');
                        if (*q == ':' && n <= max_bb) {
                            int t = (thr[n] >= 0) ? thr[n] : n;
                            if (cand_cond == 2) { if (t == cand_prev_tgt) veto = 1; }
                            else if (t == cand_tgt) veto = 1;
                        }
                    }
                }
                if (!veto) conv[cand] = 1;
                cand = -1;
            }
            int this_cond_jp = 0, this_tgt = -1;
            if (strncmp(line, "\tjp\t", 4) == 0) {
                this_cond_jp = (strchr(line, ',') != NULL);
                char rcc[8]; int rbb;
                if (retthread_parts(line, rcc, sizeof rcc, &rbb) && rbb <= max_bb) {
                    int t = (thr[rbb] >= 0) ? thr[rbb] : rbb;
                    this_tgt = t;
                    if (t <= max_bb && retlab[t]) {
                        if (!rcc[0]) {
                            if (!prev_cond_jp) conv[here] = 1;
                            else if (prev_cond_tgt >= 0 && !opt_disabled("ret-thread-pair")) {
                                /* Only the next label lets copt invert the pair. */
                                cand = here; cand_tgt = t; cand_cond = 2;
                                cand_prev_tgt = prev_cond_tgt;
                            }
                        }
                        else { cand = here; cand_tgt = t; cand_cond = 1; }
                    }
                }
            }
            prev_cond_jp = this_cond_jp;
            prev_cond_tgt = this_cond_jp ? this_tgt : -1;
        }
        if (cand >= 0) conv[cand] = 1;            /* nothing follows: convert */
    }
    /* Pass 1: mark every BB number that appears as a REFERENCE — using the
       THREADED target for jp operands, since pass 2 rewrites them. */
    rewind(rout);
    long p1idx = 0;
    while (fgets(line, sizeof line, rout)) {
        long here = p1idx++;
        int is_jp = (strncmp(line, "\tjp\t", 4) == 0);
        int is_defc = (strncmp(line, "defc L_f", 8) == 0);
        /* A branch pass 2 will turn into a `ret` stops being a reference to its
           target — skip it here so the label can still be dropped. */
        if (conv && conv[here]) continue;
        for (char *p = strstr(line, "_bb_"); p; p = strstr(p, "_bb_")) {
            char *q = p + 4;
            if (*q < '0' || *q > '9') { p = q; continue; }
            int n = 0;
            while (*q >= '0' && *q <= '9') n = n * 10 + (*q++ - '0');
            int own_def = (line[0] == 'L' && *q == ':' && p == strstr(line, "_bb_"));
            /* The LHS of `defc L_X = L_Y` DEFINES alias X (like a label def), not
               a reference — otherwise X always looks referenced and its now-dead
               alias (every `jp L_X` threaded to L_Y) can never be dropped. */
            int alias_def = (is_defc && p == strstr(line, "_bb_"));
            if (!own_def && !alias_def && n <= max_bb) {
                int tgt = (is_jp && thr[n] >= 0) ? thr[n] : n;
                if (tgt <= max_bb) ref[tgt] = 1;
            }
            p = q;
        }
    }
    /* Pass 2/3 write to `dst`; when a final peephole (dead-reg-copy and/or the
       bc-live park sweep) is enabled dst is a scratch temp filtered into `out`,
       else dst == out. */
    /* Tail merging sits between the peepholes and relaxation: it needs the FINAL
       text (so it can see identical tails the peepholes just produced) and its
       inserted `jp`s must still be relaxable to `jr`. */
    FILE *tmf = !opt_disabled("tail-merge") ? tmpfile() : NULL;
    /* Layout runs AFTER tail merging — it can move the traces tail merging
       creates — and before relaxation, which re-sizes the moved displacements. */
    FILE *blf = !opt_disabled("block-layout") ? tmpfile() : NULL;
    /* [byte-ret] runs after tail merging and before layout. */
    FILE *brf = opt_disabled("byte-ret") ? NULL : tmpfile();
    FILE *after_tm = brf ? brf : (blf ? blf : fout);
    FILE *fout2 = tmf ? tmf : after_tm;
    FILE *peep = tmpfile();
    FILE *dst = peep ? peep : fout2;
    /* Pass 2: emit, dropping `L_f<d>_bb_<n>:` lines whose n is unreferenced, and
       DEFERRING `defc L_f..._bb_...` alias lines. The defc's are 0-byte symbol
       definitions emitted inline at the alias BBs' layout slots; moving them out
       of the instruction stream makes the real (defc-are-nothing) adjacency
       visible to copt without changing the binary. */
    rewind(rout);
    long p2idx = 0;
    while (fgets(line, sizeof line, rout)) {
        long here = p2idx++;
        if (strncmp(line, "defc L_f", 8) == 0) continue;   /* defer to pass 3 */
        if (conv && conv[here]) {                /* branch-to-return rewrite */
            char rcc[8]; int rbb;
            if (retthread_parts(line, rcc, sizeof rcc, &rbb)) {
                if (rcc[0]) fprintf(dst, "\tret\t%s\n", rcc);
                else        fputs("\tret\n", dst);
                continue;
            }
        }
        if (line[0] == 'L') {
            char *p = strstr(line, "_bb_");
            if (p) {
                char *q = p + 4;
                int has = (*q >= '0' && *q <= '9'), n = 0;
                while (*q >= '0' && *q <= '9') n = n * 10 + (*q++ - '0');
                if (has && *q == ':' && (q[1] == '\n' || q[1] == '\0')
                    && (n > max_bb || !ref[n]))
                    continue;                    /* drop dead label */
            }
        }
        thread_jp_line(dst, line, thr, max_bb);  /* rewrites jp targets; else fputs */
    }
    /* Pass 3: the deferred alias defc's, at the end of the function — but only
       those still referenced. Threading rewrote every `jp [cc,]L_X` to its real
       target, so an alias whose X is now unreferenced (ref[X]==0) is dead output.
       A still-referenced X (e.g. a switch-table `defw L_X`, or a reference the
       threading pass did not rewrite) keeps its alias so the symbol resolves. */
    rewind(rout);
    while (fgets(line, sizeof line, rout)) {
        if (strncmp(line, "defc L_f", 8) != 0) continue;
        char *p = strstr(line, "_bb_");
        if (p && p[4] >= '0' && p[4] <= '9') {
            int n = 0; char *q = p + 4;
            while (*q >= '0' && *q <= '9') n = n * 10 + (*q++ - '0');
            if (n <= max_bb && !ref[n]) continue;   /* orphaned alias → drop */
        }
        fputs(line, dst);
    }
    if (peep) {
        rewind(peep);
        FILE *scratch = tmpfile();
        if (scratch) {
            filter_dead_reg_copies(scratch, peep);
            rewind(scratch);
            filter_dead_bc_parks(fout2, scratch);
            fclose(scratch);
        } else {
            filter_dead_reg_copies(fout2, peep);  /* OOM: skip bc stage */
        }
        fclose(peep);
    }
    if (tmf) {
        rewind(tmf);
        FILE *tt = tmpfile();
        if (tt) {
            filter_tail_merge(tt, tmf, f);
            filter_thread_trampolines(after_tm, tt, f);
            fclose(tt);
        } else
            filter_tail_merge(after_tm, tmf, f);
        fclose(tmf);
    }
    if (brf) {
        rewind(brf);
        filter_byte_ret(blf ? blf : fout, brf);
        fclose(brf);
    }
    if (blf && !opt_disabled("loop-rotate")) {
        FILE *rt = tmpfile();
        if (rt) {
            filter_loop_rotate(rt, blf);
            fclose(blf);
            blf = rt;
        }
    }
    if (blf) {
        /* A moved trace can end in a jump that another move replaced, which
           blocks the outer move in one round: rerun on the result until the
           text stops changing (block-layout-rounds opts out). */
        int rounds = opt_disabled("block-layout-rounds") ? 1 : 4;
        for (int r = 1; r < rounds; r++) {
            FILE *nx = tmpfile();
            if (!nx) break;
            rewind(blf);
            filter_block_layout(nx, blf);
            long a = ftell(blf), b = ftell(nx);
            int same = (a == b);
            if (same) {
                rewind(blf); rewind(nx);
                int c1, c2;
                do { c1 = fgetc(blf); c2 = fgetc(nx); } while (c1 == c2 && c1 != EOF);
                same = (c1 == c2);
            }
            fclose(blf);
            blf = nx;
            if (same) break;
        }
        rewind(blf);
        filter_block_layout(fout, blf);
        fclose(blf);
    }
    if (jnf) {
        filter_jump_to_next(jn_dest, jnf);
        fclose(jnf);
        fout = jn_dest;
    }
    if (relax) {
        rewind(relax);
        filter_relax_branches(out, relax, f);
        fclose(relax);
    }
    free(ref);
    free(thr);
    free(retlab);
    free(conv);
}

/* The wide-accumulator residency cell for `vreg` — __i64_acc for a long long,
   FA for a double. They are distinct stores, so never share a marker. */
static inline int *wide_acc_cell(const Func *f, int vreg)
{
    return (vreg >= 0 && f->vregs[vreg].kind == KIND_LONGLONG)
        ? &L.rs.i64_acc : &L.rs.fa;
}

/* Lazy spill (store-on-clobber). `pending_spill_v` is the width-2 vreg
   whose slot store has been deferred (it rides in HL; I1: pending_spill_v
   >= 0 ⇒ rs.hl == pending_spill_v); -1 = nothing pending. cur_lazy_out/
   cur_lazy_func/cur_op_idx give the choke-point flush the emit stream +
   the per-op liveness context (ir_op_live_in) it needs. */
static FILE        *cur_lazy_out;
static const Func  *cur_lazy_func;
static int          cur_op_idx;
static const Op    *op_in_flight;   /* the op lower_op is on, NULL between ops */
/* Current BB being lowered (set per-op by lower_func). Read by the AND-mask +
   shift-test peephole to inspect successor BBs' first ops, and by the windowed
   A-carry safety scan in the register-cache helpers. */
static const BB    *cur_bb;
/* [hl-pin] The loop whose bound rides in HL (see hlpin_plan). */
static struct {
    int   on, pre, hdr, cmp_bb, cmp_j, bound;
    char *in_loop;
} hlpin;
static int hlpin_off;
static void hlpin_clear(void);
static void hlpin_plan(Func *f);
/* Consecutive aggregate stores may keep the destination address in HL and
   advance it between fields.  -1 means no active chain; the offset is the
   byte position currently held in HL relative to the chain base. */
static int store_chain_base = -1;
static int store_chain_hl_off = -1;
static int store_chain_in_de;

/* ir_home_at: the single read path for "where is value `v` homed?" (ADR 0017). Today it returns the
   allocator's vreg_to_phys[v]; ranged residency will key it on the current lowering point (cur_bb /
   cur_op_idx) without changing any caller. The lowerer must ask here, never re-derive a home. It is a
   POINT query; assignment-level scans (which vregs are EVER homed in R) read f->vreg_to_phys directly.
   Callers pass an in-range v. */
static PhysReg ir_home_at(const Func *f, int v)
{
    /* The lowerer's wrapper: supply the ambient point from LowerState and ask
       the allocator. L.ss_cur_g < 0 means there is no point (prologue). */
    return ir_home_at_op(f, v, L.ss_cur_g);
}

/* Does the function read or write any parameter? Used by the frame-pointer
   elision below. O(ops) — frame_has_saved_fp reads the cached
   cur_func_uses_params (set once per function) rather than calling this
   per slot access. */
static int func_uses_params(const Func *f)
{
    int r = 0;
    for (int b = 0; b < f->n_bbs && !r; b++) {
        const BB *bb = &f->bbs[b];
        for (int j = 0; j < bb->n_ops && !r; j++) {
            const Op *o = &bb->ops[j];
            int reg[16];
            int n = ir_op_uses(o, reg, (int)(sizeof reg / sizeof reg[0]));
            for (int k = 0; k < n; k++)
                if (reg[k] >= 0 && reg[k] < f->n_vregs
                    && (f->vregs[reg[k]].flags
                        & (IR_VREG_PARAM | IR_VREG_PARAM_IN_PLACE))) { r = 1; break; }
            if (r) break;
            n = ir_op_defs(o, reg, 2);
            for (int k = 0; k < n; k++)
                if (reg[k] >= 0 && reg[k] < f->n_vregs
                    && (f->vregs[reg[k]].flags
                        & (IR_VREG_PARAM | IR_VREG_PARAM_IN_PLACE))) { r = 1; break; }
        }
    }
    return r;
}

/* True iff entry emitted a `push ix` (gen_push_frame): -frameix on a non-naked function. The saved IX
   sits between the locals and the return address whether or not IX is used as a frame pointer.
   Frame-pointer ELISION (Tier A): a function that touches no frame (frame_size==0, no parameter access)
   needs no IX and takes the plain sp path. Excluded: acc-tier functions (the maths helpers clobber IX),
   interrupt handlers, and fastcall functions (the entry juggles the register arg assuming a frame, unless
   auto-push made the arg the whole frame, see autopush_frameless). */
static int autopush_frameless(const Func *f);
/* A fastcall argument that needs the frame: one with a slot (or spilled). An
   argument held in a register home with no slot does not. */
static int fastcall_arg_slotted(const Func *f)
{
    int r[2] = { ir_fastcall_arg_vreg(f), ir_fastcall_de_arg_vreg(f) };
    for (int i = 0; i < 2; i++) {
        int v = r[i];
        if (v < 0) continue;
        if (opt_disabled("fastcall-frameless")) return 1;
        if (!f->vreg_spill_slot || !f->vreg_to_phys) return 1;
        if (f->vreg_spill_slot[v] >= 0 || ir_home_assigned(f, v) == IR_PR_SPILL) return 1;
        if (f->vregs[v].width > 2) return 1;
    }
    return 0;
}
static int frame_has_saved_fp(const Func *f)
{
    if (!f) return 0;
    if (c_framepointer_is_ix == -1) return 0;
    if (f->is_naked) return 0;
    /* Frameless (Tier-B): fp-eligible but no IX — params are read off sp at
       entry into their register homes, so no saved IX and caller-arg offsets
       shift down by 2 (param_caller_off keys on this). */
    if (L.cur_frameless) return 0;
    /* Auto-push frameless: the fastcall arg was materialised by a push and is
       the WHOLE frame — no IX needed, address it sp-relative like sp-mode. */
    if (autopush_frameless(f)) return 0;
    if (f->frame_size == 0 && !f->uses_acc && !f->is_interrupt
        && !fastcall_arg_slotted(f) && !L.cur_func_uses_params)
        return 0;            /* no frame needed → no IX */
    return 1;
}

/* True iff entry maintains the software frame pointer for -debug on a CPU with
   no IX (8080/8085/gbz80). `call l_debug_push_frame` saves the caller's
   __debug_framepointer on the stack (2 bytes, between the locals and the return
   address — same slot a saved IX would occupy) and points __debug_framepointer
   at that save, so the debugger can walk frames and resolve `,B,1,d` cdb records.
   The body still addresses locals/params via sp; this save is purely for the
   debugger. Excludes naked (no frame) and interrupt (its push-all frames it). */
static int frame_has_debug_fp(const Func *f)
{
    if (!f) return 0;
    if (c_framepointer_is_ix != -1) return 0;   /* real IX frame handles it */
    if (!c_debug_entry_points) return 0;
    if (f->is_naked || f->is_interrupt) return 0;
    return 1;
}

/* [dead-idx-home] Index registers (IR_R_IX / IR_R_IY) whose word homes the last
   render wrote but never read: this render neither writes nor saves them. */
static unsigned dead_idx_mask;
static int dead_idx_off;          /* a render needed one after all: stop trying */

static int idx_home_dead(int pr)
{
    return (pr == IR_PR_IX && (dead_idx_mask & IR_R_IX))
        || (pr == IR_PR_IY && (dead_idx_mask & IR_R_IY));
}

/* True iff the function calls through a __z88dk_fastcall or __sdcccall(1)
   pointer: gen_call loads the target into the idx2 register, which is callee-
   saved, so entry must save it. A __far pointer goes through l_farcall. */
static int func_fnptr_in_idx(const Func *f)
{
    if (!f || fnptr_by_ret()) return 0;
    for (int b = 0; b < f->n_bbs; b++)
        for (int j = 0; j < f->bbs[b].n_ops; j++) {
            const Op *o = &f->bbs[b].ops[j];
            const CallInfo *ci = o->kind == IR_CALL ? o->call : NULL;
            if (ci && !ci->target && ci->fnptr_vreg >= 0 && !ci->far_fnptr
                && (ci->abi == IR_ABI_FASTCALL || (ci->flags & SDCCCALL1)))
                return 1;
        }
    return 0;
}

/* True iff entry saved IY for an idx3 (second-index) residency home. IY is
   callee-saved, so a function parking a loop-carried word there push/pop's it
   in the prologue/epilogue; the saved IY sits between the locals and the return
   address (like the frame-pointer save), shifting caller-arg offsets up by 2.
   sp-mode only (idx3_reg == IY); interrupts save IY via their own push-all. */
static int frame_has_saved_iy(const Func *f)
{
    if (!f || f->is_naked || f->is_interrupt) return 0;
    /* fp mode: idx2 is IY, and a fastcall pointer call puts its target there */
    if (ir_idx2_reg() == IR_PR_IY && func_fnptr_in_idx(f)) return 1;
    if (!f->vreg_to_phys) return 0;
    for (int i = 0; i < f->n_vregs; i++) {
        int p = ir_home_assigned(f, i);
        if (idx_home_dead(p)) continue;
        /* Check every whole-pair IY home, including idx2. In FP mode idx2 is IY,
           and the ABI requires it to be callee-saved. */
        if (p == IR_PR_IY) return 1;
        if (f->idx3_reg != IR_PR_NONE && p == f->idx3_reg) return 1;
        /* IY byte-half home (assign_idxhalf_homes): also occupies IY, which is
           callee-saved — a leaf that homes a byte in IYL/IYH must push/pop IY to
           preserve a caller's IY (e.g. qsort holds the comparator fnptr there).
           Mirrors frame_has_saved_ix's IXL/IXH cover. idxhalf is sp-mode only, so
           no fp (ix+d) param-offset interaction. */
        if (p == IR_PR_IYL || p == IR_PR_IYH) return 1;
    }
    return 0;
}

/* True iff entry saved the alternate pointer pair for an idx2 home. On the VM1
   h'l' IS the idx2 spare, and like IY it is callee-saved: the only code that
   can hold a value there is other 80cc output, which saves it the same way, and
   the 8080 library cannot reach it at all. The saved pair sits between the
   locals and the return address, shifting caller-arg offsets up by 2. */
static int frame_has_saved_althl(const Func *f)
{
    if (!f || f->is_naked || f->is_interrupt || !f->vreg_to_phys) return 0;
    if (f->idx2_reg != IR_PR_HL_ALT) return 0;
    for (int i = 0; i < f->n_vregs; i++)
        if (ir_home_assigned(f, i) == IR_PR_HL_ALT) return 1;
    return 0;
}

/* True iff the function contains an indirect (function-pointer) call. In sp
   mode the fnptr dispatch loads the pointer into idx2 = IX (`push hl; pop ix;
   jp (ix)` via l_jpix), clobbering IX. */
static int func_has_indirect_call(const Func *f)
{
    if (!f) return 0;
    for (int b = 0; b < f->n_bbs; b++) {
        const BB *bb = &f->bbs[b];
        for (int j = 0; j < bb->n_ops; j++) {
            const Op *o = &bb->ops[j];
            if (o->kind == IR_CALL && o->call && o->call->fnptr_vreg >= 0) {
                /* only fastcall, sdcccall(1) and far dispatch use IX */
                const CallInfo *ci = o->call;
                if (opt_disabled("ix-indirect") || ci->far_fnptr
                    || (!fnptr_by_ret() && (ci->abi == IR_ABI_FASTCALL
                                            || (ci->flags & SDCCCALL1))))
                    return 1;
            }
        }
    }
    return 0;
}

/* True iff the function makes a __far access or far call. The far helpers
   (l_farcall / lp_* far load-store) use IX. */
static int func_uses_far(const Func *f)
{
    if (!f) return 0;
    for (int b = 0; b < f->n_bbs; b++) {
        const BB *bb = &f->bbs[b];
        for (int j = 0; j < bb->n_ops; j++) {
            const Op *o = &bb->ops[j];
            if (o->kind == IR_LD_FAR || o->kind == IR_ST_FAR
                || o->kind == IR_LD_FARSYM)
                return 1;
            if (o->kind == IR_CALL && o->call && o->call->far_fnptr)
                return 1;
        }
    }
    return 0;
}

/* True iff entry must save the caller's IX because this sp-mode function USES IX. IX is callee-saved in
   the z88dk ABI (frame pointer for fp-mode and sdcc-ix callers; the std library preserves it), so the
   function push/pops it, between the locals and the return address, shifting caller-arg offsets up by 2.
   sp mode uses IX for: a word residency home (idx2) or byte-half home (IXL/IXH); the accumulator helpers
   (dcallee's `pop ix` stash); __far accesses and far calls; an indirect call, whose sp dispatch loads the
   fnptr into idx2=IX. fp mode saves IX via frame_has_saved_fp (return 0 here); 808x/gbz80 have no index
   registers. Covers native sp and the #13 fp->sp flip (c_framepointer_is_ix == -1). */
static int frame_has_saved_ix(const Func *f)
{
    if (!f || f->is_naked || f->is_interrupt) return 0;
    if (c_framepointer_is_ix == 1) return 0;   /* fp: IX is the frame pointer */
    if (IS_808x() || IS_GBZ80()) return 0;     /* no index registers */
    if (f->uses_acc) return 1;                 /* acc/float/i64 helpers clobber IX */
    if (func_uses_far(f)) return 1;            /* l_farcall / lp_* clobber IX */
    if (func_has_indirect_call(f)) return 1;   /* fnptr dispatch via idx2 = IX */
    if (f->vreg_to_phys)
        for (int i = 0; i < f->n_vregs; i++) {
            int p = ir_home_assigned(f, i);
            if (idx_home_dead(p)) continue;
            if (p == IR_PR_IX || p == IR_PR_IXL || p == IR_PR_IXH) return 1;
        }
    return 0;
}

/* [dead-idx-home] How the render uses index register `reg`: 0 = not at all,
   1 = only written from HL or saved and restored, 2 = in any other way. */
static int idx_render_use(FILE *fp, const char *reg)
{
    char ln[1024], pop[8], ldhl[12];
    long pos = ftell(fp);
    int seen = 0, saves = 0;
    snprintf(pop, sizeof pop, "pop\t%s", reg);
    snprintf(ldhl, sizeof ldhl, "ld\t%s,hl", reg);
    rewind(fp);
    while (fgets(ln, sizeof ln, fp)) {
        const char *p = ln;
        while (*p == ' ' || *p == '\t') p++;
        if (!strncmp(p, "C_LINE", 6)) continue;
        ln[strcspn(ln, ";\r\n")] = 0;
        int hit = 0;
        for (const char *q = p; *q && !hit; q++)
            hit = (q[0] | 32) == reg[0] && (q[1] | 32) == reg[1];
        if (!hit) continue;
        seen = 1;
        if (!strcmp(p, pop) || !strcmp(p, ldhl)) continue;
        /* the one push is the entry save; a second is a read */
        if (!strncmp(p, "push\t", 5) && !strcmp(p + 5, reg) && !saves++) continue;
        seen = 2;
        break;
    }
    fseek(fp, pos, SEEK_SET);
    return seen;
}

/* [dead-idx-home] A word homed in an index register whose every read was served
   by HL: render again with the writes, the save and the restore left out.
   Returns 1 if the caller must render again. That render may not name the
   register at all; if it does, the home is wanted and comes back. */
static int dead_idx_retry(Func *f, FILE *rout)
{
    static const struct { unsigned bit; const char *name; int frame; } R[2] =
        { { IR_R_IX, "ix", 1 }, { IR_R_IY, "iy", 0 } };
    if (dead_idx_off || opt_disabled("dead-idx-home")) return 0;
    for (int i = 0; i < 2; i++)
        if ((dead_idx_mask & R[i].bit) && idx_render_use(rout, R[i].name)) {
            dead_idx_mask = 0;
            dead_idx_off = 1;
            return 1;
        }
    unsigned was = dead_idx_mask;
    for (int i = 0; i < 2; i++) {
        if ((dead_idx_mask & R[i].bit) || c_framepointer_is_ix == R[i].frame) continue;
        int (*saved)(const Func *) = R[i].frame ? frame_has_saved_ix : frame_has_saved_iy;
        if (!saved(f) || idx_render_use(rout, R[i].name) != 1) continue;
        /* Only when the home is the one reason for the save. */
        dead_idx_mask |= R[i].bit;
        if (saved(f)) dead_idx_mask &= ~R[i].bit;
    }
    return dead_idx_mask != was;
}

static int fp_active(const Func *f)
{
    /* Wide-accumulator functions can't keep their frame pointer in IX: the
       acc helpers clobber it. They save/restore IX but address sp-relative. */
    if (f->uses_acc) return 0;
    /* Frameless keeps the fp-mode residency codegen (register homes, DE-clean
       loops) — only the IX frame itself is gone; the few frame accesses (entry
       param reads) route to sp via the !cur_frameless gates at those sites. */
    if (L.cur_frameless) return 1;
    if (!frame_has_saved_fp(f)) return 0;
    return 1;
}

/* Frameless (Tier-B) eligibility: an fp-eligible function that needs NO frame
   in its body — frame_size==0 (no locals/spills) and every parameter is
   register-homed in BC/DE (read once at entry off sp, never from a slot in the
   body). Then the IX setup/teardown is pure overhead, so skip it. Wide-
   acc / interrupt / naked / fastcall / sdcccall1 / idx3-saved functions are
   excluded (special framing or register-arg entry). Opt-in IR_FRAMELESS. */
static int frame_has_saved_iy(const Func *f);
static int frameless_ok(const Func *f)
{
    if (c_framepointer_is_ix == -1) return 0;    /* sp-mode is already frameless */
    if (f->is_naked || f->is_interrupt || f->uses_acc) return 0;
    if (f->frame_size != 0) return 0;
    /* A fastcall arg arrives in registers (HL/DEHL), not on the caller stack.
       One with a frame slot needs the frame; one held in a register home with
       no slot (the slot dropped as never read) is checked with the params
       below. */
    {
        int fc = ir_fastcall_arg_vreg(f), de = ir_fastcall_de_arg_vreg(f);
        int fcs = fc >= 0 && (!f->vreg_spill_slot || f->vreg_spill_slot[fc] >= 0
                              || ir_home_assigned(f, fc) == IR_PR_SPILL);
        int des = de >= 0 && (!f->vreg_spill_slot || f->vreg_spill_slot[de] >= 0
                              || ir_home_assigned(f, de) == IR_PR_SPILL);
        if (fcs || des || (fc >= 0 && opt_disabled("fastcall-frameless"))) return 0;
    }
    if (f->flags & SDCCCALL1) return 0;
    if (frame_has_saved_iy(f)) return 0;
    if (!f->vreg_to_phys) return 0;
    for (int v = 0; v < f->n_vregs; v++) {
        const VReg *vr = &f->vregs[v];
        if (!(vr->flags & (IR_VREG_PARAM | IR_VREG_PARAM_IN_PLACE))) continue;
        int ph = ir_home_assigned(f, v);
        /* The home must be one that CANNOT send the access back to memory: a frameless function has no IX, and a
           PARAM_IN_PLACE's slot is the CALLER's frame at (ix+d), so any reload reads through a register that
           was never set up. DE is REJECTED (the lowerer's `ex de,hl` scratch, so a DE-homed param is evicted
           and reloaded as a matter of course: long_ir/looppr `lp_strcmp` ran away, 231k -> 67.7M ticks, fp
           only). A RANGED home is REJECTED (outside its span the value is slotted). Whole-function BC is what
           remains: a short-term narrowing; the real fix is to route every frame access to sp when frameless. */
        if (ph != IR_PR_BC) return 0;
        /* A home NARROWED to the live range is fine — outside it the value is
           dead. Only a home narrower than the live range sends the access back
           to the caller's frame. */
        if (!ir_home_covers_live_range(f, v)) return 0;
    }
    return 1;
}

/* Auto-push frameless (IR_AUTOPUSH_PARAM, fp mode only): true iff a fastcall
   function's ENTIRE frame is the auto-pushed param(s) — nothing else needs a
   slot. Then no IX frame is required: the prologue push materialises the param,
   and forcing frame_has_saved_fp -> 0 (hence fp_active -> 0) routes every slot
   access + the return-value-safe reclaim through the already-shipped sp-mode
   paths, exactly like a leaf fp-mode function with frame_size==0 (which also
   elides IX) but with a pushed arg. Excludes the special-framing entries
   (naked / interrupt / acc / sdcccall1 / idx3-saved). */
static int apf_veto;   /* [apf-ticks] render with the IX frame instead */
static int autopush_frameless(const Func *f)
{
    if (apf_veto) return 0;
    if (c_framepointer_is_ix == -1) return 0;   /* sp-mode: no IX anyway */
    if (c_debug_adb_defc) return 0;   /* -debug: the records need the IX frame base */
    if (!f || f->is_naked || f->is_interrupt || f->uses_acc) return 0;
    if (f->flags & SDCCCALL1) return 0;
    /* Asked several times for every op (fp_active), so the cheap tests go first
       and nothing here scans the vregs unless a register argument was pushed. */
    if (f->frame_size <= 0) return 0;
    int ab = 0;
    int r[2] = { ir_fastcall_arg_vreg(f), ir_fastcall_de_arg_vreg(f) };
    for (int i = 0; i < 2; i++)
        if (r[i] >= 0 && (f->vregs[r[i]].flags & IR_VREG_AUTOPUSH)) {
            int w = f->vregs[r[i]].width;
            ab += (w == 1) ? 2 : (w > 0 ? w : 2);  /* a byte pushes hl → 2 */
        }
    return ab > 0 && f->frame_size == ab   /* the push IS the whole frame */
        && !frame_has_saved_iy(f);
}

static int fp_offset_fits(int off)
{
    return off >= -128 && off <= 127;
}

static const char *frame_reg(void)
{
    return c_framepointer_is_ix == 1 ? "ix" : "iy";
}


static int param_caller_off(const Func *f, int vreg_id)
{
    int args_total = 0;
    for (int i = 0; i < f->n_vregs; i++) {
        const VReg *v = &f->vregs[i];
        if ((v->flags & IR_VREG_PARAM) && !ir_is_reg_arg(f, v->id)) {
            int w = (v->width > 0) ? v->width : 2;
            if (w == 1 && !(f->flags & SDCCDECL)) w = 2; /* char→int (smallc) / 1B (sdccdecl) */
            args_total += w;
        }
    }
    /* Body-sp-relative offset of the top of the caller's arg block. From body sp upward: locals
       (frame_size), [saved IX, 2 B, FP active only], return address, caller args. With FP active
       everything above the locals shifts up by 2, so caller_off is frame_size + 4 + args_total instead of
       frame_size + 2 + args_total. */
    int retaddr_off = f->frame_size + (frame_has_saved_fp(f) ? 4 : 2)
                    + (frame_has_debug_fp(f) ? 2 : 0)   /* l_debug_push_frame save */
                    + (frame_has_saved_iy(f) ? 2 : 0)   /* saved IY (idx3) */
                    + (frame_has_saved_althl(f) ? 2 : 0) /* saved h'l' (VM1 idx2) */
                    + (frame_has_saved_ix(f) ? 2 : 0)  /* [#13] flipped-fn saved IX */
                    + (f->returns_longlong ? 2 : 0)
                    /* Interrupt saves sit between the locals and the
                       return address. zinterruptoffset is 8 where there
                       is no IX or IY, else 12. Rabbit ipset 3 and a
                       flagless di store no word, so that add stays 0. */
                    + (f->is_interrupt ? zinterruptoffset(NULL)
                       : ((f->flags & CRITICAL)
                          && CPU_HAS_DI_SAVE() ? 2 : 0));
    /* Push order sets the layout: SMALLC/CALLEE L→R (param0 highest), STDC
       / __z88dk_sdccdecl R→L (param0 lowest — just above the return addr).
       Must match emit_prologue. */
    int rl_layout = !(f->flags & SMALLC) && !(f->flags & CALLEE)
                  && !(f->flags & FASTCALL);
    int base = retaddr_off + f->params_offset;
    int caller_off = rl_layout ? base : (base + args_total);
    for (int i = 0; i < f->n_vregs; i++) {
        const VReg *v = &f->vregs[i];
        if (!(v->flags & IR_VREG_PARAM)) continue;
        if (ir_is_reg_arg(f, v->id)) continue;   /* fastcall arg: in a slot, not caller-pushed */
        int width = (v->width > 0) ? v->width : 2;
        int caller_w = (width == 1)
                     ? ((f->flags & (SDCCDECL | SDCCCALL1)) ? 1 : 2) : width;
        /* For byte params, the caller's slot is the low byte of the
           pushed int — same sp offset. */
        if (rl_layout) {
            if (v->id == vreg_id) return caller_off;
            caller_off += caller_w;
        } else {
            caller_off -= caller_w;
            if (v->id == vreg_id) return caller_off;
        }
    }
    return -1;  /* shouldn't happen — caller verified PARAM flag */
}

/* Sp-relative byte offset of a vreg's slot (post-prologue SP). The
   lowerer addresses slots via the `ld hl,N; add hl,sp; ld _,(hl)...`
   byte-pair sequence. PARAM_IN_PLACE vregs return their caller-pushed-arg
   offset directly. */
static void note_slot_use(int v);   /* frame-slot use accounting: fwd (defined with rec state) */
/* [dead-slot-drop] Values whose slot was dropped for this render, and whether
   the render reached one of them anyway (it must then be redone with slots). */
static char *dsd_drop;
static int   dsd_drop_nv;
static int   dsd_viol;
/* [byte-park] Bytes parked with `push af` in this render, and what went wrong with
   them: a slot was asked for, or a push was never read back. Pushes and pops must
   agree in number. */
static char *bpk_home;           /* 1 parked, 2 parked and found not to work */
static int   bpk_viol, bpk_pushes, bpk_pops;
static int  *bpk_use, *bpk_wr;   /* the last render's slot accesses and stores, by value */
/* Candidates found by the last instrumented render. */
static int  *dsd_cand;
static int   dsd_wide;   /* a four-byte value is among the candidates */
static int  *retry_src_snap;   /* operands of every op before the first render */
static int   retry_src_n;
static int  *dsd_slot_save;    /* vreg_spill_slot before a drop, for an exact rollback */
static int   dsd_frame_save;
static int   dsd_narrow_only;   /* a wide drop was rolled back: try the narrow ones alone */
static int   dsd_wide_drop;   /* ...and was dropped by the render in flight */
static int   dsd_ncand;
/* Bytes dead-slot-drop saved in the last ir_lower_func_body. The DE
   re-arbitration compares allocations, so it adds them back: the drop applies
   to whichever render it picks. */
static long rearb_bias;
static long render_size(FILE *fp);
static long slot0_ticks(FILE *render, const Func *f);
static void note_wide_def(int v);      /* IR_WIDENOSLOT probe: fwd (defined with rec state) */
static void note_wide_noslot(int v);   /* IR_WIDENOSLOT probe: fwd (defined with rec state) */
/* [dead-store] write-context depth: >0 while lowering a store function body,
   so note_slot_use attributes its slot_off calls (store + guard checks) to the
   write count. Save/restore (not set/clear) because stores nest via
   pending_spill_resolve. */
static int slot_write_ctx;
/* [ss-evidence] Frame bytes the lazy-spill passes touched, per op, as seen at
   the slot_off chokepoint: any access, read or write, under any value, since
   coalesced values share a slot and an in-place update reads the source
   through the destination's slot. Pass 1's decide which spill stores are
   dead; pass 2's check that decision (see lower_func_body). */
#define SSR_K 6
static int  *ssr_read;   /* [ops * SSR_K * 2]: offset, width; width 0 = empty */
static int   ssr_nops, ssr_bail, ssr_mode;
static const Func *ssr_f;
/* [#13 frameless probe] per-render count of (ix+-d) DATA accesses (every one
   computes its offset through slot_ix_off). rec_counting==0 ⇒ don't count (pass
   1 / no instrumentation). A framed function with ds_ixaccess==0 emitted its IX
   apparatus (push ix;ld ix,0;add ix,sp;ld sp,ix;pop ix) for NOTHING — the frame
   is serviced entirely sp-relative (sp-parking / add hl,sp), so IX is dead
   overhead and a sp-mode flip is ~zero-cost. rec_counting is defined below with
   the rest of the rec state (tentative fwd here so slot_ix_off can bump it). */
static int rec_counting;
static int ds_ixaccess;
static int ds_last_framed;   /* [#13] frame_has_saved_fp of last-rendered fn */

static int slot_off(const Func *f, int vreg_id)
{
    note_slot_use(vreg_id);          /* frame-slot chokepoint (also via slot_ix_off) */
    if (f->vregs[vreg_id].flags & IR_VREG_PARAM_IN_PLACE)
        return param_caller_off(f, vreg_id);
    return f->vreg_spill_slot[vreg_id];
}

/* Static T-state estimate of a rendered function, from the T-state model
   zcc-multi uses. A line inside a loop counts as many trips as the loop runs,
   so a per-iteration cost outweighs a one-off prologue or epilogue cost. A loop
   whose bound is a compile-time constant runs that many trips (BB.trips of its
   header); any other loop is assumed to run LOOP_TRIPS, a guess: a loop whose bound is
   data-driven usually runs long enough that its per-iteration cost outweighs the prologue. */
#define LOOP_TRIPS 32
static long rt_unknown_trips = LOOP_TRIPS;   /* trips of a loop with no known bound */
static long rt_wcap = 100000;                /* a line's weight stops growing past this */
static int rt_callees;                       /* add each known callee's cost at a call */
/* Loop weights of a rendered function, from its control-flow graph rather than from the order of
   the text: the body of a loop need not lie between its label and its back edge, because the
   renderer can place a loop after the return. Each retreating edge of a depth-first search ends
   a loop; the loop is its header and every line that reaches the edge without passing the header.
   A line is weighted by the trip count of each loop that holds it. A jump to a shared exit that ends in
   a return is not a retreating edge, so it needs no special case. */
static void render_loop_weights(const Func *f, char **src, char **lab, int n, long *w)
{
    int *s1 = calloc(1, (n ? n : 1) * sizeof *s1), *s2 = calloc(1, (n ? n : 1) * sizeof *s2);
    int *color = calloc(n ? n : 1, sizeof *color), *stk = calloc(1, (n ? n : 1) * sizeof *stk);
    int *pos = calloc(1, (n ? n : 1) * sizeof *pos), *mark = calloc(n ? n : 1, sizeof *mark);
    int *work = calloc(1, (n ? n : 1) * sizeof *work);
    int *pcnt = calloc(n + 1, sizeof *pcnt), *pst, *plist;
    int *eh = calloc(1, (n ? n : 1) * sizeof *eh), *et = calloc(1, (n ? n : 1) * sizeof *et);
    int ne = 0, sp = 0;

    for (int i = 0; i < n; i++) {
        int ck = 0, cc = 0, ind = 0; char tgt[64] = "", c[8] = "";
        s1[i] = i + 1 < n ? i + 1 : -1;
        s2[i] = -1;
        /* A jump or case table: each `defw L_x` entry is an edge to the block it names. */
        if (src[i] && !strncmp(src[i], "defw", 4) && src[i][4] && isspace((unsigned char)src[i][4])) {
            const char *q = src[i] + 4;
            size_t k;
            while (isspace((unsigned char)*q)) q++;
            k = strcspn(q, ", \t\n");
            if (!strncmp(q, "L_", 2) && k < sizeof tgt) {
                memcpy(tgt, q, k); tgt[k] = 0;
                for (int d = 0; d < n; d++)
                    if (lab[d] && !strcmp(lab[d], tgt)) { s2[i] = d; break; }
            }
            continue;
        }
        if (!src[i] || !parse_control(src[i], &ck, &cc, &ind, tgt, sizeof tgt, c, sizeof c))
            continue;
        if (ck == CTL_RET) {
            if (!cc) s1[i] = -1;
        } else if (ck == CTL_JP || ck == CTL_JR || ck == CTL_DJNZ) {
            /* An indirect jump runs on into its table when one follows. */
            if (ind) {
                int k = i + 1;
                while (k < n && !src[k]) k++;       /* the table's own label line */
                if (!(k < n && !strncmp(src[k], "defw", 4))) s1[i] = -1;
                continue;
            }
            if (!cc && ck != CTL_DJNZ) s1[i] = -1;
            for (int d = 0; d < n; d++)
                if (lab[d] && !strcmp(lab[d], tgt)) { s2[i] = d; break; }
        }
    }
    /* iterative depth-first search from the entry; a successor that is still on the stack closes a loop */
    if (n) { color[0] = 1; stk[sp++] = 0; pos[0] = 0; }
    while (sp) {
        int u = stk[sp - 1], v;
        if (pos[u] == 0) { pos[u] = 1; v = s1[u]; }
        else if (pos[u] == 1) { pos[u] = 2; v = s2[u]; }
        else { color[u] = 2; sp--; continue; }
        if (v < 0) continue;
        if (color[v] == 1) { eh[ne] = v; et[ne] = u; ne++; }
        else if (color[v] == 0) { color[v] = 1; pos[v] = 0; stk[sp++] = v; }
    }
    /* predecessor lists */
    for (int i = 0; i < n; i++) {
        if (s1[i] >= 0) pcnt[s1[i] + 1]++;
        if (s2[i] >= 0) pcnt[s2[i] + 1]++;
    }
    for (int i = 0; i < n; i++) pcnt[i + 1] += pcnt[i];
    pst = calloc(1, (n + 1) * sizeof *pst);
    memcpy(pst, pcnt, (n + 1) * sizeof *pst);
    plist = calloc(1, (pcnt[n] ? pcnt[n] : 1) * sizeof *plist);
    for (int i = 0; i < n; i++) {
        if (s1[i] >= 0) plist[pst[s1[i]]++] = i;
        if (s2[i] >= 0) plist[pst[s2[i]]++] = i;
    }
    /* one loop per header: its retreating edges share a body */
    for (int e = 0; e < ne; e++) {
        int h = eh[e], dup = 0, nw = 0;
        for (int f = 0; f < e; f++) if (eh[f] == h) { dup = 1; break; }
        if (dup) continue;
        memset(mark, 0, n * sizeof *mark);
        mark[h] = 1;
        for (int f = e; f < ne; f++) {
            if (eh[f] != h || mark[et[f]]) continue;
            mark[et[f]] = 1; work[nw++] = et[f];
        }
        while (nw) {
            int x = work[--nw];
            for (int k = pcnt[x]; k < pcnt[x + 1]; k++) {
                int q = plist[k];
                if (!mark[q]) { mark[q] = 1; work[nw++] = q; }
            }
        }
        long trips = rt_unknown_trips;
        /* The header label may be one the tail merger made (`tm_`): the block it heads then
           falls through into the original header, so take the first block label reached
           before any control transfer. */
        for (int j = h; f && j < n; j++) {
            int bb_id, ck = 0, cc = 0, ind = 0; char tgt[64] = "", c[8] = "";
            if (lab[j] && sscanf(lab[j], "L_f%*d_bb_%d", &bb_id) == 1) {
                if (bb_id >= 0 && bb_id < f->n_bbs && f->bbs[bb_id].trips > 0)
                    trips = f->bbs[bb_id].trips;
                break;
            }
            if (src[j] && parse_control(src[j], &ck, &cc, &ind, tgt, sizeof tgt, c, sizeof c)) break;
        }
        for (int j = 0; j < n; j++)
            if (mark[j] && w[j] < rt_wcap) w[j] *= trips;
    }
    free(s1); free(s2); free(color); free(stk); free(pos); free(mark); free(work);
    free(pcnt); free(pst); free(plist); free(eh); free(et);
}

/* Estimated cost of each function rendered so far in this module, so a call in a loop counts what
   the callee runs, not only the call itself. A callee not seen yet (or outside the module) adds nothing. */
static struct { char *name; long cost; } *callee_cost;
static int n_callee_cost, cap_callee_cost;

static void callee_cost_put(const char *name, long cost)
{
    if (!name) return;
    char key[256];
    snprintf(key, sizeof key, "_%s", name);
    for (int i = 0; i < n_callee_cost; i++)
        if (!strcmp(callee_cost[i].name, key)) { callee_cost[i].cost = cost; return; }
    if (n_callee_cost == cap_callee_cost) {
        cap_callee_cost = cap_callee_cost ? cap_callee_cost * 2 : 64;
        callee_cost = realloc(callee_cost, (size_t)cap_callee_cost * sizeof *callee_cost);
        if (!callee_cost) { n_callee_cost = cap_callee_cost = 0; return; }
    }
    callee_cost[n_callee_cost].name = strdup(key);
    callee_cost[n_callee_cost++].cost = cost;
}

static long callee_cost_of(const char *ins)
{
    if (!rt_callees) return 0;
    if (strncmp(ins, "call", 4) || (ins[4] != '\t' && ins[4] != ' ')) return 0;
    const char *p = ins + 5;
    while (*p == '\t' || *p == ' ') p++;
    size_t k = strcspn(p, " \t\n,;");
    for (int i = 0; i < n_callee_cost; i++)
        if (strlen(callee_cost[i].name) == k && !strncmp(callee_cost[i].name, p, k))
            return callee_cost[i].cost;
    return 0;
}

/* The tick model's name for the CPU being compiled for. */
static int ticks_kind(void)
{
    return c_cpu == CPU_Z180 ? TICKS_CPU_Z180 : IS_EZ80() ? TICKS_CPU_EZ80 : IS_KC160() ? TICKS_CPU_KC160 : IS_Z80N() ? TICKS_CPU_Z80N
         : IS_8085() ? TICKS_CPU_8085 : IS_GBZ80() ? TICKS_CPU_GBZ80
         : IS_808x() ? TICKS_CPU_8080
         : IS_R6K() ? TICKS_CPU_R6K : IS_RABBIT4K() ? TICKS_CPU_R4K : IS_RABBIT() ? TICKS_CPU_R2KA
         : IS_R800() ? TICKS_CPU_R800
         : TICKS_CPU_Z80;
}

/* [pop-teardown-6] Are `pop af` x n/2 (+ `inc sp`) no slower than the
   `ex de,hl; ld hl,n; add hl,sp; ld sp,hl; ex de,hl` restore here? They are
   always smaller; on the Z80, Z80N and the 808x they are also faster, on
   the Z180, eZ80 and R800 a cycle or two slower. */
static int pop_teardown_pays(int n)
{
    if (c_opt_code_size) return 1;
    int k = ticks_kind(), fb = 0;
    char ld[24];
    snprintf(ld, sizeof ld, "ld\thl,%d", n);
    long pops = (long)(n / 2) * ticks_for_src(k, "pop\taf", 0, &fb)
              + (long)(n & 1) * ticks_for_src(k, "inc\tsp", 0, &fb);
    long alt = 2L * ticks_for_src(k, "ex\tde,hl", 0, &fb) + ticks_for_src(k, ld, 0, &fb)
             + ticks_for_src(k, "add\thl,sp", 0, &fb) + ticks_for_src(k, "ld\tsp,hl", 0, &fb);
    return pops <= alt;
}

static long render_ticks(FILE *fp, const Func *f)
{
    char ln[1024];
    int kind = ticks_kind();
    int cap = 256, n = 0;
    char **src = malloc(cap * sizeof *src);     /* instruction text, or NULL */
    char **lab = malloc(cap * sizeof *lab);     /* label defined at this line, or NULL */
    long *w, total = 0;
    if (!src || !lab) { free(src); free(lab); return 0; }
    rewind(fp);
    while (fgets(ln, sizeof ln, fp)) {
        const char *p = ln;
        if (n == cap) {
            cap *= 2;
            src = realloc(src, cap * sizeof *src);
            lab = realloc(lab, cap * sizeof *lab);
            if (!src || !lab) return 0;
        }
        src[n] = lab[n] = NULL;
        if (*p != '\t' && *p != ' ') {                 /* a label */
            size_t k = strcspn(p, ":\n");
            if (k && *p != ';') { lab[n] = malloc(k + 1); memcpy(lab[n], p, k); lab[n][k] = 0; n++; }
            continue;
        }
        while (*p == '\t' || *p == ' ') p++;
        if (!*p || *p == '\n' || *p == ';' || !isalpha((unsigned char)*p)) continue;
        if (!strncmp(p, "C_LINE", 6) || !strncmp(p, "SECTION", 7) || !strncmp(p, "EXTERN", 6)
            || !strncmp(p, "GLOBAL", 6) || !strncmp(p, "PUBLIC", 6) || !strncmp(p, "defc", 4))
            continue;
        src[n++] = strdup(p);
    }
    w = malloc((n ? n : 1) * sizeof *w);
    for (int i = 0; i < n; i++) w[i] = 1;
    render_loop_weights(f, src, lab, n, w);
    for (int i = 0; i < n; i++) {
        if (src[i]) {
            int fb = 0;
            /* a line marked `;cold` is on a path taken rarely (the borrow into the high byte of a
               stepped word): not part of the estimate */
            if (strstr(src[i], ";cold")) { free(src[i]); free(lab[i]); continue; }
            /* [rt-pushpop] copt (#AF) deletes an adjacent `push R; pop R`: do not count it. */
            if (i + 1 < n && src[i + 1] && !strncmp(src[i], "push", 4) && !strncmp(src[i + 1], "pop", 3)
                && !strcmp(src[i] + strcspn(src[i], "\t "), src[i + 1] + strcspn(src[i + 1], "\t "))
                && !opt_disabled("rt-pushpop")) {
                free(src[i]); free(lab[i]); i++;
                free(src[i]); free(lab[i]);
                continue;
            }
            total += ((long)ticks_for_src(kind, src[i], 0, &fb) + callee_cost_of(src[i])) * w[i];
        }
        free(src[i]); free(lab[i]);
    }
    free(src); free(lab); free(w);
    return total;
}

/* sp-relative offset of a vreg's slot, or -1 when it has none. slot_off is -1
   for a slot-less vreg, and adding the sp adjustment to that gave a positive
   offset that passed every `off >= 0` test and read the wrong word. */
static int slot_sp_off(const Func *f, int vreg_id)
{
    int so = slot_off(f, vreg_id);
    return so < 0 ? -1 : so + L.cur_sp_adjust;
}

/* Inert home-recoverability verifier (env IR_REC_VERIFY). Classifies each value READ at a load site as
   recovered from its home register (REG), a stack slot (SLOT) or rematerialised (REMAT). A register-homed
   value read where it is in none of them hits require_slot, the true "unrealizable home" violation. No
   codegen change; runs on the FINAL render only (skips lazy-spill's pass 1, L.ss_phase==1). */
enum { REC_REG, REC_SLOT, REC_REMAT };
static void rec_note(int bucket, int v);      /* record a recovery of v */
static void rec_note_violation(const Func *f, int v);  /* require_slot fail */

/* [home-rearb] Completes the `[home-demote]` recovery. Demoting an unrealizable home frees a register and
   offers it to nobody, because the arbiter has finished, so the next-best candidate stays spilled for the
   whole function. Missing recovery logic, not a tuning knob. Inert today (IR_REC_VERIFY reports zero
   unrealizable homes on all nine CPUs in both frame modes); it keeps a future re-ranking (a cost-row change,
   a new loop-depth model) from silently stranding a register. `--opt-disable=home-rearb` opts out. */
static int home_rearb_enabled(void)
{
    return !opt_disabled("home-rearb");
}

/* A demote can hand the freed register to another value that is just as
   unrealizable, so one re-lower is not always enough. Each retry demotes and
   vetoes at least one more vreg, so the number of retries is bounded by the
   vregs; this bounds it harder. */
#define HD_MAX_RETRIES 4
static int hd_retry_ok;          /* this render is discardable → recovery possible */
static int hd_bad[32];
static int hd_nbad;

static int hd_record(const Func *f, int v)
{
    if (!hd_retry_ok) return 0;
    if (v < 0 || v >= f->n_vregs) return 0;
    for (int i = 0; i < hd_nbad; i++) if (hd_bad[i] == v) return 1;
    if (hd_nbad >= (int)(sizeof hd_bad / sizeof hd_bad[0])) return 0;
    hd_bad[hd_nbad++] = v;
    /* Keep this doomed render arithmetically sane — a negative slot offset
       would feed `ld hl,-1; add hl,sp` through the rest of the emit path. The
       text is thrown away and ir_assign_slots reassigns every slot on the
       retry, so the value written here is never observed. */
    if (f->vreg_spill_slot) ((Func *)f)->vreg_spill_slot[v] = 0;
    return 1;
}

/* [IR_BC_STEP_CALL] Runtime verifier for the BC-home gate bc_home_realizable (ir_alloc.c), which admits a
   WRITTEN whole-function-BC param in a function that calls (ADR 0031 proved only call-free ones).
   gen_call push/pop-preserves a PR_BC vreg, but it is not statically proven that no OTHER
   invalidate_bc_cache site forces a reload from v's slot after it was stepped (a stale read). So read the
   render's own behaviour: after the prologue's one legitimate emit_bc_reload, a SECOND reload of a watched
   vreg means the promise broke. Feeds the [home-demote] retry (hd_record). */
static int bcstep_watch[32];
static int bcstep_reload_count[32];
static int bcstep_nwatch;

static void bc_step_note_reload(const Func *f, int v)
{
    for (int i = 0; i < bcstep_nwatch; i++) {
        if (bcstep_watch[i] != v) continue;
        if (++bcstep_reload_count[i] > 1) hd_record(f, v);
        return;
    }
}

/* [home-demote] An UNREALIZABLE HOME: a register-homed vreg is slotless by construction (ir_slots
   gives slot=-1 to anything not IR_PR_SPILL), so if the lowerer reaches a read with the register no
   longer holding it there is nothing to reload from. The allocator has no proactive realizability
   check; today's safety is only that the ranking rarely picks such a candidate. A negative slot_off
   would read below the frame and silently miscompile, so record the violation and let the driver
   demote the vreg to IR_PR_SPILL and re-lower, the same render-retry the dead-store and dead-frame
   elisions use. If it fires again after the demote, something deeper is wrong and we abort. */
static void require_slot(const Func *f, int vreg_id)
{
    if (slot_off(f, vreg_id) >= 0) return;
    if (bpk_home && bpk_home[vreg_id]) { bpk_home[vreg_id] = 2; bpk_viol = 1; return; }   /* redone with slots */
    /* [dead-slot-drop] A dropped slot reached after all: slot_off has flagged
       the render, whose output is discarded and redone with slots. */
    if (dsd_drop && vreg_id >= 0 && vreg_id < dsd_drop_nv && dsd_drop[vreg_id]) return;
    rec_note_violation(f, vreg_id);   /* B4: unrealizable home (about to abort) */
    if (hd_record(f, vreg_id)) return;
    ir_lower_loc();
    fprintf(stderr, "ir_lower: value read with no live register and no stack slot "
            "(v%d, phys %d, width %d). This usually means a variable is read "
            "before it is assigned — undefined behaviour in the source (e.g. a "
            "`for(i==0; ...)` typo, or passing an uninitialised local). If the "
            "variable is definitely set before use, it is a codegen bug. "
            "Aborting rather than emit a below-frame read.\n",
            vreg_id, f->vreg_to_phys ? ir_home_assigned(f, vreg_id) : -1,
            f->vregs[vreg_id].width);
    ir_lower_src();
    exit(1);
}

/* IX-relative offset for a vreg's slot, valid when fp_active(f).
   IX = body_sp + frame_size, so a sp-relative offset K maps to
   ix-relative K - frame_size. Locals come out negative (below IX);
   PARAM_IN_PLACE slots come out positive (above IX). */
static int slot_ix_off(const Func *f, int vreg_id)
{
    if (rec_counting) ds_ixaccess++;     /* [#13] an (ix+-d) data access */
    return slot_off(f, vreg_id) - f->frame_size;
}

/* Forward declarations for BC/DE cache helpers used by load_to_hl_adj
   and load_to_de. Definitions are with the rest of the cache state
   later in the file (kept together for readability). */
static int  emit_remat_word(FILE *out, const Func *f, int vreg_id, const char *rp);
static int  op_is_commutative(OpKind kind);
static int  bc_has(int v);
static int  hl_has(int v);
static int  de_has(int v);
static int  a_has(int v);
static void cache_a(int v);
static int  dehl_has(int v);
static void byte_alu_operand(FILE *out, const Func *f,
                             const char *prefix, int m);
static int  finalize_byte_result(FILE *out, Func *f, const Op *op,
                                 int want_flags);
static PhysReg byte_home_phys(const Func *f, int v);
static int  byte_home_slotbacked(PhysReg pr);
static const char *byte_home_reg(PhysReg pr);
static int  byte_home_holds(int v);
static int  vreg_is_pr_de(const Func *f, int v);
static PhysReg idxhalf_phys(const Func *f, int v);
static const char *idxhalf_reg(PhysReg pr);
static void byte_home_note(int v);
static void byte_home_flush(FILE *out, const Func *f);
/* Word (int) DE-home — width-aware siblings of the byte-home helpers; the
   home register is the whole DE pair (a loop-carried accumulator). The
   home_* dispatchers below pick the byte or word variant per cur_home_is_word
   so the shared BB-loop residency logic serves both. */
static void word_home_flush(FILE *out, const Func *f);
static int  rehome_word_home(FILE *out, const Func *f);
static void home_flush(FILE *out, const Func *f);
static void home_clobber(FILE *out, const Func *f);
static int  home_rehome(FILE *out, const Func *f);
static int  home_is_slotbacked(const Func *f, int v);
static const Op *find_unique_use(const Func *f, int v);
static int  de_home_indexed_add_ok(const Func *f, const Op *o);
/* Bumped by every cache_de(): tells lower_func_render whether an op
   re-established DE's tenant or left a stale one behind. */
static unsigned g_de_epoch;
/* The vreg most recently defined by commit_hl_word() and the DE epoch at that
   point. */
static int      g_def_vreg = -1;
static unsigned g_def_epoch;
static void cache_de(int v);
static void cache_bc(int v);
static void cache_hl(int vreg);
static void cache_dehl(int v);
static void invalidate_hl_cache(void);
static void invalidate_de_cache(void);
static void invalidate_hl_keep_de(void);
static void invalidate_hl_keep_a(void);
static int  vreg_in_idx2(const Func *f, int v);
static int  vreg_idx_home(const Func *f, int v);
static const char *vreg_idx_name(const Func *f, int v);
static int  vreg_in_exx(const Func *f, int v);
static const char *exx_half_lo(const Func *f);
static const char *exx_half_hi(const Func *f);
static const char *exx_pair(const Func *f);
static void cache_hl_slot_addr(const Func *f, int v);
static void cache_hl_addr_off(int canon_off);
static void emit_ex_de_hl(FILE *out);
static void emit_pop_hl(FILE *out);
static void emit_byte_slot_addr(FILE *out, const Func *f, int v);
static void emit_slot_addr_off(FILE *out, const Func *f, int canon_off);

/* The single choke point through which HL's logical tenant changes. `hl_about_to_change(v_new)` is
   called immediately before HL is loaded or clobbered (v_new is the new tenant, or -1 for junk), so the
   lazy-spill machinery has one place to flush a pending slot store. `swap_hl_de_caches()` is the sibling
   for `ex de,hl`: the HL tenant MOVES to DE rather than being clobbered. */
static void hl_about_to_change(int v_new);

/* Conditional side exits whose register beliefs differ from the ones the block
   ends with. Successors take the end-of-block beliefs; the edge from an earlier
   exit must not. Listed per (pred, target), reset for each render.
   EDGE_HLM is the same for the global word HL holds ([hl-mem-carry]), and
   EDGE_HOME for a D/E byte or word home that is loaded after the exit. */
enum { EDGE_REGS = 1, EDGE_HLM = 2, EDGE_HOME = 4 };
typedef struct { int pred, tgt, what; } UnsafeEdge;
static UnsafeEdge *g_unsafe_edge;
static int g_unsafe_n, g_unsafe_cap;

static void unsafe_edge_add(int pred, int tgt, int what)
{
    if (g_unsafe_n == g_unsafe_cap) {
        int nc = g_unsafe_cap ? g_unsafe_cap * 2 : 16;
        UnsafeEdge *ne = realloc(g_unsafe_edge, (size_t)nc * sizeof *ne);
        if (!ne) return;
        g_unsafe_edge = ne;
        g_unsafe_cap = nc;
    }
    g_unsafe_edge[g_unsafe_n].pred = pred;
    g_unsafe_edge[g_unsafe_n].tgt = tgt;
    g_unsafe_edge[g_unsafe_n].what = what;
    g_unsafe_n++;
}

/* The register beliefs at a conditional side exit of the block being lowered. */
enum { SIDES_MAX = 16 };
typedef struct {
    int tgt, addr, hl, a, bc, de, home, hlm_off;
    SYMBOL *hlm_sym;
} SideExit;

/* Is there code in the block after the conditional branch `ops[b]`? */
static int branch_is_mid_block(const BB *bb, int b)
{
    for (int k = b + 1; k < bb->n_ops; k++)
        if (bb->ops[k].kind != IR_NOP && bb->ops[k].kind != IR_BR) return 1;
    return 0;
}

static int edge_marked(int pred, int tgt, int what)
{
    for (int i = 0; i < g_unsafe_n; i++)
        if (g_unsafe_edge[i].pred == pred && g_unsafe_edge[i].tgt == tgt
            && (g_unsafe_edge[i].what & what))
            return 1;
    return 0;
}

static int edge_unsafe(int pred, int tgt)
{
    return edge_marked(pred, tgt, EDGE_REGS);
}

/* Cross-BB HL slot-address carry (). */
static void swap_hl_de_caches(void);

/* Lazy-spill choke-point helpers. Defined
   below, after cur_bb / store_hl / the cache helpers are all visible.
   `pending_spill_resolve` is called from hl_about_to_change when HL is
   about to be clobbered with a different tenant: it flushes the pending
   store (if the value is still live) or discards it (if dead/redefined). */
static void pending_spill_flush(void);
static void pending_spill_resolve(void);

/* Static lazy-spill recording hooks (defined below). Called from the
   slot-read/write emitters. */
static void ss_note_reload(const Func *f, int v);
static void ss_note_store(const Func *f, int v);
static void ss_note_cache_read(const Func *f, int v);
static int  ss_store_dead_here(void);

/* Distinct successors of BB i: succ[] plus switch targets and default.
   `out` holds at least n_bbs entries. */
static int bb_all_succ(const Func *f, int i, int *out)
{
    int n = 0;
    const BB *bb = &f->bbs[i];
#define BB_ADD_SUCC(x) do { int _x = (x); int _k = 0;                     \
        if (_x < 0 || _x >= f->n_bbs) break;                              \
        while (_k < n && out[_k] != _x) _k++;                             \
        if (_k == n) out[n++] = _x; } while (0)
    for (int s = 0; s < 2; s++) BB_ADD_SUCC(bb->succ[s]);
    for (int j = 0; j < bb->n_ops; j++) {
        const Op *o = &bb->ops[j];
        if (o->kind != IR_SWITCH || !o->sw) continue;
        for (int c = 0; c < o->sw->n_cases; c++) BB_ADD_SUCC(o->sw->target_bb[c]);
        BB_ADD_SUCC(o->sw->default_bb);
    }
#undef BB_ADD_SUCC
    return n;
}

/* One lowering pass of a function: prologue + the per-BB emit loop.
   Run once for the flag-off (single-pass) path, twice for the lazy-spill
   two-pass path (pass 1 deferral-off to a scratch stream to populate the
   complete bb_hl_out HL-tenant map, pass 2 for real with deferral on and
   the cross-BB defer decision consulting bb_hl_out_p1). func_emit_idx is
   NOT bumped here — both passes share the same labels. */
static int lower_func_render(FILE *out, Func *f, int lazy,
                             const int *bb_hl_out_p1,
                             int *bb_hl_out, int *bb_lowered,
                             int *bb_pending_out,
                             const int *bb_pred_cnt, int *const *bb_preds,
                             const int *bb_alias);

/* Materialize the ADDRESS of a vreg's frame slot, plus a constant byte displacement `ofs` (an IR_LEA's
   folded member offset), into HL, for the wide-accumulator helpers (dload/dstore/dldpsh take the address
   in HL). sp-mode: `ld hl,off+adj; add hl,sp`. fp-mode: `HL = frame_reg + ix_off` (no `add hl,ix`, so
   push/pop the frame reg and add via DE; clobbers DE, which acc callers invalidate). `adj`, the
   prior-push sp shift, does not apply in fp mode since IX is fixed; `ofs` applies in both. */
static void emit_slot_addr_ofs(FILE *out, const Func *f, int vreg, int adj,
                               int ofs)
{
    if (fp_active(f)) {
        /* ez80: lea hl,ix+d is one 3-byte op, beating the 4-byte sp form. */
        if (IS_EZ80()) {
            int ixoff = slot_ix_off(f, vreg) + ofs;
            if (ixoff >= -128 && ixoff <= 127) {
                emit(out, "lea\thl,%s%+d", frame_reg(), ixoff);
                return;
            }
        }
        /* Everyone else reaches the slot through sp even while IX holds the
           frame: `ld hl,N; add hl,sp` is 4 bytes against 7 for `push ix; pop hl;
           ld de,d; add hl,de`, and it leaves DE alone. The `ld de` would
           destroy the high half of a live DEHL long (long_ir structval
           test_struct_mixed_odd, every Rabbit in fp mode). `adj` counts here,
           unlike in the ix form where it is meaningless.
           Deliberately does not call slot_ix_off: that votes in ds_ixaccess,
           and an address taken through sp is no reason to keep IX alive. */
        emit(out, "ld\thl,%d", slot_off(f, vreg) + L.cur_sp_adjust + adj + ofs);
        emit(out, "add\thl,sp");
        return;
    }
    emit(out, "ld\thl,%d", slot_off(f, vreg) + L.cur_sp_adjust + adj + ofs);
    emit(out, "add\thl,sp");
}

static void emit_acc_slot_addr(FILE *out, const Func *f, int vreg, int adj)
{
    const Op *wm = wide_mem_of(f, vreg);
    if (wm) {                              /* [wide-mem] read the global in place */
        if (wm->mem.offset)
            emit(out, "ld\thl,_%s+%d", ir_sym_name(wm->mem.sym), wm->mem.offset);
        else
            emit(out, "ld\thl,_%s", ir_sym_name(wm->mem.sym));
        return;
    }
    accdrop_check_read(f, vreg);
    require_slot(f, vreg);   /* [acc-drop-slot] a dropped value has no slot */
    if (fp_active(f) && IS_EZ80()) {
        /* ez80: lea hl,ix+d is one 3-byte op, beating the 4-byte sp form. */
        int ixoff = slot_ix_off(f, vreg);
        if (ixoff >= -128 && ixoff <= 127) {
            emit(out, "lea\thl,%s%+d", frame_reg(), ixoff);
            return;
        }
    }
    /* Otherwise address through sp in BOTH modes — see emit_slot_addr_ofs:
       4 bytes rather than 7, and no DE clobber. */
    emit(out, "ld\thl,%d", slot_off(f, vreg) + L.cur_sp_adjust + adj);
    emit(out, "add\thl,sp");
}

/* Wide memory-accumulator primitive name for `vreg`, dispatched on its
   KIND. A width-8 vreg can be either a `long long` (`__i64_acc` / fixed
   `l_i64_*` set) or an 8-byte `double` (mbf64), and both may be live in
   one function — so the family can't be a Func-global; it keys off the
   vreg. Non-long-long wide kinds use the maths-mode names ir_build stored
   on the Func. `which` is "load"/"store"/"push"/"loadpush"; returns NULL
   where there is none, so the caller falls back to load+push. */
static const char *acc_prim(const Func *f, int vreg, const char *which)
{
    if (vreg >= 0 && f->vregs[vreg].kind == KIND_LONGLONG) {
        if (!strcmp(which, "load"))  return "l_i64_load";
        if (!strcmp(which, "store")) return "l_i64_store";
        if (!strcmp(which, "push"))  return "l_i64_push";
        if (!strcmp(which, "loadpush") && !opt_disabled("acc-i64-loadpush"))
            return "l_80cc_i64_loadpush";
        return NULL;
    }
    if (!strcmp(which, "load"))     return f->acc_load;
    if (!strcmp(which, "store"))    return f->acc_store;
    if (!strcmp(which, "push"))     return f->acc_push;
    if (!strcmp(which, "loadpush")) return f->acc_loadpush;
    return NULL;
}

/* Emit the accumulator store for `vreg` given its destination address in
   HL. The float d* / l_f64_ store takes the address in HL; l_i64_store
   wants it in BC (the acc_store_bc convention), so move it first for the
   long long family. */
static void emit_acc_store_hl(FILE *out, const Func *f, int vreg)
{
    if (vreg >= 0 && f->vregs[vreg].kind == KIND_LONGLONG) {
        emit_hl_to_bc(out);
    }
    emit(out, "call\t%s", acc_prim(f, vreg, "store"));
}

/* __addressmod (named address spaces). A namespaced symbol's bank must be
   paged into the address window (a call to the page-in function) before a
   direct access. The page function preserves HL/DE and IX/IY but may CLOBBER
   AF/BC (the MSX mapper page fn does `ld c,n; ld a,(hl)`), so bracket the
   call with push/pop bc and invalidate the A cache; the access value in
   HL/DEHL survives by contract. `cur_bank_fn` dedups consecutive same-space
   accesses; resets at each BB boundary and after any call. */
static void invalidate_a_cache(void);
static const SYMBOL *cur_bank_fn;
static void emit_ns_switch(FILE *out, const SYMBOL *bf)
{
    if (!bf || bf == cur_bank_fn) return;
    emit(out, "push\tbc");
    emit(out, "call\t%s%s", ir_sym_prefix(bf), ir_sym_name(bf));
    emit(out, "pop\tbc");
    invalidate_a_cache();
    cur_bank_fn = bf;
}
/* The page-in fn for a memory access. Indirect (array/pointer) access
   carries it on MemOp.bank_fn (ir_build recovered it from the pointee/
   element type); the symoff matcher fold preserves that field when it
   rewrites such a load into MEM_SYM (`arr[2]` → `_arr+4`). Direct scalar
   MEM_SYM access leaves bank_fn NULL and resolves it from the symbol. */
static const SYMBOL *mem_bank_fn(const MemOp *m)
{
    if (m->bank_fn) return m->bank_fn;
    if (m->kind == IR_MEM_SYM) return ir_sym_bank_fn(m->sym);
    return NULL;
}
/* Taking the ADDRESS of a namespaced scalar (IR_LD_SYM) still bails — the
   namespace escapes into a plain pointer the deref site can't recover.
   (Indirect load/store IS handled: it carries MemOp.bank_fn.) */
static int ns_sym_bails(const SYMBOL *sym)
{
    return sym && ir_sym_bank_fn(sym) != NULL;
}

/* IR_VERIFY: emission-time cache/lookahead-flag tripwire (set in ir_lower_func).
   Distinct from ir_verify_func (structural IR); this asserts the register-cache
   model + one-shot flag discipline hold at each op boundary. */
static int lower_verify_on;

static int sp_rel_max(const Func *f);

/* Walk a multi-byte slot via (hl), loading/storing one byte and advancing
   to the next — except the final byte (last=1). On gbz80 a non-final byte
   uses the native post-increment `ld a,(hl+)` (12T incl. the A->reg move vs
   16T for `ld r,(hl); inc hl`, same 2 bytes); it is A-only, so it clobbers A
   (invalidate_a_cache). Gated on rs.a < 0: clobbering A is only safe when
   nothing live is cached there. */
static void load_byte_adv(FILE *out, const char *reg, int last)
{
    int is_a = (reg[0] == 'a' && reg[1] == 0);
    /* reg==a needs no guard or move: the post-increment loads straight
       into A (the intended target). reg!=a routes through A, so it both
       clobbers A (guard rs.a < 0) and pays an A->reg move. */
    if (IS_GBZ80() && !last && (is_a || L.rs.a < 0)) {
        emit(out, "ld\ta,(hl+)");
        if (!is_a) emit(out, "ld\t%s,a", reg);
        invalidate_a_cache();
    } else {
        emit(out, "ld\t%s,(hl)", reg);
        if (!last) emit(out, "inc\thl");
    }
}

/* ez80: store a register pair through HL with the native `ld (hl),rr`. Writes
   the pair's low byte at (hl) and its high byte at (hl+1), like the two byte
   stores it replaces, but leaves HL unchanged (the byte form leaves it one
   higher). Returns 0 when the pair or CPU does not qualify. */
static int ez80_store_pair(FILE *out, const char *lo, const char *hi, const char *stamp)
{
    if (!IS_EZ80() || opt_disabled("ez80-word-st")) return 0;
    const char *rr = NULL;
    if (lo[0] == 'e' && hi[0] == 'd') rr = "de";
    else if (lo[0] == 'c' && hi[0] == 'b') rr = "bc";
    else if (lo[0] == 'l' && hi[0] == 'h') rr = "hl";
    if (!rr || lo[1] || hi[1]) return 0;
    emit(out, "ld\t(hl),%s%s", rr, stamp ? stamp : "");
    return 1;
}

static void store_byte_adv(FILE *out, const char *reg, int last)
{
    int is_a = (reg[0] == 'a' && reg[1] == 0);
    if (IS_GBZ80() && !last && (is_a || L.rs.a < 0)) {
        if (!is_a) emit(out, "ld\ta,%s", reg);
        emit(out, "ld\t(hl+),a");
        if (!is_a) invalidate_a_cache();
    } else {
        emit(out, "ld\t(hl),%s", reg);
        if (!last) emit(out, "inc\thl");
    }
}

/* Store the long in BC:DE (low:high) through HL, which points at its first byte.
   Returns how far HL has moved from there: 3 after the byte chain, 2 after the
   ez80 pair stores. */
static int store_long_hl(FILE *out)
{
    if (IS_EZ80() && !opt_disabled("ez80-word-st")) {
        emit(out, "ld\t(hl),bc");
        emit(out, "inc\thl");
        emit(out, "inc\thl");
        emit(out, "ld\t(hl),de");
        return 2;
    }
    store_byte_adv(out, "c", 0);
    store_byte_adv(out, "b", 0);
    store_byte_adv(out, "e", 0);
    store_byte_adv(out, "d", 1);
    return 3;
}

/* [lea-frame-addr] Put a frame address into HL, choosing the shorter form. `canon_off` is the slot_off
   basis WITHOUT `cur_sp_adjust`, which this adds for the sp form and must not for the IX form. On ez80 in
   fp mode the address is IX-relative with a known offset (`slot_ix_off`; IX does not move), and `lea
   hl,ix+d` is 3 B against 4 and writes no flags (`add hl,sp` writes carry). `!L.cur_frameless` is required:
   fp_active is TRUE for a frameless function but there is no IX frame, so `(ix+d)` would address the caller's
   frame pointer. The ds_ixaccess vote mirrors slot_ix_off (emitting an IX-relative address is a reason to
   keep IX). Callers own their cache invalidation. Sites that hand-roll the sp pair with their own offset
   (a push they just made) must NOT route here. adr/0081. */
static void emit_frame_addr_hl(FILE *out, const Func *f, int canon_off)
{
    if (IS_EZ80() && fp_active(f) && !L.cur_frameless) {
        int ixoff = canon_off - f->frame_size;
        if (fp_offset_fits(ixoff)) {
            if (rec_counting) ds_ixaccess++;       /* mirrors slot_ix_off */
            emit(out, "lea\thl,%s%+d", frame_reg(), ixoff);
            return;
        }
    }
    emit(out, "ld\thl,%d", canon_off + L.cur_sp_adjust);
    emit(out, "add\thl,sp");
}

/* `djnz` exists on the Z80 family and Rabbits; the 8080 family and gbz80 lack it. */
static int shift_djnz_ok(void)
{
    return !IS_808x() && !IS_GBZ80() && !opt_disabled("shift-djnz");
}

/* ---- A 32-bit loop value held in DE:HL across a loop (the "DEHL region") ----
   A bit-serial CRC over a long (`x <<= 1; if (x & M) x ^= P;` in a counted loop)
   kept its long in a frame slot and paid a `pop hl; pop de` / `push de; push hl`
   around every operation. Where every op in the loop that touches the value
   works in place on registers, the value stays in DE:HL for the whole loop:
   loaded before the one unconditional branch that enters it, stored before each
   unconditional branch that leaves it, with the slot stale in between.
   Chosen once per render by dh_select (after the DE word-home pick settles);
   the structural checks there are what make DE/HL safe, so inside the region no
   residency belief is tracked: the ops that touch the value are intercepted
   (dh_shl / dh_bitop in the op files) and every other op is one that leaves
   DE and HL alone. */
struct DhState {
    int   home;     /* the width-4 vreg, -1 = no region */
    int   cnt;      /* a counter kept in B for the loop (-1 = none) */
    int   cnt_imm;  /* its start value, loaded after the value is in DE:HL */
    int   hdr;      /* the loop header's block id */
    int   n;        /* blocks */
    char *in;       /* [block id] in the loop body */
    char *pre;      /* [block id] outside, ends with the one `BR hdr` */
    int   active;   /* the block being lowered is in the region */
};
static struct DhState dh = { -1, -1, 0, -1, 0, NULL, NULL, 0 };

/* A word kept in BC by the allocator, shifted by `SHL_CXOR` in a counted loop, rides HL for
   the whole loop instead: `add hl,hl` (11 T; 2 clocks on a Rabbit) against `sla c; rl b`
   (16 T; 8 clocks). BC is copied to HL on the one edge into the loop and back on each edge
   out. Same loop shape as DhState; chosen by hw_select. */
struct HwState {
    int   home;     /* the BC-homed word vreg, -1 = no region */
    int   cnt;      /* its loop counter, kept in B for the loop (-1 = none) */
    int   cnt_imm;  /* the counter's start value, loaded after the copy into HL */
    char *in;       /* [block id] in the loop body */
    char *pre;      /* [block id] outside, ends with the one `BR hdr` */
    int   active;   /* the block being lowered is in the region */
};
static struct HwState hw = { -1, -1, 0, NULL, NULL, 0 };

/* [udiv-const] The library routines for a constant divisor, l_divu_by_K / l_divs_by_K (see
   ir_build.c build_udiv_const16). They work in AF, DE and HL only: BC, IX, IY and the alternate
   registers survive the call, which the generic helpers cannot promise. */
static int libdiv_helper(const char *name)
{
    return name && (!strncmp(name, "l_divu_by_", 10) || !strncmp(name, "l_divs_by_", 10));
}

#include "ir_lower_regcache.inc.c"
#include "ir_lower_analysis.inc.c"
#include "ir_lower_ops.inc.c"
#include "ir_lower_call.inc.c"
#include "ir_lower_cmp.inc.c"

/* ===== LRA Phase 0: op_clobbers model + IR_VERIFY cross-check =============
   Read-only classification of which physical value-registers an op's lowering
   writes, plus a verifier that parses the emitted asm and asserts the actual
   writes are a subset of the model. Inert (IR_VERIFY only); the substrate the
   live-range allocator's soundness rests on (a value in register r survives an
   op iff r is NOT in op_clobbers(op)). */

/* A register-name token (as emitted, lowercase) → value-register mask. */
static RegMask lra_reg_of(const char *t)
{
    if (!t[0]) return 0;
    if (t[0] == '(') return IR_R_MEM;                 /* (hl) (de) (nn) (ix+d) */
    if (!strcmp(t,"a"))  return IR_R_A;
    if (!strcmp(t,"f")||!strcmp(t,"af")) return IR_R_F | (t[1]=='f'?IR_R_A:0);
    if (!strcmp(t,"h")||!strcmp(t,"l")||!strcmp(t,"hl")) return IR_R_HL;
    if (!strcmp(t,"d")||!strcmp(t,"e")||!strcmp(t,"de")) return IR_R_DE;
    if (!strcmp(t,"b")||!strcmp(t,"c")||!strcmp(t,"bc")) return IR_R_BC;
    if (!strncmp(t,"ix",2)) return IR_R_IX;           /* ix ixl ixh */
    if (!strncmp(t,"iy",2)) return IR_R_IY;
    if (!strcmp(t,"sp")) return IR_R_SP;
    return 0;                                         /* immediate / label / cc */
}

/* THE asm-line decomposer — ONE parse, every effect. Replaces the former two
   parsers (lra_line_writes for the whole-reg write mask, bc_line_effect for the
   sub-register B/C liveness); only the pure token helpers lra_reg_of / bc_tok
   remain. Every consumer (ir_verify_op, IR_CLOB_VERIFY, the re-renderer's park
   sweep) goes through here. Input may be tab-prefixed (re-renderer) or
   mnemonic-first (verify) — leading whitespace is skipped so both work. */
static InstrEffects instr_effects(const char *line)
{
    InstrEffects e; memset(&e, 0, sizeof e);
    const char *p = line;
    while (*p == ' ' || *p == '\t') p++;                 /* normalise both callers */
    char m[16] = {0}; int mi = 0;
    while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r' && *p != ';' && mi < 15)
        m[mi++] = *p++;
    if (!m[0]) return e;                                 /* blank/comment: transparent */
    while (*p == ' ' || *p == '\t') p++;
    char ops[64] = {0}; int oi = 0;
    while (*p && *p != '\n' && *p != '\r' && *p != ';' && oi < 63) ops[oi++] = *p++;
    while (oi > 0 && (ops[oi-1] == ' ' || ops[oi-1] == '\t')) ops[--oi] = 0;
    /* o0 = dest (before comma), o1 = src (after comma, ws-skipped for lra_reg_of),
       src = raw comma+1 (bc_tok/park use the raw form, exactly as before). */
    char o0[64] = {0}, o1[64] = {0};
    const char *comma = strchr(ops, ',');
    const char *src = comma ? comma + 1 : "";
    if (comma) {
        int n = (int)(comma - ops); if (n > 63) n = 63;
        memcpy(o0, ops, (size_t)n);
        const char *q = src; while (*q == ' ') q++;
        int k = 0; while (*q && k < 63) o1[k++] = *q++;
    } else {
        memcpy(o0, ops, (size_t)(oi < 64 ? oi : 63));
    }

    /* A Rabbit I/O prefix (`ioi ld (n),a`) only redirects the access: the effects are the prefixed
       instruction's. */
    if (!strcmp(m,"ioi") || !strcmp(m,"ioe")) return instr_effects(ops);

    /* ---- (A) whole-reg WRITE mask (was lra_line_writes) ---- */
    RegMask w = 0;
    /* The auto-step forms are PARENTHESISED — `ld a,(hl+)`. Matching bare
       "hl+" would also claim 8085 LDHI (`ld de,hl+N`) writes HL, which it does
       not: there HL is a source. */
    if (strstr(line,"(hl+)") || strstr(line,"(hl-)")) w |= IR_R_HL;  /* gbz80 auto-step */
    if (strstr(line,"(de+)") || strstr(line,"(de-)")) w |= IR_R_DE;
    if (!strcmp(m,"ld") || !strcmp(m,"ldh"))            w |= lra_reg_of(o0);
    else if (!strcmp(m,"add")||!strcmp(m,"adc")||!strcmp(m,"sbc")) w |= lra_reg_of(o0)|IR_R_F;
    else if (!strcmp(m,"sub")) w |= (!strcmp(o0,"hl") ? (IR_R_HL|IR_R_F) : (IR_R_A|IR_R_F));
    else if (!strcmp(m,"and")||!strcmp(m,"or")||!strcmp(m,"xor")) w |= IR_R_A|IR_R_F;
    else if (!strcmp(m,"cp"))                            w |= IR_R_F;
    /* A 16-bit inc/dec leaves the flags alone on every CPU in the family. */
    else if (!strcmp(m,"inc")||!strcmp(m,"dec")) {
        int pair = !strcmp(o0,"hl")||!strcmp(o0,"de")||!strcmp(o0,"bc")
                || !strcmp(o0,"sp")||!strcmp(o0,"ix")||!strcmp(o0,"iy");
        w |= lra_reg_of(o0) | (pair ? 0 : IR_R_F);
    }
    else if (!strcmp(m,"sla")||!strcmp(m,"sra")||!strcmp(m,"srl")||!strcmp(m,"rl")
          || !strcmp(m,"rr")||!strcmp(m,"rlc")||!strcmp(m,"rrc")||!strcmp(m,"swap"))
                                                         w |= lra_reg_of(o0)|IR_R_F;
    else if (!strcmp(m,"rlca")||!strcmp(m,"rrca")||!strcmp(m,"rla")||!strcmp(m,"rra"))
                                                         w |= IR_R_A|IR_R_F;
    else if (!strcmp(m,"neg")||!strcmp(m,"cpl"))         w |= IR_R_A|IR_R_F;
    else if (!strcmp(m,"bit")||!strcmp(m,"set")||!strcmp(m,"res")) w |= (m[0]=='b'?IR_R_F:lra_reg_of(o1));
    else if (!strcmp(m,"ex"))                            w |= lra_reg_of(o0)|lra_reg_of(o1);
    else if (!strcmp(m,"exx"))                           w |= IR_R_HL|IR_R_DE|IR_R_BC;
    else if (!strcmp(m,"push"))                          w |= IR_R_SP|IR_R_MEM;
    else if (!strcmp(m,"pop"))                           w |= lra_reg_of(o0)|IR_R_SP;
    else if (!strcmp(m,"call")||!strcmp(m,"rst")) {
        /* the 16-bit shift helpers only: the _dehl ones count in B */
        int bc_clean = (strstr(o0,"l_asr")||strstr(o0,"l_lsr")||strstr(o0,"l_lsl"))
                       && !strstr(o0,"_dehl");
        w |= IR_R_A|IR_R_HL|IR_R_DE|IR_R_F|IR_R_MEM | (bc_clean ? 0 : IR_R_BC);
    }
    else if (!strcmp(m,"djnz"))                          w |= IR_R_BC|IR_R_F;
    else if (!strcmp(m,"mlt"))                           w |= lra_reg_of(o0);
    /* eZ80 `lea rr,ii` / `lea rr,(ii+d)`: a register copy — it writes the
       destination pair only (an unknown line would drop the DE value belief
       that a word DE home relies on). */
    else if (!strcmp(m,"lea"))                           w |= lra_reg_of(o0);
    /* kc160 `mul de,hl`: DEHL = DE*HL, so HL (low half) is written as well. */
    else if (!strcmp(m,"mul")||!strcmp(m,"muls"))        w |= lra_reg_of(o0)|lra_reg_of(o1)|IR_R_F;
    /* r800 `muluw hl,de`: DEHL = HL*DE - writes HL (low) and DE (high),
       reads HL and DE. */
    else if (!strcmp(m,"muluw"))                         w |= IR_R_HL|IR_R_DE|IR_R_F;
    else if (!strcmp(m,"div")||!strcmp(m,"divu")||!strcmp(m,"divs")) w |= lra_reg_of(o0)|IR_R_A|IR_R_F;
    else if (!strcmp(m,"ldi")||!strcmp(m,"ldd")||!strcmp(m,"ldir")||!strcmp(m,"lddr"))
                                                         w |= IR_R_HL|IR_R_DE|IR_R_BC|IR_R_MEM|IR_R_F;
    else if (!strcmp(m,"scf")||!strcmp(m,"ccf"))         w |= IR_R_F;
    /* Port I/O: an OUT writes no register, an IN writes its destination (and the flags for the (c) forms
       and in0). Unmodelled, these read as "may write everything" and cancelled hl-pin in loops doing
       port I/O. */
    else if (!strcmp(m,"out") || !strcmp(m,"out0"))      { /* no register written */ }
    else if (!strcmp(m,"in"))                            w |= lra_reg_of(o0) | (strcmp(o1,"(c)") ? 0 : IR_R_F);
    else if (!strcmp(m,"in0"))                           w |= lra_reg_of(o0) | IR_R_F;
    /* Rabbit: `bool hl` sets HL to 0 or 1; `ipset n` / `ipres` change the interrupt priority only. */
    else if (!strcmp(m,"bool"))                          w |= lra_reg_of(o0) | IR_R_F;
    else if (!strcmp(m,"ipset") || !strcmp(m,"ipres"))   { /* no register written */ }
    /* Z80N: the barrel shifts write DE (flags untouched); swapnib writes A. */
    else if (!strcmp(m,"bsla")||!strcmp(m,"bsra")||!strcmp(m,"bsrl")||!strcmp(m,"bsrf")||!strcmp(m,"brlc"))
                                                         w |= IR_R_DE;
    else if (!strcmp(m,"swapnib"))                       w |= IR_R_A;
    else if (!strcmp(m,"ret")||!strcmp(m,"jp")||!strcmp(m,"jr")||!strcmp(m,"nop")
          || !strcmp(m,"di")||!strcmp(m,"ei")||!strcmp(m,"halt")||!strcmp(m,"reti")
          || !strcmp(m,"retn")) { /* control/none */ }
    else                                                 e.unknown = 1;
    e.writes = w;

    /* ---- (B) value-change refinements ---- */
    if ((!strcmp(m,"or")||!strcmp(m,"and")) && !strcmp(o0,"a")) e.self_pres |= IR_R_A;
    if (!strcmp(m,"inc")||!strcmp(m,"dec"))                     e.stepped   |= lra_reg_of(o0);
    if (!strcmp(m,"exx"))                                       e.swapped   |= IR_R_HL|IR_R_DE|IR_R_BC;
    else if (!strcmp(m,"ex") && strstr(ops,"de") && strstr(ops,"hl") && !strstr(ops,"(sp)"))
        e.swapped |= IR_R_HL|IR_R_DE;

    /* ---- (C) sub-register B/C + park/boundary/call (was bc_line_effect) ---- */
    /* Directives carry text operands (paths, symbols) — never registers; a bare
       `c` in "foo.c" must NOT read as reg C (else a park stays live over C_LINE). */
    if (!strcmp(m,"C_LINE") || !strncmp(m,"def",3) || !strcmp(m,"GLOBAL")
        || !strcmp(m,"SECTION") || !strcmp(m,"MODULE") || !strcmp(m,"LSTON")
        || !strcmp(m,"LSTOFF"))
        return e;
    /* A CONDITIONAL `ret` (o0 holds the cc) is NOT a boundary — the not-taken
       path stays in the function, so BC liveness must survive it. is_call is the
       conservative "successor may read BC"; treating it as a boundary would let
       filter_dead_bc_parks drop a park the fall-through still consumes. */
    if (!strcmp(m,"ret") && o0[0]) { e.is_call = 1;
                                     e.d_read = e.e_read = xline_ret_reads_de();
                                     return e; }
    if (!strcmp(m,"ret")||!strcmp(m,"reti")||!strcmp(m,"retn")) {
        /* is_boundary says BC is dead at exit. DE is dead there too UNLESS
           this function returns in DE — the DE:HL long/float ABI, or a
           __sdcccall(1) 2-byte return. The flag stays BC-only and D/E are
           answered separately, so no consumer can inherit the BC rule.
           [de-ret]: xline_ret_reads_de() is the per-function answer. */
        e.is_boundary = 1; e.d_read = e.e_read = xline_ret_reads_de(); return e;
    }
    if (!strcmp(m,"jp")||!strcmp(m,"jr")||!strcmp(m,"djnz")||!strcmp(m,"call")||!strcmp(m,"rst")) {
        /* A successor may read DE, and an argument ABI can pass one in it, so a
           call READS DE even though the callee also clobbers it — UNLESS the
           emitter proved this target takes nothing there ([de-call]). A branch
           stays a reader here; [de-flow] answers those from its fixpoint. */
        e.is_call = 1;
        e.d_read = e.e_read = !xline_call_de_clean(line);
        return e;
    }
    if (!strcmp(m,"exx")) { e.b_read = e.c_read = 1; e.d_read = e.e_read = 1; return e; }
    if (!strcmp(m,"ldir")||!strcmp(m,"lddr")||!strcmp(m,"ldi")||!strcmp(m,"ldd")
        ||!strcmp(m,"cpir")||!strcmp(m,"cpdr")||!strcmp(m,"cpi")||!strcmp(m,"cpd")) {
        e.b_read = e.c_read = 1; e.d_read = e.e_read = 1; return e;
    }
    if (!strcmp(m,"ld")) {
        /* D/E up front: every branch below returns, so both pairs are settled in
           one place. A write is only recorded where the WHOLE half is replaced;
           an auto-stepping `(de+)` reads before it writes, so the generic arm
           marks it read and the park stays. */
        if (!strcmp(o0,"de") || !strcmp(o0,"d") || !strcmp(o0,"e")) {
            if (o0[0] == 'd' && !o0[1]) e.d_write = 1;
            else if (o0[0] == 'e')      e.e_write = 1;
            else                        e.d_write = e.e_write = 1;
            e.d_read = bc_tok(src,"d")||bc_tok(src,"de");
            e.e_read = bc_tok(src,"e")||bc_tok(src,"de");
        } else {
            e.d_read = bc_tok(ops,"d")||bc_tok(ops,"de");
            e.e_read = bc_tok(ops,"e")||bc_tok(ops,"de");
        }
        if (!strcmp(o0,"bc")) {
            e.b_write = e.c_write = 1;
            e.b_read = bc_tok(src,"b")||bc_tok(src,"bc");
            e.c_read = bc_tok(src,"c")||bc_tok(src,"bc");
            if (!strcmp(src,"hl")) e.park = 1;
            return e;
        }
        if (!strcmp(o0,"b")) { e.b_write = 1; e.b_read = bc_tok(src,"b")||bc_tok(src,"bc");
                               e.c_read = bc_tok(src,"c")||bc_tok(src,"bc"); return e; }
        if (!strcmp(o0,"c")) { e.c_write = 1; e.c_read = bc_tok(src,"c")||bc_tok(src,"bc");
                               e.b_read = bc_tok(src,"b")||bc_tok(src,"bc"); return e; }
        e.b_read = bc_tok(ops,"b")||bc_tok(ops,"bc");
        e.c_read = bc_tok(ops,"c")||bc_tok(ops,"bc");
        return e;
    }
    if (!strcmp(m,"pop")) {
        if (!strcmp(ops,"bc")) e.b_write = e.c_write = 1;
        if (!strcmp(ops,"de")) e.d_write = e.e_write = 1;
        return e;
    }
    e.b_read = bc_tok(ops,"b")||bc_tok(ops,"bc");
    e.c_read = bc_tok(ops,"c")||bc_tok(ops,"bc");
    /* `ex de,hl`, `add hl,de`, `push de`, `ld (hl),e`, `sub e` … all land here and
       count as reads. `ex`/`add` also WRITE DE, but read-only is the conservative
       side: it keeps the park. */
    e.d_read = bc_tok(ops,"d")||bc_tok(ops,"de");
    e.e_read = bc_tok(ops,"e")||bc_tok(ops,"de");
    return e;
}

/* A vreg's physical register as a mask (its result-home). Byte halves map to
   their pair; SPILL/none → 0 (the value's home is memory, written via HL/MEM). */
RegMask phys_regmask(const Func *f, int v)
{
    if (v < 0 || !f->vreg_to_phys) return 0;
    switch (ir_home_assigned(f, v)) {
    case IR_PR_A:                 return IR_R_A;
    case IR_PR_HL:                return IR_R_HL;
    case IR_PR_DE: case IR_PR_E: case IR_PR_D: return IR_R_DE;
    case IR_PR_BC: case IR_PR_C: case IR_PR_B: return IR_R_BC;
    case IR_PR_DEHL:              return IR_R_HL|IR_R_DE;
    case IR_PR_IX: case IR_PR_IXL: case IR_PR_IXH: return IR_R_IX;
    case IR_PR_IY: case IR_PR_IYL: case IR_PR_IYH: return IR_R_IY;
    case IR_PR_HL_ALT:            return IR_R_HL_ALT;
    default:                      return 0;
    }
}

/* Helper clobber table (PRESERVE_REGS Track B): the `l_` runtime helpers AUDITED (libsrc/l, libsrc/math
   asm) to use neither IX/IY nor the alt bank, so a value homed in IX/IY/BC'/DE'/HL' survives the call.
   CONSERVATIVE: an unlisted helper falls through to IR_R_ALL, so an omission costs residency, never
   correctness, while a wrong INCLUSION is a silent miscompile. Add a name only after confirming its asm
   (all CPU variants) is index+alt clean. Long/i64/float/far/fnptr helpers (l_long_*, l_i64_*, l_f*, lp_*,
   l_setix/iy, l_jpix/iy) use the index registers and must never be listed. */
static int helper_preserves_index_alt(const char *name)
{
    static const char *const clean[] = {
        /* multiplies (16x16, narrowing 16x16->32) */
        "l_mult", "l_mult_u", "l_mulu_32_16x16",
        /* divides / modulo (16-bit) */
        "l_div", "l_div_u", "l_divu_16_16x8",
        /* shifts (BC-clean-by-contract shift family; asr verified, lsr/lsl same) */
        "l_asr", "l_lsr", "l_lsl",
        /* unary */
        "l_neg", "l_abs",
        /* in-memory 32-bit step: only HL, A and the flags (l_long_inc_mhl.asm) */
        "l_long_inc_mhl", "l_long_dec_mhl",
    };
    for (size_t i = 0; i < sizeof clean / sizeof clean[0]; i++)
        if (!strcmp(name, clean[i])) return 1;
    return 0;
}

/* The model: registers op's lowering may clobber (value regs only; SP/MEM are
   stack/memory bookkeeping, checked separately). First cut — refined against
   the IR_VERIFY log. Under-approx is caught by the verifier; over-approx is
   sound but costs residency. */
RegMask op_clobbers(const Func *f, const Op *op)
{
    int dw = (op->dst >= 0 && op->dst < f->n_vregs) ? f->vregs[op->dst].width : 0;
    /* Width of the WIDEST operand, not just the dst: a 32-bit compare/store has
       a width-2 (bool) dst but width-4 operands, and its lowering uses the DEHL
       helpers + BC (and cleans a pushed long via `pop bc`). */
    int ow = dw;
    for (int s = 0; s < 2; s++)
        if (op->src[s] >= 0 && op->src[s] < f->n_vregs
            && f->vregs[op->src[s]].width > ow) ow = f->vregs[op->src[s]].width;
    RegMask wide = (ow >= 4) ? (IR_R_HL|IR_R_DE|IR_R_BC) : 0;   /* DEHL/i64 helpers use BC */
    RegMask dst  = phys_regmask(f, op->dst);                    /* result home */
    /* An operand's register can itself be written: an aliased two-address ALU
       (dst=src0) and — crucially — a `*p++` deref that steps its pointer
       operand (`inc bc` when p is BC-homed). Folding operand homes in keeps the
       model precise there without blanket-pessimising BC on plain loads. */
    RegMask ops = phys_regmask(f, op->src[0]) | phys_regmask(f, op->src[1])
                | (op->mem.kind == IR_MEM_VREG ? phys_regmask(f, op->mem.base) : 0);
    switch (op->kind) {
    case IR_NOP: case IR_BR: case IR_PHI:
        return 0;
    case IR_HCALL:
        /* The constant-divide library routines work in HL, DE and A only. */
        if (op->hcall && libdiv_helper(op->hcall->name))
            return IR_R_HL | IR_R_DE | IR_R_A | IR_R_F;
        /* Helper clobber table (PRESERVE_REGS Track B): the audited integer
           word/byte arithmetic helpers touch neither the index registers nor
           the alt bank (verified against libsrc/l asm), so they PRESERVE IX/IY/
           BC'/DE'/HL' — only the main bank + flags + memory are clobbered. That
           lets an IX/IY/alt-bank home survive the call. Unknown/long/float/i64/
           far helpers stay conservative (IR_R_ALL). */
        if (op->hcall && op->hcall->name && helper_preserves_index_alt(op->hcall->name))
            return IR_R_HL | IR_R_DE | IR_R_BC | IR_R_A | IR_R_F | IR_R_MEM;
        return IR_R_ALL;
    case IR_CALL:
        /* 5b: IX/IY are callee-saved. A DIRECT call to a known function preserves both: every 80cc function does
           (fp mode saves IX as the frame pointer; sp mode via frame_has_saved_ix/iy), and so does the callable
           library (far routines, float libs, qsort/bsearch). The only IY clobberers are ZX-Spectrum-specific
           and run under --reserve-regs-iy. So a value in IX or IY survives a direct call; INDIRECT calls have an
           unknown target and stay conservative. */
        /* __preserves_regs(...) on the callee removes those register pairs
           from the clobber set (op->call->preserved; 0 when unannotated), so
           a value stays resident across the call — e.g. a pointer kept in BC
           across intrinsic_swap_endian (declared __preserves_regs(b,c)). */
        if (op->call && op->call->fnptr_vreg < 0)
            return (IR_R_ALL & ~IR_R_IY & ~IR_R_IX) & ~op->call->preserved;
        return IR_R_ALL;
    case IR_PUSH_ARG:
        /* Loads the value into HL/DEHL and pushes it; an index register is read
           (push ix/iy; pop hl) but never written, so a home there survives. */
        if (!opt_disabled("push-idx-keep") && (op->from_byte || ir_iy_home_available(f)))
            return IR_R_ALL & ~IR_R_IX & ~IR_R_IY;
        return IR_R_ALL;
    case IR_ASM:
    case IR_PUSH_STRUCT: case IR_RET: case IR_MEMSET:
    case IR_MEMCPY:
        return IR_R_ALL;               /* opaque: helper call / whole-reg-set */
    /* Table dispatch is NOT opaque. gen_switch emits only the l_case /
       l_long_case / l_i64_case call, and all three walk the table through
       HL/DE/BC/A — verified against libsrc/l/sccz80/9-common/l_case.asm,
       .../i32/l_long_case.asm and the gbz80 variant, none of which names an
       index register. So an IX/IY home survives a switch. */
    case IR_SWITCH:
        return IR_R_ALL & ~IR_R_IX & ~IR_R_IY;
    case IR_CRITICAL_ENTER:
    case IR_CRITICAL_LEAVE:
        /* di/ei and ipset/ipres write no general register. l_push_di and
           l_pop_ei rewrite AF, and the 8085 bodies also rewrite BC.
           Both restore HL and DE. IX and IY are not written. */
        if (IS_RABBIT() || !CPU_HAS_DI_SAVE()) return 0;
        return IR_R_A | IR_R_F | IR_R_BC;
    /* The wide-accumulator helpers DO destroy IX (mm48_fpmul pops the return address into IX and runs `add
       ix,sp`, which is why such a function is flagged uses_acc and addresses sp-relative). IY survives: across
       every acc backend nothing writes IY, the two float routines that use it bracket it with push/pop, and
       80cc's own gen_acc_* emit only `call` and `ld`. So only IX must be given up. */
    case IR_ACC_UNOP: case IR_ACC_BINOP: case IR_ACC_CMP:
        return IR_R_ALL & ~IR_R_IY;
    case IR_MUL:
        return IR_R_HL|IR_R_DE|IR_R_BC|IR_R_A|IR_R_F;
    case IR_SHL: case IR_SHR:
        /* z80n stages the shift count into B for `bsrl/bsra de,b`. */
        return IR_R_HL|IR_R_DE|IR_R_A|IR_R_F|wide|dst|ops
             | (IS_Z80N() ? IR_R_BC : 0);
    case IR_CMP_EQ: case IR_CMP_NE:
    case IR_CMP_LT: case IR_CMP_LE: case IR_CMP_GT: case IR_CMP_GE:
    case IR_CMP_ULT: case IR_CMP_ULE: case IR_CMP_UGT: case IR_CMP_UGE:
        /* 8085 word compares stage an operand into BC (`ld c,e; ld b,d`). */
        return IR_R_HL|IR_R_DE|IR_R_A|IR_R_F|wide|dst|ops
             | (IS_8085() ? IR_R_BC : 0);
    /* NB IR_SUB deliberately does NOT claim BC on 8085, unlike the compares
       above: the 8085 DSUB staging (`ld bc,de; sub hl,bc`, gen_sub) buys 3
       bytes and 6 cycles per subtract, but declaring BC clobbered here costs
       every BC home that spans a subtract — measured at +3.19% ticks on
       predbench and +0.69% on divbench against ~1.3M cycles of wins
       elsewhere, a net loss. gen_sub earns BC per function instead
       (func_has_bc_home). */
    default:
        /* Everything else — loads/materialise/MOV/ALU/compare/conv/shift/store:
           HL workhorse + A scratch + DE (operand staging / `ex de,hl` word
           commit) + flags + result home + operand homes; wide (DEHL) uses BC. */
        return IR_R_HL|IR_R_DE|IR_R_A|IR_R_F|wide|dst|ops;
    }
}

/* [IR_HOME_SLOT_VERIFY] Inert allocator/lowerer coherence check. A normal pair home is slotless, so a
   pair-homed value that still has a stack slot is a transitional/ranged shape with both a register belief
   and a memory copy; if an unrelated op clobbers the pair while the value is live, a later reload can read
   a stale slot (the hist_pass hang). Checks the FINAL allocation, after any deferred general-DE home formed
   or reverted. A verifier, not a veto (op_clobbers is conservative); a home definition is excluded, as it
   establishes the value and owns the canonical copy. */
static int home_slot_verify_enabled(void)
{
    return getenv("IR_HOME_SLOT_VERIFY") != NULL;
}

/* ---- B4 recoverability verifier state (per function, final render) ---- */
static int   rec_on = -1;         /* -1 = unqueried; 0/1/2 = off/on/verbose */
static int  *rec_reg;             /* per-vreg: uses recovered from a register */
static int  *rec_slot;            /* per-vreg: uses recovered from a slot */
static int  *rec_remat;           /* per-vreg: uses rematerialised */
static int   rec_nv;              /* size of the above (this function) */
static int   rec_counting;        /* 1 while a final render is instrumented */

/* Frame-slot use accounting (shared by dead-store and IR_DEADFRAME).
   rec_slotuse[v] counts genuine frame-slot accesses emitted for v (hooked in
   slot_off/slot_ix_off — the two chokepoints every frame-slot load/store passes
   through; stack transients and cache hits don't). A SPILL vreg with a slot but
   rec_slotuse==0 is a DEAD slot (served entirely from registers/push-pop/remat);
   an all-dead frame is dropped frameless (IR_DEADFRAME). Sound: over-counts from
   non-emit slot_off checks → never falsely dead. */
static int  *rec_slotuse;
/* [dead-store, inert] rec_slotwrite[v] counts frame-slot WRITES of v — the
   subset of rec_slotuse[v] emitted by the store functions (store_a_byte/
   store_hl, via note_slot_write). Then reads = rec_slotuse - rec_slotwrite. A
   spill vreg WRITTEN but never READ (rec_slotwrite>0, reads==0) is a dead store:
   its value is served from a register for every use, so the store is redundant.
   Discipline (like the lazy-spill hooks): note_slot_write must be PRECISE — a
   missed write site only over-counts reads → a live-looking slot → conservative
   (store kept). Never over-count writes. */
static int  *rec_slotwrite;
/* [IR_HOME_SLOT_VERIFY] Per-vreg coherence bit for a pair home that also has a
   slot.  A definition makes the slot stale until one of the normal store
   helpers writes it.  The actual-emission verifier reports only a subsequent
   destructive home clobber while this bit is set. */
static char *home_slot_dirty;
static int   home_slot_dirty_nv;
/* [IR_WIDENOSLOT, inert probe] Def accounting for width-4 SPILL vregs whose DEHL result never goes through
   slot_off (cache_dehl_no_spill, emit_dehl_stack_push), so rec_slotuse stays 0 for reasons rec_end's
   width<=2 trust gate cannot tell from an untracked path. rec_wide_defs[v] counts store_dehl_finalize calls;
   rec_wide_noslot[v] the subset that took a no-slot path. defs==noslot is the trustable case that rec_end
   currently refuses for any width>2 vreg. */
static int  *rec_wide_defs;
static int  *rec_wide_noslot;
/* [IR_FRAMEPROBE, inert] Frame-traffic census. rec_fh_red[v] counts REDUNDANT
   slot reads of v: a read in the same call-free region as an earlier read of v
   with no intervening write. That is the residency opportunity — a value the
   lowerer re-fetched when it could have kept it in a register — as distinct
   from a first read (unavoidable) or a read after a call (the register would
   have been clobbered anyway). rec_fh_seen[v] is the per-region latch, cleared
   at every call/hcall/asm and BB boundary by frameprobe_region_break(). */
static int  *rec_fh_red;
static char *rec_fh_seen;
static int   frameprobe_on(void)
{ static int c = -1; if (c < 0) c = getenv("IR_FRAMEPROBE") ? 1 : 0; return c; }
/* [dead-slot-drop] A register-passed argument (fastcall) whose home is a
   register and whose slot the render only wrote (the entry store) and never
   read. Needs the per-vreg counts of the last render. */
static int  *rec_slotuse, *rec_slotwrite;
static int   rec_nv;
static int regarg_slot_unread(const Func *f, int v, int fs)
{
    if (!rec_slotuse || !rec_slotwrite || v >= rec_nv || !f->vreg_spill_slot) return 0;
    if (!ir_is_reg_arg(f, v)) return 0;
    if (!f->vreg_to_phys) return 0;
    if (f->vregs[v].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE | IR_VREG_CALL_SPLIT))
        return 0;
    int off = f->vreg_spill_slot[v];
    if (off < 0 || off >= fs) return 0;
    if (f->vregs[v].width != 2) return 0;
    /* A spilled one pushed at entry (__z88dk_fastcall(1)) whose slot the body
       never touched: it can stay in the register it arrived in. */
    if (ir_home_assigned(f, v) == IR_PR_SPILL)
        return (f->vregs[v].flags & IR_VREG_AUTOPUSH) && L.fc1_fast
            && rec_slotuse[v] == 0 && !opt_disabled("fastcall1-noslot");
    return rec_slotuse[v] - rec_slotwrite[v] == 0;
}
static int   ds_dead[512];
static int   ds_ndead;

static int rec_enabled(void)
{
    if (rec_on < 0) {
        const char *e = getenv("IR_REC_VERIFY");
        rec_on = e ? (e[0] == '2' ? 2 : (e[0] ? 1 : 0)) : 0;
    }
    return rec_on;
}

/* Width-2 half of dead-store (dead call-result / word slot stores). */

/* [dead-store-share] Block a dead store only when a byte-sharing reader never
   writes its own slot (the channel shape), instead of on any sharing reader at
   all. Evidence: adr/0041.

   Careful with the predicate: "reads a slot it never wrote" is NOT
   `rec_slotwrite == 0`. See the marking site — a MULTI-DEF reader can have one
   def that stores and another that rides a register, and the first version of
   this shipped that way and miscompiled emu.c. */


static void rec_reset(void)
{
    free(rec_reg); free(rec_slot); free(rec_remat); free(rec_slotuse);
    free(rec_slotwrite); free(rec_fh_red); free(rec_fh_seen);
    free(rec_fh_bytes); free(rec_fh_redbytes);
    free(home_slot_dirty);
    free(rec_wide_defs); free(rec_wide_noslot);
    rec_fh_bytes = rec_fh_redbytes = NULL; fh_cur_v = -1; fh_cur_red = 0; fh_nv = 0;
    rec_reg = rec_slot = rec_remat = rec_slotuse = rec_slotwrite = NULL;
    rec_fh_red = NULL; rec_fh_seen = NULL;
    home_slot_dirty = NULL; home_slot_dirty_nv = 0;
    rec_wide_defs = rec_wide_noslot = NULL;
    rec_nv = 0; rec_counting = 0;
}

/* Begin instrumenting a function's FINAL render. Skips lazy-spill's scratch
   pass 1 (L.ss_phase==1) so each value is counted exactly once. */
static void rec_begin(const Func *f)
{
    rec_reset();
    ds_ixaccess = 0;                  /* [#13] per-render (ix+-d)-access count */
    if (L.ss_phase == 1 || f->n_vregs <= 0)
        return;
    rec_nv = f->n_vregs;
    rec_reg   = calloc((size_t)rec_nv, sizeof(int));
    rec_slot  = calloc((size_t)rec_nv, sizeof(int));
    rec_remat = calloc((size_t)rec_nv, sizeof(int));
    rec_slotuse = calloc((size_t)rec_nv, sizeof(int));
    rec_slotwrite = calloc((size_t)rec_nv, sizeof(int));
    rec_fh_red    = calloc((size_t)rec_nv, sizeof(int));
    rec_fh_seen   = calloc((size_t)rec_nv, 1);
    rec_fh_bytes    = calloc((size_t)rec_nv, sizeof(int));
    rec_fh_redbytes = calloc((size_t)rec_nv, sizeof(int));
    home_slot_dirty  = calloc((size_t)rec_nv, 1);
    home_slot_dirty_nv = rec_nv;
    fh_nv = rec_nv;
    rec_wide_defs   = calloc((size_t)rec_nv, sizeof(int));
    rec_wide_noslot = calloc((size_t)rec_nv, sizeof(int));
    if (!rec_reg || !rec_slot || !rec_remat || !rec_slotuse || !rec_slotwrite
        || !home_slot_dirty || !rec_wide_defs || !rec_wide_noslot) {
        rec_reset(); return; }
    rec_counting = 1;
}

/* [IR_WIDENOSLOT probe] v just had a width-4 DEHL result finalized via
   store_dehl_finalize, regardless of which of its three paths fired. */
static void note_wide_def(int v)
{
    if (!rec_counting || v < 0 || v >= rec_nv || !rec_wide_defs) return;
    rec_wide_defs[v]++;
}

/* [IR_WIDENOSLOT probe] v's DEHL result was finalized via one of the two
   paths that never call slot_off (cache_dehl_no_spill / emit_dehl_stack_push),
   including the lazy-spill fast path inside store_dehl_cached that also
   routes through cache_dehl_no_spill. */
static void note_wide_noslot(int v)
{
    if (!rec_counting || v < 0 || v >= rec_nv || !rec_wide_noslot) return;
    rec_wide_noslot[v]++;
}

/* A four-byte value that took a no-slot path (pushed or left in DEHL) and whose
   slot the render never accessed. The definitions are not all counted by one
   path (a call result is noted as a no-slot value without a definition), so the
   counts are not compared: the drop is checked by its re-render, which puts the
   slots back if one is reached after all. */
static int wide_slot_untouched(int v, int w)
{
    return w == 4 && !dsd_narrow_only && rec_wide_noslot
        && rec_wide_noslot[v] > 0 && !opt_disabled("dead-slot-wide");
}

/* Record a genuine frame-slot access emitted for v (called from slot_off /
   slot_ix_off). Guarded by rec_counting so only the final render counts. When
   the WRITE context is active (slot_write_ctx, set for the whole body of a store
   function) the access is ALSO a write — so every slot_off inside a store (the
   actual store AND its non-emit guard checks like `slot_off()<0`) is attributed
   to the write, leaving rec_slotuse - rec_slotwrite = the true READ count. */

static void note_slot_use(int v)
{
    if (bpk_home && v >= 0 && bpk_home[v]) { bpk_home[v] = 2; bpk_viol = 1; }
    if (ssr_read && (L.ss_phase == 1 || L.ss_phase == 2) && v >= 0
        && v < ssr_f->n_vregs && L.ss_cur_g >= 0 && L.ss_cur_g < ssr_nops) {
        int off = (ssr_f->vregs[v].flags & IR_VREG_PARAM_IN_PLACE)
                ? -1 : ssr_f->vreg_spill_slot[v];
        int w = ssr_f->vregs[v].width > 0 ? ssr_f->vregs[v].width : 2;
        if (off >= 0) {
            int *r = &ssr_read[L.ss_cur_g * SSR_K * 2], k = 0;
            while (k < SSR_K && r[2 * k + 1] && !(r[2 * k] == off && r[2 * k + 1] == w)) k++;
            if (k == SSR_K) ssr_bail = 1;
            else { r[2 * k] = off; r[2 * k + 1] = w; }
        }
    }
    /* Only the instrumented final render counts: the lazy-spill pass before it
       is thrown away, and still emits the stores its analysis later drops. */
    if (rec_counting && dsd_drop && v >= 0 && v < dsd_drop_nv && dsd_drop[v])
        dsd_viol = 1;
    if (!rec_counting || v < 0 || v >= rec_nv || !rec_slotuse) return;
    rec_slotuse[v]++;
    if (slot_write_ctx && rec_slotwrite) rec_slotwrite[v]++;
    if (slot_write_ctx && home_slot_dirty && v < home_slot_dirty_nv)
        home_slot_dirty[v] = 0;
    /* Was v ALREADY read in this call-free region? That, and only that, makes
       THIS read redundant — sample the latch BEFORE updating it. (Testing
       rec_fh_red[v] > 0 instead means "v was ever redundant", which wrongly
       tags every later read, including the first one in a fresh region.) */
    int was_seen = rec_fh_seen ? rec_fh_seen[v] : 0;
    if (rec_fh_seen && rec_fh_red) {
        if (slot_write_ctx) rec_fh_seen[v] = 0;      /* write refreshes the slot */
        else { if (was_seen) rec_fh_red[v]++; rec_fh_seen[v] = 1; }
    }
    /* Hand the emit site the attribution for whatever instruction follows. */
    fh_cur_v   = v;
    fh_cur_red = (!slot_write_ctx && was_seen) ? 1 : 0;
}

/* A call / asm clobbers the register file, so a reload after it is NOT
   redundant — reset the latches. Also called at each BB boundary. */
static void frameprobe_region_break(void)
{
    if (rec_fh_seen && rec_nv > 0) memset(rec_fh_seen, 0, (size_t)rec_nv);
}

static void rec_note(int bucket, int v)
{
    if (!rec_counting || v < 0 || v >= rec_nv) return;
    switch (bucket) {
    case REC_REG:   rec_reg[v]++;   break;
    case REC_SLOT:  rec_slot[v]++;  break;
    case REC_REMAT: rec_remat[v]++; break;
    }
}

/* A register-homed value was read with no register, no slot, no remat — the
   home is unrealizable. require_slot already aborts on this; log it first so a
   corpus run names the (function,value). Expect ZERO on the current corpus. */
static void rec_note_violation(const Func *f, int v)
{
    if (!rec_enabled()) return;
    PhysReg pr = (f->vreg_to_phys && v >= 0 && v < f->n_vregs)
        ? ir_home_assigned(f, v) : IR_PR_SPILL;
    fprintf(stderr, "IR_REC VIOLATION: %s v%d homed in %s (w=%d) unrealizable "
            "— read with no register, no slot, no remat\n",
            f->fn ? ir_sym_name(f->fn) : "?", v, ir_phys_name(pr),
            (v >= 0 && v < f->n_vregs) ? f->vregs[v].width : -1);
}

/* [dead-store] The render's read/write split lists byte spills written but never read (ds_dead,
   reset at the top of each rec_end); the driver marks them IR_VREG_DEAD_SPILL, drops the slots and
   re-lowers, so the value rides A to its readers.

   End of the final render: emit the per-function recovery distribution. One
   REG-homed value whose uses are ALL slot/remat (rec_reg==0) means the home
   register is never actually read — a home the ranger should not have kept.
   Reported as a "cold home" note (not a miscompile). */
static void rec_end(const Func *f)
{
    L.frame_fully_dead = 0;
    ds_ndead = 0;                    /* [dead-store] per-fn dead-spill list reset */
    ds_last_framed = frame_has_saved_fp(f);   /* [#13] */
    free(bpk_use); free(bpk_wr); bpk_use = bpk_wr = NULL;
    if (rec_counting && rec_slotuse && rec_slotwrite && rec_nv >= f->n_vregs) {
        size_t sz = (size_t)(f->n_vregs > 0 ? f->n_vregs : 1) * sizeof(int);
        bpk_use = malloc(sz); bpk_wr = malloc(sz);
        if (bpk_use && bpk_wr) { memcpy(bpk_use, rec_slotuse, sz); memcpy(bpk_wr, rec_slotwrite, sz); }
    }
    if (!rec_counting) { rec_reset(); return; }
    /* Stop counting BEFORE the reports: our own slot_off() calls below must not
       self-increment rec_slotuse. */
    rec_counting = 0;
    if (rec_enabled()) {
        int homed = 0, ureg = 0, uslot = 0, uremat = 0, cold = 0;
        for (int v = 0; v < rec_nv && v < f->n_vregs; v++) {
            int total = rec_reg[v] + rec_slot[v] + rec_remat[v];
            if (!total) continue;
            int is_homed = ir_home_assigned(f, v) != IR_PR_SPILL;
            if (!is_homed) continue;
            homed++; ureg += rec_reg[v]; uslot += rec_slot[v]; uremat += rec_remat[v];
            if (rec_reg[v] == 0) cold++;
            if (rec_on >= 2)
                fprintf(stderr, "IR_REC:   v%d[%s] reg=%d slot=%d remat=%d%s\n",
                        v, ir_phys_name(ir_home_assigned(f, v)),
                        rec_reg[v], rec_slot[v], rec_remat[v],
                        rec_reg[v] == 0 ? "  COLD-HOME" : "");
        }
        if (homed)
            fprintf(stderr, "IR_REC: %s homed=%d uses reg=%d slot=%d remat=%d "
                    "cold-homes=%d\n",
                    f->fn ? ir_sym_name(f->fn) : "?", homed, ureg, uslot, uremat,
                    cold);
    }
    /* [IR_WIDENOSLOT, inert probe] For every width>2 SPILL vreg with a slot,
       report whether EVERY def went through a no-slot path (rec_wide_defs ==
       rec_wide_noslot > 0) — the narrow, auditable trust condition that could
       replace rec_end's blanket "w<=2" distrust below. Prints regardless of
       rec_slotuse, so TRUST=yes rows where rec_slotuse[v]>0 mean some OTHER
       (untracked) path also touched the slot — a real counterexample to the
       "every def is no-slot ⇒ slot is dead" hypothesis, and worth knowing
       about before trusting this class. */
    if (getenv("IR_WIDENOSLOT") && f->vreg_spill_slot && rec_wide_defs)
        for (int v = 0; v < rec_nv && v < f->n_vregs; v++) {
            int off = f->vreg_spill_slot[v];
            if (off < 0) continue;
            int w = f->vregs[v].width;
            if (w <= 2) continue;
            if (!rec_wide_defs[v] && !rec_slotuse[v]) continue;  /* v never defined/used here */
            int trust = rec_wide_defs[v] > 0 && rec_wide_defs[v] == rec_wide_noslot[v];
            fprintf(stderr, "WIDENOSLOT %-16s v%-4d width=%d off=%d wide_defs=%d "
                    "wide_noslot=%d slotuse=%d TRUST=%s%s\n",
                    f->fn ? ir_sym_name(f->fn) : "?", v, w, off,
                    rec_wide_defs[v], rec_wide_noslot[v], rec_slotuse[v],
                    trust ? "yes" : "no",
                    (trust && rec_slotuse[v] > 0) ? " CONTRADICTION" : "");
        }
    /* Dead frame-slot report, per-BYTE and coalescing-aware. Slots are shared
       across non-interfering vregs, so a frame byte is DEAD only if every vreg
       covering it had no genuine frame-slot access (rec_slotuse over-counts
       non-emit slot_off checks → sound, never falsely dead). covered[p] = some
       SPILL vreg's slot spans byte p; live[p] = a vreg that DID access its slot
       spans p. dead = covered & !live — the exact droppable frame shrink. This
       is also increment-2's drop rule: only drop a slot whose members are ALL
       dead. */
    if (f->frame_size > 0 && f->vreg_spill_slot) {
        int fs = f->frame_size;
        char *covered = calloc((size_t)fs, 1);
        char *live    = calloc((size_t)fs, 1);
        if (covered && live) {
            for (int v = 0; v < rec_nv && v < f->n_vregs; v++) {
                /* ANY vreg owning a slot, not just the PR_SPILL ones: a
                   call-split / ranged home has a REGISTER phys and a slot (its
                   home outside the range). The clearing code below already
                   drops every slot regardless of phys — scanning only PR_SPILL
                   here meant the verdict was taken over fewer slots than it
                   then cleared. */
                int off = f->vreg_spill_slot[v];
                if (off < 0 || off >= fs) continue;
                int w = f->vregs[v].width > 0 ? f->vregs[v].width : 2;
                /* rec_slotuse only counts frame LOAD/STORE via slot_off; it does
                   NOT see address-of (&v) or wide (long) stores emitted via
                   push/pop — both reference the slot without slot_off. Treating
                   such a vreg as "dead" would drop a live slot (miscompile), so
                   for the elision verdict force its bytes live unless it's a
                   plain width<=2 non-addr-taken spill (the paths slot_off fully
                   covers). Sound: at worst keeps a frame that could go. */
                /* A RANGED home (call-split, or any home_lo/home_hi narrower
                   than the function) lives in its REGISTER inside the range and
                   in this slot outside it. Render 1 serves the in-range reads
                   from the register, so rec_slotuse can be 0 while the slot is
                   still the value's only home elsewhere — dropping it makes the
                   re-lower read a vreg with neither register nor slot
                   (require_slot abort). Not trustable, same as addr-taken. */
                int ranged = (f->vregs[v].flags & IR_VREG_CALL_SPLIT)
                          || !ir_home_covers_live_range(f, v);
                int trustable = w <= 2
                             && !(f->vregs[v].flags & IR_VREG_ADDR_TAKEN)
                             && !ranged;
                for (int p = off; p < off + w && p < fs; p++) {
                    covered[p] = 1;
                    if (rec_slotuse[v] != 0 || !trustable) live[p] = 1;
                }
            }
            int deadbytes = 0;
            for (int p = 0; p < fs; p++) if (covered[p] && !live[p]) deadbytes++;
            /* [dead-slot-drop] A partly dead frame: list the values whose slot
               the render never touched, under the same trust rule. */
            dsd_ncand = 0;
            /* A four-byte value held to the checked drop only: the whole-frame
               drop below is not re-checked. */
            int nwide = 0;
            for (int v = 0; v < rec_nv && v < f->n_vregs; v++) {
                int off = f->vreg_spill_slot[v];
                if (off >= 0 && off < fs && !rec_slotuse[v]
                    && wide_slot_untouched(v, f->vregs[v].width))
                    nwide++;
            }
            /* A register-passed argument in a register home has a slot only in
               case the home is reloaded; written at entry and never read, it
               can go like any untouched slot. */
            int nregarg = 0;
            if (rec_slotwrite && !opt_disabled("fastcall-slot-drop"))
                for (int v = 0; v < rec_nv && v < f->n_vregs; v++)
                    if (regarg_slot_unread(f, v, fs)) nregarg++;
            /* A wholly dead frame normally goes frameless instead, but not with an
               auto-pushed parameter (see deadframe_retry): then drop what can go. */
            int autopush = 0;
            if (!opt_disabled("dead-slot-autopush"))
                for (int v = 0; v < f->n_vregs; v++)
                    if (f->vregs[v].flags & IR_VREG_AUTOPUSH) autopush = 1;
            if ((deadbytes > 0 || nwide > 0 || nregarg > 0) && (deadbytes < fs || autopush)
                && !opt_disabled("dead-slot-drop")) {
                free(dsd_cand);
                dsd_cand = malloc((size_t)f->n_vregs * sizeof(int));
                dsd_wide = 0;
                for (int v = 0; dsd_cand && v < rec_nv && v < f->n_vregs; v++) {
                    if (nregarg && regarg_slot_unread(f, v, fs)) {
                        dsd_cand[dsd_ncand++] = v;
                        continue;
                    }
                    int off = f->vreg_spill_slot[v];
                    if (off < 0 || off >= fs || rec_slotuse[v]) continue;
                    const VReg *vr = &f->vregs[v];
                    if (vr->flags & (IR_VREG_ADDR_TAKEN | IR_VREG_PARAM
                                     | IR_VREG_PARAM_IN_PLACE | IR_VREG_NO_SLOT
                                     | IR_VREG_CALL_SPLIT | IR_VREG_VOLATILE))
                        continue;
                    int dw = vr->width > 0 ? vr->width : 2;
                    if (dw > 2 && !wide_slot_untouched(v, dw)) continue;
                    if (!ir_home_covers_live_range(f, v)) continue;
                    if (dw > 2) dsd_wide = 1;
                    dsd_cand[dsd_ncand++] = v;
                }
            }
            /* Whole frame dead → the pass driver re-lowers this function
               frameless (frame_size=0). Only every-byte-dead qualifies: a
               partial shrink would move live slot offsets. */
            L.frame_fully_dead = (deadbytes == fs);
        }
                /* [IR_FRAMEPROBE, INERT] Per-function (ix+d) traffic census, split by
           class (param / local / temp) because the fixes differ. `redundant` is
           an upper bound on the residency opportunity, not a saving. The driver
           re-lowers some functions, so keep the LAST line per name. */
        if (frameprobe_on()) {
            long rd[3] = {0,0,0}, wr[3] = {0,0,0}, red[3] = {0,0,0};
            long rd_w4 = 0, red_w4 = 0;
            int nspill = 0;
            for (int v = 0; v < rec_nv && v < f->n_vregs; v++) {
                if (!rec_slotuse[v]) continue;
                const VReg *vr = &f->vregs[v];
                int cls = (vr->flags & IR_VREG_PARAM) ? 0 : (vr->sym ? 1 : 2);
                int r = rec_slotuse[v] - (rec_slotwrite ? rec_slotwrite[v] : 0);
                int w = rec_slotwrite ? rec_slotwrite[v] : 0;
                if (r < 0) r = 0;
                rd[cls] += r; wr[cls] += w;
                red[cls] += rec_fh_red ? rec_fh_red[v] : 0;
                if (vr->width == 4) {
                    rd_w4 += r; red_w4 += rec_fh_red ? rec_fh_red[v] : 0;
                }
                nspill++;
            }
            long tr = rd[0]+rd[1]+rd[2], tw = wr[0]+wr[1]+wr[2];
            long tred = red[0]+red[1]+red[2];
            /* Emit-site bytes: the convertible number. tb is every byte of
               (ix/iy+d) this function emitted; trb the subset spent on reads
               classed redundant. tb is checkable against the listing. */
            long tb = 0, trb = 0;
            for (int v = 0; v < rec_nv && v < f->n_vregs; v++) {
                tb  += rec_fh_bytes    ? rec_fh_bytes[v]    : 0;
                trb += rec_fh_redbytes ? rec_fh_redbytes[v] : 0;
            }
            if (tr + tw > 0)
                fprintf(stderr,
                    "FRAMEPROBE %s spilled=%d reads=%ld writes=%ld redundant=%ld"
                    " bytes=%ld redbytes=%ld"
                    " | param r=%ld/red=%ld local r=%ld/red=%ld temp r=%ld/red=%ld"
                    " | w4 r=%ld/red=%ld\n",
                    f->fn ? ir_sym_name(f->fn) : "?", nspill, tr, tw, tred,
                    tb, trb,
                    rd[0], red[0], rd[1], red[1], rd[2], red[2], rd_w4, red_w4);
        }
        /* [dead-store, INERT] Write-only (dead-store) byte-slot report. Uses
           the read/write split: reads[v] = rec_slotuse[v] - rec_slotwrite[v].
           Coalescing-aware: readb_chan[p]=1 iff a spill covering byte p was read by a reader that never wrote it,
           so a shared slot read via a different vreg keeps the store live (the
           set_arg1 protection). A trustable scalar spill written but with reads==0
           and NONE of its bytes read-by-others is a genuine dead store. No
           codegen change — this only prints; validates the model before elision. */
        /* [dead-store-share] The byte a coalesced reader reads WITHOUT EVER WRITING IT. ir_slots coalesces only
           non-interfering vregs, so a reader that also STORES its own slot is served by that store, never by
           the dead one. The dangerous shape is a reader of a slot it never wrote: its value came from somebody
           else's store, so the slot is a channel and the dead-looking store is what fills it (set_arg1 at
           (ix-12), the miscompile this check was added for). Blocking only on that shape keeps the protection
           without vetoing the rest. */
        char *readb_chan = calloc((size_t)fs, 1);
        if (readb_chan && rec_slotwrite) {
            for (int v = 0; v < rec_nv && v < f->n_vregs; v++) {
                int is_spill = ir_home_assigned(f, v) == IR_PR_SPILL;
                int off = is_spill ? f->vreg_spill_slot[v] : -1;
                if (off < 0 || off >= fs) continue;
                if (rec_slotuse[v] - rec_slotwrite[v] <= 0) continue;   /* not read */
                int w = f->vregs[v].width > 0 ? f->vregs[v].width : 2;
                /* A reader is SELF-SERVED only if it has exactly ONE def and
                   that def stored the slot: then the slot holds its own value
                   at every read. rec_slotwrite>0 alone is not enough — a
                   multi-def reader can have one def that stores and another
                   that rides a register, and the non-storing path is then
                   served by whatever was in the slot, which is the store we
                   were about to elide. */
                int ndef = 0;
                for (int b = 0; b < f->n_bbs && ndef < 2; b++)
                    for (int j = 0; j < f->bbs[b].n_ops; j++)
                        if (f->bbs[b].ops[j].dst == v && ++ndef >= 2) break;
                int self_served = (ndef == 1 && rec_slotwrite[v] > 0);
                if (!self_served)
                    for (int p = off; p < off + w && p < fs; p++)
                        readb_chan[p] = 1;
            }
            for (int v = 0; v < rec_nv && v < f->n_vregs; v++) {
                if (!f->vreg_to_phys || ir_home_assigned(f, v) != IR_PR_SPILL) continue;
                const VReg *vr = &f->vregs[v];
                int off = f->vreg_spill_slot[v];
                if (off < 0 || off >= fs) continue;
                if (rec_slotwrite[v] == 0) continue;                   /* not written */
                if (rec_slotuse[v] - rec_slotwrite[v] != 0) continue;  /* is read */
                Kind vk = vr->kind;
                int scalar = vk == KIND_CHAR || vk == KIND_SHORT || vk == KIND_INT
                          || vk == KIND_LONG || vk == KIND_PTR || vk == KIND_ENUM
                          || vk == KIND_CARRY;
                int w = vr->width > 0 ? vr->width : 2;
                if (!scalar || w > 4
                    || (vr->flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE
                                     | IR_VREG_PARAM | IR_VREG_PARAM_IN_PLACE
                                     | IR_VREG_NO_SLOT)))
                    continue;
                int shared_read = 0;                    /* coalesced-with-a-reader? */
                for (int p = off; p < off + w && p < fs; p++)
                    if (readb_chan[p]) { shared_read = 1; break; }
                if (shared_read) continue;
                if (ds_ndead < (int)(sizeof ds_dead / sizeof ds_dead[0]))
                    ds_dead[ds_ndead++] = v;
            }
        }
        free(readb_chan);
        free(covered); free(live);
    }
    /* [#13, INERT] frameless-via-sp cost model. A function that saves IX but
       makes no (ix+-d) data accesses wastes the ~11B save — its frame uses
       sp-relative (sp-parking / add hl,sp), so a genuine-sp flip is ~zero-cost.
       With ds_ixaccess>0 the flip costs ~+2B per access (sp vs ix), so flip iff
       2*N < save. Reports only; no codegen change. */
    rec_reset();
}

/* Actual-emission half of IR_HOME_SLOT_VERIFY.  instr_effects has already
   reduced push/pop-protected scratch use and register swaps, so this observes
   a net destructive write rather than op_clobbers' conservative may-clobber
   classification.  The static allocation has a pair home and a slot only in
   the transitional/ranged cases that need this check. */
static void home_slot_verify_mark_defs(const Func *f, const Op *op)
{
    if (!home_slot_verify_enabled() || L.ss_phase == 1 || !home_slot_dirty
        || !f->vreg_to_phys || !f->vreg_spill_slot || L.ss_cur_g < 0)
        return;
    int defs[8];
    int nd = ir_op_defs(op, defs, 8);
    for (int d = 0; d < nd; d++) {
        int v = defs[d];
        if (v < 0 || v >= home_slot_dirty_nv) continue;
        PhysReg pr = ir_home_assigned(f, v);
        if ((pr != IR_PR_BC && pr != IR_PR_DE) || f->vreg_spill_slot[v] < 0)
            continue;
        const LiveRange *lr = ir_live_range(f, v);
        if (!lr || lr->start < 0) continue;
        int lo = lr->start, hi = lr->end;
        ir_home_window(f, v, &lo, &hi);
        if (L.ss_cur_g >= lo && L.ss_cur_g <= hi) home_slot_dirty[v] = 1;
    }
}

static void home_slot_verify_actual(const Func *f, const Op *op,
                                    RegMask actual, RegMask swapped)
{
    if (!home_slot_verify_enabled() || L.ss_phase == 1 || !cur_bb
        || !f->vreg_to_phys || !f->vreg_spill_slot || L.ss_cur_g < 0)
        return;
    for (int v = 0; v < f->n_vregs; v++) {
        PhysReg pr = ir_home_assigned(f, v);
        if ((pr != IR_PR_BC && pr != IR_PR_DE) || f->vreg_spill_slot[v] < 0)
            continue;
        if (v >= home_slot_dirty_nv || !home_slot_dirty[v]) continue;
        const LiveRange *lr = ir_live_range(f, v);
        if (!lr || lr->start < 0) continue;
        int lo = lr->start, hi = lr->end;
        ir_home_window(f, v, &lo, &hi);
        if (L.ss_cur_g < lo || L.ss_cur_g > hi) continue;

        RegMask home = phys_regmask(f, v);
        if (!(actual & home & ~swapped)) continue;
        int defs[8];
        int nd = ir_op_defs(op, defs, 8), is_def = 0;
        for (int d = 0; d < nd; d++)
            if (defs[d] == v) { is_def = 1; break; }
        if (is_def) continue;  /* definition established the dirty home */
        const BitSet *live = NULL;
        if (cur_op_idx + 1 < cur_bb->n_ops)
            live = ir_op_live_in(cur_bb, cur_op_idx + 1);
        else if (cur_bb->live_out)
            live = (const BitSet *)cur_bb->live_out;
        if (!live || !ir_bitset_get(live, v)) continue;

        fprintf(stderr,
            "IR_HOME_SLOT_VERIFY: %s v%d %s slot=%d res=[%d,%d] "
            "net-clobbered at bb%d op%d %s while live — ambiguous home/slot authority\n",
            f->fn ? ir_sym_name(f->fn) : "?", v, ir_phys_name(pr),
            f->vreg_spill_slot[v], lo, hi, cur_bb->id, cur_op_idx,
            ir_op_name(op->kind));
        if (getenv("IR_HOME_SLOT_VERIFY_ABORT")) abort();
    }
}

static void ir_verify_op(const Func *f, const Op *op, const char *buf)
{
    RegMask actual = 0, pushed = 0; int unknown = 0;
    int nline = 0, last_write_line[4] = {0, 0, 0, 0};
    RegMask self_pres = 0, swapped = 0;   /* value-change refinements (instr_effects) */
    char line[256]; const char *p = buf;
    while (*p) {
        int i = 0; while (*p && *p != '\n' && i < 255) line[i++] = *p++;
        line[i] = 0; if (*p == '\n') p++;
        if (!line[0]) continue;
        /* A push R / pop R pair PRESERVES R (net not clobbered), even if R is
           used as scratch in between: record what's saved, and on a matching
           pop clear that reg from the accumulated writes. */
        if (!strncmp(line, "push", 4)) {
            RegMask r = lra_reg_of(line + 5);
            pushed |= r;
        } else if (!strncmp(line, "pop", 3)) {
            RegMask r = lra_reg_of(line + 4);
            if (pushed & r) { actual &= ~r; pushed &= ~r; continue; }  /* restore */
        }
        { InstrEffects e = instr_effects(line);
          actual |= e.writes; self_pres |= e.self_pres; swapped |= e.swapped;
          if (e.unknown) unknown = 1;
          nline++;
          { RegMask w = e.writes & ~e.self_pres & ~e.swapped;
            if (w & IR_R_HL) last_write_line[0] = nline;
            if (w & IR_R_DE) last_write_line[1] = nline;
            if (w & IR_R_BC) last_write_line[2] = nline;
            if (w & IR_R_A)  last_write_line[3] = nline; } }
    }
    /* A callee declared __preserves_regs keeps those registers, so the call is
       not a write to them (the declaration is trusted here, not re-derived from
       the callee's code). */
    if (op->kind == IR_CALL && op->call)
        actual &= ~(RegMask)op->call->preserved;
    if (clob_call_bc_restored) {
        actual &= ~IR_R_BC;          /* saved by an earlier op, popped back here */
        clob_call_bc_restored = 0;
    }
    home_slot_verify_actual(f, op, actual, swapped);
    /* IR_CLOB_VERIFY stale-cache check: the op's emitted code ACTUALLY wrote a
       reg (in `actual`), yet rs.<reg> still equals the pre-op snapshot (a live
       vreg) — the physical reg was clobbered but the residency cache still claims
       the old owner. A later cache-hit on that vreg would serve a stale value.
       Uses `actual` (from lra_line_writes, push/pop-restore aware) so an op that
       net-preserves a reg via push/pop is NOT flagged. */
    if (clob_verify_on > 0) {
        /* A VALUE-CHANGING write is one the cache can't survive: drop the flag-test/
           self-preserving writes (`or a`) and reg-reg swaps (`ex de,hl` — the cache
           should follow the permutation, not go stale). */
        RegMask vchg = actual & ~self_pres & ~swapped;
        struct { RegMask m; int snap; int post; const char *nm; } ck[4] = {
            { IR_R_HL, clob_snap_hl, L.rs.hl, "HL" },
            { IR_R_DE, clob_snap_de, L.rs.de, "DE" },
            { IR_R_BC, clob_snap_bc, L.rs.bc, "BC" },
            { IR_R_A,  clob_snap_a,  L.rs.a,  "A"  },
        };
        for (int i = 0; i < 4; i++) {
            if (!((vchg & ck[i].m) && ck[i].snap >= 0 && ck[i].post == ck[i].snap
                  && op->dst != ck[i].snap))   /* not a re-def of its own claimed vreg */
                continue;
            /* The belief was set again after this register was last written: the
               lowerer reloaded the claimed vreg and said so. */
            if (last_write_line[i] > 0 && belief_line[i] >= last_write_line[i])
                continue;
            /* A push writes a register only to load its own source, so pushing
               the vreg the cache already claims re-establishes the same value. */
            if (op->kind == IR_PUSH_ARG && op->src[0] == ck[i].snap)
                continue;
            /* The fused copy step (`*d++ = *s++`) advances both pointers, so each
               register holds that pointer's next value. */
            if (op->kind == IR_COPY_STEP_BRZ
                && (op->src[0] == ck[i].snap || op->src[1] == ck[i].snap))
                continue;
            /* The shift-and-add expansion of a constant multiply starts by copying
               its source into DE as scratch, so DE still holds the claimed vreg. */
            if (op->kind == IR_SHL && op->src[0] == ck[i].snap)
                continue;
            /* A post-stepped access (`*p++`) writes the base register with the
               base's own next value, so the claim stays true. */
            if ((op->kind == IR_LD_MEM || op->kind == IR_ST_MEM)
                && op->mem.post_step != 0 && op->mem.base == ck[i].snap)
                continue;
            /* Forward-liveness gate: a stale claim is only HARMFUL if the claimed
               vreg is LIVE after the op — a dead claim is never read back, so the
               stale cache can't miscompile. (Necessary-not-sufficient: a live vreg
               might still reload from its slot rather than hit the stale reg-cache,
               so this over-reports vs the true read-back count, but it removes the
               benign-dead bulk.) Same liveness query the I2 check uses below. */
            int live_out;
            if (cur_bb && cur_op_idx + 1 < cur_bb->n_ops) {
                const BitSet *lo = ir_op_live_in(cur_bb, cur_op_idx + 1);
                live_out = lo && ir_bitset_get(lo, ck[i].snap);
            } else if (cur_bb) {
                live_out = cur_bb->live_out
                    && ir_bitset_get((const BitSet *)cur_bb->live_out, ck[i].snap);
            } else live_out = 1;
            if (!live_out) continue;   /* dead claim → benign */
            if (L.ss_phase == 1) continue;   /* the throw-away pass 1 render */
            { int room = (int)sizeof clob_pend - clob_pend_len;
              int w = snprintf(clob_pend + clob_pend_len, room > 0 ? room : 0,
                "IR_CLOB_VERIFY: %s (bb%d op%d dst=%d) wrote %s but rs.%s still "
                "claims v%d (LIVE) — STALE CACHE [in %s]\n",
                ir_op_name(op->kind), cur_bb ? cur_bb->id : -1, cur_op_idx,
                op->dst, ck[i].nm, ck[i].nm, ck[i].snap,
                f->fn ? ir_sym_name(f->fn) : "?");
              if (w > 0 && w < room) clob_pend_len += w;
              clob_pend_n++; }
        }
    }

    if (verify_on <= 0) return;   /* below is the IR_VERIFY op_clobbers leak check */
    RegMask model = op_clobbers(f, op);
    /* SP (stack-spill push/pop, ret) and MEM are stack/memory bookkeeping, not
       value-register residency — not part of the clobber soundness check. */
    RegMask leak = actual & ~model & ~IR_R_MEM & ~IR_R_SP;
    if (leak) {
        fprintf(stderr, "IR_VERIFY: %s writes %#x not in clobbers %#x | asm:",
                ir_op_name(op->kind), (unsigned)leak, (unsigned)model);
        const char *q = buf; char ln[256];
        while (*q) { int k=0; while (*q && *q!='\n' && k<255) ln[k++]=*q++; ln[k]=0; if(*q=='\n')q++;
            if (ln[0] && (instr_effects(ln).writes & leak)) fprintf(stderr, " [%s]", ln); }
        fprintf(stderr, "\n");
    }
    if (unknown)
        fprintf(stderr, "IR_VERIFY: %s emitted an unmodelled mnemonic\n",
                ir_op_name(op->kind));

    /* Interval-level check (ADR 0017 I2, step 3b), opt-in IR_VERIFY_I2. Within the home's resident region no
       op's emitted writes may include the home register unless the op redefines the home: a net for an
       over-admitted region that the op-level leak check cannot catch. KNOWN LIMITATION (why it is opt-in):
       DE-clean lowering uses the `ex de,hl` PARK idiom, and lra_line_writes counts each `ex de,hl` as a DE
       write with no dataflow, so it false-fires there. A robust net needs value-dataflow-aware effects
       (RESIDENCY_REDESIGN_PLAN.md §3b(ii)). */
    if (getenv("IR_VERIFY_I2")
        && L.cur_func_ehome >= 0 && L.cur_home_region_lo >= 0 && cur_bb
        && cur_bb->id >= L.cur_home_region_lo
        && cur_bb->id <= L.cur_home_region_hi) {
        RegMask hm = phys_regmask(f, L.cur_func_ehome);
        /* Liveness gate: a clobber of the home register only matters if the home
           is still LIVE after this op. A DEAD home (last use here or earlier) may
           have its register reused freely — the region proof neither does nor need
           protect a dead value (e.g. a sign test `sla e` that consumes the home, or
           a park `ex de,hl; ld hl,K; …; ex de,hl` where the home isn't read again).
           Without this gate the check false-fires on every such dead-home op. */
        int home_live_out;
        if (cur_op_idx + 1 < cur_bb->n_ops) {
            const BitSet *lo = ir_op_live_in(cur_bb, cur_op_idx + 1);
            home_live_out = lo && ir_bitset_get(lo, L.cur_func_ehome);
        } else {
            home_live_out = cur_bb->live_out
                && ir_bitset_get((const BitSet *)cur_bb->live_out, L.cur_func_ehome);
        }
        /* A reg-reg swap (ex de,hl / exx) is a permutation, not a clobber of the
           home's VALUE — exclude it (kills the DE-home `ex de,hl` park false-fire
           noted below), now that instr_effects distinguishes it. */
        if (hm && (actual & hm & ~swapped) && home_live_out) {
            int defs[8]; int nd = ir_op_defs(op, defs, 8);
            int home_def = 0;
            for (int k = 0; k < nd; k++)
                if (defs[k] == L.cur_func_ehome) { home_def = 1; break; }
            if (!home_def) {
                fprintf(stderr,
                    "IR_VERIFY: I2 home v%d(w=%d,word=%d) region [%d,%d]: %s dst=%d at bb%d clobbers home reg "
                    "%#x (asm-actual %#x) | asm:",
                    L.cur_func_ehome, f->vregs[L.cur_func_ehome].width, g_hc.home_is_word,
                    L.cur_home_region_lo, L.cur_home_region_hi,
                    ir_op_name(op->kind), op->dst, cur_bb->id, (unsigned)hm, (unsigned)actual);
                const char *q = buf; char ln[256];
                while (*q) { int k2=0; while (*q && *q!='\n' && k2<255) ln[k2++]=*q++; ln[k2]=0; if(*q=='\n')q++;
                    if (ln[0]) fprintf(stderr, " [%s]", ln); }
                fprintf(stderr, "\n");
            }
        }
    }
}


static int lower_op(FILE *out, Func *f, const Op *op)
{
    /* Track the op's source location (independent of C_LINE emit mode) so
       a lowering abort can name file:line + echo the source line. */
    lower_cur_file = op->file;
    lower_cur_line = op->line;
    lower_cur_op   = op;
    /* A shift that saved its operand for the add or subtract after it
       ([shl-add-pair]) must be followed by exactly that op. */
    if (sap_pair && sap_pair != op) {
        ir_lower_loc();
        fprintf(stderr, "ir_lower: shl-add-pair left words on the stack\n");
        ir_lower_src();
        exit(1);
    }
    switch (op->kind) {

    case IR_NOP:               return gen_nop(out, f, op);
    case IR_LD_SYM:            return gen_ld_sym(out, f, op);
    case IR_LD_STR:            return gen_ld_str(out, f, op);
    case IR_LEA:               return gen_lea(out, f, op);
    case IR_INC:               return gen_step(out, f, op, 1);
    case IR_DEC: {
        /* 8085: a K-flag loop exit reads the flag the `dec rr` set, so note every
           line emitted after it that could change it (see gen_br_cond). */
        int r;
        L.k_live = 0;
        L.k_watch = IS_8085() && op->dst >= 0 && f->vregs[op->dst].width == 2
                    && cur_bb && cur_op_idx >= 0 && cur_op_idx + 1 < cur_bb->n_ops;
        if (L.k_watch) {
            int j = cur_op_idx + 1;
            while (j < cur_bb->n_ops && cur_bb->ops[j].kind == IR_NOP) j++;
            L.k_watch = j < cur_bb->n_ops && cur_bb->ops[j].kind == IR_BR_COND
                        && cur_bb->ops[j].imm == IR_BRCOND_KTRIP;
        }
        r = gen_step(out, f, op, -1);
        L.k_watch = 0;
        return r;
    }
    case IR_POSTSTEP:          return gen_poststep(out, f, op);
    case IR_ROTL:              return gen_rotl(out, f, op);
    case IR_SHL_CXOR:          return gen_shl_cxor(out, f, op);
    case IR_BSWAP:             return gen_bswap(out, f, op);
    case IR_EXTRACT_BYTE:      return gen_extract_byte(out, f, op);
    case IR_BR:                return gen_br(out, f, op);
    case IR_BR_ZERO:           return gen_br_zero(out, f, op);
    case IR_COPY_STEP_BRZ:     return gen_copy_step_brz(out, f, op);
    case IR_DEREF_CMP_BR:      return gen_deref_cmp_br(out, f, op);
    case IR_BR_COND:           return gen_br_cond(out, f, op);
    case IR_SWITCH:            return gen_switch(out, f, op);
    case IR_RET:               return gen_ret_misdispatched(out, f, op);
    case IR_CRITICAL_ENTER:    return gen_critical_enter(out, f, op);
    case IR_CRITICAL_LEAVE:    return gen_critical_leave(out, f, op);
    case IR_PUSH_DEHL_LONG:    return gen_push_dehl_long(out, f, op);
    case IR_POP_DEHL_LONG:     return gen_pop_dehl_long(out, f, op);
    case IR_PUSH_ARG:          return gen_push_arg(out, f, op);
    case IR_PUSH_STRUCT:       return gen_push_struct(out, f, op);
    case IR_ASM:               return gen_asm(out, f, op);
    case IR_MEMSET:            return gen_memset(out, f, op);
    case IR_MEMCPY:            return gen_memcpy(out, f, op);
    case IR_STRCPY:            return gen_strcpy(out, f, op);
    case IR_STRCHR:            return gen_strchr(out, f, op);

    case IR_LD_IMM:            return gen_ld_imm(out, f, op);
    case IR_MOV:               return gen_mov(out, f, op);
    case IR_NEG:               return gen_neg(out, f, op);
    case IR_NOT:               return gen_not(out, f, op);
    case IR_SMAX0:             return gen_smax0(out, f, op);
    case IR_CONV_ZX:          return gen_conv_zx(out, f, op);
    case IR_CONV_SX:           return gen_conv_sx(out, f, op);
    case IR_CONV_TRUNC:        return gen_conv_trunc(out, f, op);
    case IR_CONV_TRUNC_HI:     return gen_conv_trunc(out, f, op);
    case IR_CONV_BYTE_TO_HIGH: return gen_conv_byte_to_high(out, f, op);
    case IR_BIASNEG:           return gen_biasneg(out, f, op);
    case IR_PACK8:             return gen_pack8(out, f, op);
    case IR_JOIN16:            return gen_join16(out, f, op);
    case IR_SHL:               return gen_shl(out, f, op);
    case IR_SHR:               return gen_shr(out, f, op);
    case IR_MUL:               return gen_mul(out, f, op);
    case IR_CMP_ULT: case IR_CMP_UGE:
    case IR_CMP_LT:  case IR_CMP_GE:  return gen_cmp_lt_ge(out, f, op);
    case IR_CMP_UGT: case IR_CMP_ULE:
    case IR_CMP_GT:  case IR_CMP_LE:  return gen_cmp_gt_le(out, f, op);
    case IR_CMP_EQ:  case IR_CMP_NE:  return gen_cmp_eq_ne(out, f, op);
    case IR_LD_MEM:
    case IR_ST_MEM: {
        int rc;

        vol_access = op->mem.volatile_;
        rc = op->kind == IR_LD_MEM ? gen_ld_mem(out, f, op) : gen_st_mem(out, f, op);
        vol_access = 0;
        return rc;
    }
    case IR_LD_FAR:                   return gen_ld_far(out, f, op);
    case IR_ST_FAR:                   return gen_st_far(out, f, op);
    case IR_LD_FARSYM:                return gen_ld_farsym(out, f, op);
    case IR_ADD:                      return gen_add(out, f, op);
    case IR_SUB:                      return gen_sub(out, f, op);
    case IR_RSUB:                     return gen_rsub(out, f, op);
    case IR_AND: case IR_OR: case IR_XOR: return gen_bitop(out, f, op);
    case IR_CALL:                     return gen_call(out, f, op);
    case IR_HCALL:                    return gen_hcall(out, f, op);
    case IR_ACC_BINOP:                return gen_acc_binop(out, f, op);
    case IR_ACC_UNOP:                 return gen_acc_unop(out, f, op);
    case IR_ACC_CMP:                  return gen_acc_cmp(out, f, op);

    default:
        fprintf(stderr, "ir_lower: unsupported op %s (kind=%d)\n",
                ir_op_name(op->kind), (int)op->kind);
        return -1;
    }
}

/* IR_RET is dispatched here directly (not through lower_op) so the
   sp restore can be sequenced after the return-value load without
   clobbering HL. */
static int param_stack_width(const Func *f);   /* defined below */

static int lower_ret(FILE *out, Func *f, const Op *op)
{
    /* lower_op sets these for every other op kind; IR_RET is dispatched here
       instead (never through lower_op), so without this it stays stale from
       whatever op last went through lower_op -- possibly in an already-freed
       prior function's IR, once this op's callees (load_to_hl_adj's depark
       gate) read lower_cur_op->kind. Harmless-looking on glibc, which keeps
       freed chunks readable; a real use-after-free that crashes where the
       allocator is less forgiving. */
    lower_cur_file = op->file;
    lower_cur_line = op->line;
    lower_cur_op   = op;
    int width = 0;
    int is_acc = 0;
    /* [tail-forward] The op before this return is a call that became a jump: tear the frame
       down as for any return, but nothing rides in HL/DE across it, and finish with `jp`. */
    const CallInfo *tail_ci = NULL;
    if (cur_bb && cur_op_idx > 0) {
        int k = cur_op_idx - 1;
        while (k > 0 && cur_bb->ops[k].kind == IR_NOP) k--;
        if (cur_bb->ops[k].kind == IR_CALL && cur_bb->ops[k].call && cur_bb->ops[k].call->tail)
            tail_ci = cur_bb->ops[k].call;
    }
    if (tail_ci) is_acc = 1;
    if (op->src[0] >= 0) {
        width = f->vregs[op->src[0]].width;
        if (width > 4) {
            /* Wide accumulator return: load the value into the
               accumulator (FA for double); the teardown below preserves
               it (it lives in memory / the alt-reg set, not HL/DEHL). */
            is_acc = 1;
            if (*wide_acc_cell(f, op->src[0]) != op->src[0]) {
                emit_acc_slot_addr(out, f, op->src[0], 0);
                emit_c(out, CLOB_HL, "call\t%s", acc_prim(f, op->src[0], "load"));
            }
        } else if (width == 4) {
            load_to_dehl(out, f, op->src[0]);
        } else if (f->ret_width == 1) {
            /* Byte-declared function: the char-return ABI hands back only the
               low byte (in L); callers re-zero/sign-extend the result
               themselves (the frontend emits a CONV on the call result — see
               use_int/use_or). So materialise just the low byte and skip the
               `ld h,0` zero-extend that load_to_hl would add — H is dead.
               (ir_opt_narrow_byte narrows the value's IR width for this same
               reason, but the RET lowering still widened it to HL.) */
            if (!hl_has(op->src[0])) {
                load_byte_to_a(out, f, op->src[0]);
                emit(out, "ld\tl,a");
            }
        } else {
            if (!hl_has(op->src[0]))
                load_to_hl(out, f, op->src[0]);
        }
    }
    if (fp_active(f) && !L.cur_frameless) {
        /* FP teardown: IX holds the saved-IX address (frame_top). `ld sp,ix`
           drops the locals, then `pop ix` restores caller's IX. Both preserve
           DEHL (and HL alone), so int-return and long-return converge here.
           idx3/IY-home in fp mode: the prologue pushed ix THEN iy, so after
           `ld sp,ix` (ix == &saved_iy) the saved IY is on top — pop it BEFORE
           the frame ptr, or `pop ix` would read the IY slot. */
        const char *fr = frame_reg();
        emit(out, "ld\tsp,%s", fr);
        if (frame_has_saved_iy(f)) emit(out, "pop\tiy");
        emit(out, "pop\t%s", fr);
    } else if (!L.cur_frameless && f->frame_size > 0) {
        /* A call's `add sp,N` cleanup right before folds with the frame drop
           (copt #GB7), which beats the 1-byte pop. */
        if (gb_small_frame(f->frame_size) && !L.last_add_sp) {
            emit(out, f->frame_size == 2 ? "pop\tbc" : "inc\tsp");
        } else if (use_add_sp(f, f->frame_size, is_acc ? 0 : 2)) {
            /* add sp,d preserves HL/DE/BC, so the int/long return-value
               stashes below are unneeded — drop the frame in one chain. */
            emit_add_sp_chain(out, f->frame_size);
        } else if (small_teardown(out, f, f->frame_size, is_acc, width)) {
            /* emitted */
        } else if ((f->frame_size <= 4
                    || (f->frame_size <= 6 && !opt_disabled("pop-teardown-6")
                        && pop_teardown_pays(f->frame_size)))
                   && tos_pushpop_ok(f)) {
            /* Small frame: reclaim with `pop af` (2 B) / `inc sp` (1 B). Both preserve HL/DE/BC, so the return value
               survives with no ex-de-hl / bc stash, smaller and faster than `ld hl,N; add hl,sp; ld sp,hl`. Five
               or six bytes take three pops where the tick model says they are no slower (pop_teardown_pays).
               `pop af` clobbers only AF, which never holds a return value. Gated to tos_pushpop_ok CPUs: kc160
               has dear push/pop and cheap sp addressing, a byte win but a tick loss. */
            int n = f->frame_size;
            /* Where a discarded word must not go through AF (VM1: PSW bit 3
               is the data-bank select) `inc sp` reclaims it instead - the
               same 10T per word, one byte more. */
            if (CPU_POP_AF_IS_SAFE())
                while (n >= 2) { emit(out, "pop\taf"); n -= 2; }
            while (n-- > 0) emit(out, "inc\tsp");
        } else if (is_acc) {
            /* Result is in the accumulator (memory / alt-regs) — a plain
               sp restore is safe, nothing in HL/DE to preserve. */
            emit(out, "ld\thl,%d", f->frame_size);
            emit(out, "add\thl,sp");
            emit(out, "ld\tsp,hl");
        } else if (width == 4) {
            /* Long return: DE holds high half (preserved naturally by
               the sp-adjust). HL holds low half — stash in BC across
               the modstk, then restore. Mirrors sccz80's c_notaltreg
               path with usebc=YES. */
            emit(out, "ld\tbc,hl");
            emit(out, "ld\thl,%d", f->frame_size);
            emit(out, "add\thl,sp");
            emit(out, "ld\tsp,hl");
            emit(out, "ld\thl,bc");
        } else {
            /* Preserve HL across the sp restore (int return). */
            emit_ex_de_hl(out);
            emit(out, "ld\thl,%d", f->frame_size);
            emit(out, "add\thl,sp");
            emit(out, "ld\tsp,hl");
            emit_ex_de_hl(out);
        }
    }
    if (!fp_active(f) && frame_has_saved_fp(f)) {
        /* Acc-tier function under -frameix: body addressed sp-relative, but
           entry pushed IX (gen_push_frame). The locals (if any) were dropped
           above, so sp now points at the saved regs — pop the saved IY first
           (pushed last, on top) then restore the caller's IX (frame ptr) so
           `ret` reads the return address. Touches only IX/IY/SP, leaving the
           return value in HL/DEHL/FA intact. (fp_active handled IY in its own
           teardown above; this branch is the !fp_active acc-tier case only.) */
        if (frame_has_saved_iy(f)) emit(out, "pop\tiy");
        emit(out, "pop\t%s", frame_reg());
    } else if (!fp_active(f) && (frame_has_saved_iy(f) || frame_has_saved_ix(f)
                                 || frame_has_saved_althl(f))) {
        /* Pure sp-mode: restore the saved index regs before the return address is
           read. Prologue pushed IY (idx3), IX (flipped idx2) then h'l' (VM1
           idx2), so unwind in reverse. Touches only the saved pair and SP. */
        if (frame_has_saved_althl(f)) emit(out, "pop\thl'");
        if (frame_has_saved_ix(f)) emit(out, "pop\tix");
        if (frame_has_saved_iy(f)) emit(out, "pop\tiy");
    }
    if (frame_has_debug_fp(f)) {
        /* no-IX -debug teardown: the frame drop above left sp at the saved
           __debug_framepointer. l_debug_pop_frame restores it and removes the
           2-byte save, preserving the return value in HL/DEHL (clobbers BC).
           Sits below any critical l_pop_ei, matching the prologue push order. */
        emit(out, "call\tl_debug_pop_frame");
    }
    if (f->is_interrupt) {
        /* Restore the prologue saves (8080, 8085, VM1 and gbz80 pushed AF, BC, DE, HL; every other CPU also IX and
           IY). Return as sccz80 gen_interrupt_leave does: `__critical __interrupt` is ret on Rabbit/808x/gbz80,
           else retn; `__interrupt` is ret on 808x, else reti; `__interrupt(N)` is ei then that. Rabbit has no
           retn and no ei. A numbered handler restores the priority with ipres; a bare critical handler returns
           with ret because reti would pop the priority as well. */
        if (!IS_808x() && !IS_GBZ80()) {
            emit(out, "pop\tiy");
            emit(out, "pop\tix");
        }
        emit_pop_hl(out);
        emit(out, "pop\tde");
        emit(out, "pop\tbc");
        emit(out, "pop\taf");
        if (IS_RABBIT()) {
            if (f->interrupt_irq >= 0)
                emit(out, "ipres");
            if ((f->flags & CRITICAL) && f->interrupt_irq < 0)
                emit(out, "ret");
            else
                emit(out, "reti");
            return 0;
        }
        int critical = (f->flags & CRITICAL) != 0;
        if (critical && f->interrupt_irq < 0) {
            if (IS_808x() || IS_GBZ80())
                emit(out, "ret");
            else
                emit(out, "retn");
        } else if (!critical && f->interrupt_irq < 0) {
            if (IS_808x())
                emit(out, "ret");
            else
                emit(out, "reti");
        } else {
            emit(out, "ei");
            if (IS_808x())
                emit(out, "ret");
            else
                emit(out, "reti");
        }
        return 0;
    }
    /* Function-level __critical (non-interrupt): the prologue's l_push_di
       is balanced by l_pop_ei here (it pops the saved DI state and re-ei's,
       preserving the return value in HL/DEHL). Mirrors codegen_critical_leave.
       Rabbit restores the IP priority with ipres (no stack). */
    if (f->flags & CRITICAL) {
        if (IS_RABBIT())
            emit(out, "ipres");
        else if (!CPU_HAS_DI_SAVE())
            emit(out, "ei");          /* gbz80/8080/VM1: bare ei (IFF not readable) */
        else
            emit(out, "call\tl_pop_ei");
    }
    /* __z88dk_callee: the callee strips its own caller-pushed args (the caller
       emits no cleanup — gen_call). The teardown above left sp at the return
       address, args just above it. Remove them while preserving the return
       value (HL / DEHL / FA) and the return address. */
    int callee_args = 0;
    if (f->flags & CALLEE) {
        callee_args = param_stack_width(f);
        /* A long-long returner also receives a hidden result-buffer
           pointer just above the return address (returns_longlong → +2
           in the param-offset layout); the caller counts it as a pushed
           arg, so the callee must strip it too — else the caller's stack
           is left 2 bytes off and the next call reads garbage. */
        if (f->returns_longlong) callee_args += 2;
    } else if ((f->flags & SDCCCALL1) && f->ret_width <= 2) {
        /* __sdcccall(1) cleans the stacked remainder callee-side for a 1-2
           byte return (SDCC isFuncCalleeStackCleanup); a 4-byte/long return
           is caller-cleaned (the call site's IR_ABI_STDC handles it). */
        callee_args = param_stack_width(f);
    }
    if (callee_args > 0) {
        if (is_acc || IS_RABBIT() || IS_GBZ80()) {
            /* Result not in HL/DEHL — a wide (double) return lives in FA
               (memory / the ALT register set, which `exx` would corrupt), so
               HL/DE/BC are free; or gbz80, where `add sp,d` touches no register.
               Either way do the sp math without preserving a register pair. */
            emit(out, "pop\tbc");                 /* BC = return address */
            if (IS_RABBIT() || IS_GBZ80()) {
                int rem = callee_args;            /* gbz80/Rabbit: add sp,d */
                while (rem > 0) { int s = rem > 127 ? 127 : rem;
                                  emit(out, "add\tsp,%d", s); rem -= s; }
            } else {
                emit(out, "ld\thl,%d", callee_args);
                emit(out, "add\thl,sp");
                emit(out, "ld\tsp,hl");           /* drop the args (HL free) */
            }
            emit(out, "push\tbc");
        } else if (!(IS_808x() || IS_GBZ80())) {
            /* int/long result in HL/DEHL: park it + the return address in the
               shadow set across the sp arithmetic (exx preserves DEHL). */
            emit(out, "pop\tbc");                 /* BC = return address */
            emit(out, "exx");
            emit(out, "ld\thl,%d", callee_args);
            emit(out, "add\thl,sp");
            emit(out, "ld\tsp,hl");               /* drop the args */
            emit(out, "exx");                     /* restore value + retaddr */
            emit(out, "push\tbc");
        } else if (width == 4 && callee_args <= 16) {
            /* 8080/8085: no alt regs and no `add sp,d`, so the sp math would need
               HL — which a long result also occupies, with no spare pair (BC holds
               the retaddr). A few argument bytes are dropped by popping them into
               AF instead (A and the flags carry no part of the result). */
            emit(out, "pop\tbc");                 /* BC = return address */
            for (int rem = callee_args; rem > 0; rem -= 2) {
                if (rem >= 2 && CPU_POP_AF_IS_SAFE()) emit(out, "pop\taf");
                else for (int k = rem >= 2 ? 2 : 1; k > 0; k--) emit(out, "inc\tsp");
            }
            emit(out, "push\tbc");
        } else if (width == 4) {
            /* More argument bytes than that need the sp math in HL, which a long
               result also occupies with no spare pair. Diagnose, don't miscompile. */
            fprintf(stderr, "ir_lower: __z88dk_callee with a long return and more "
                            "than 16 bytes of arguments is unsupported on 8080/8085\n");
            return -1;
        } else {
            /* 8080/8085, int result in HL (≤2B): park it in DE via ex de,hl
               while HL does the sp math and BC holds the return address. */
            emit_ex_de_hl(out);               /* DE = result (HL now free) */
            emit(out, "pop\tbc");                 /* BC = return address */
            emit(out, "ld\thl,%d", callee_args);
            emit(out, "add\thl,sp");
            emit(out, "ld\tsp,hl");               /* drop the args */
            emit_ex_de_hl(out);               /* HL = result */
            emit(out, "push\tbc");
        }
    }
    /* __sdcccall(1) return register: the value is in HL after the teardown
       (the ≤2-byte non-acc path). Move it to the ABI register by the
       DECLARED return width — A for 1 byte, DE for 2. */
    if ((f->flags & SDCCCALL1) && op->src[0] >= 0 && !is_acc && width <= 4) {
        if (sdcccall1_ret_reg(f->ret_width) == SC1_A)
            emit(out, "ld\ta,l");          /* 1-byte return -> A */
        else
            emit_ex_de_hl(out);        /* 2B -> DE; 4B native DEHL -> sc1 HLDE */
    }
    if (tail_ci) {
        emit(out, "jp\t%s%s", ir_sym_prefix(tail_ci->target),
             tail_ci->target_name ? tail_ci->target_name : ir_sym_name(tail_ci->target));
        return 0;
    }
    emit(out, "ret");
    return 0;
}

/* ----- Function entry --------------------------------------------------- */

/* __sdcccall(1) callee: identify the REGISTER-passed param vregs and their
   registers. p1 = 1st param (A/HL/DEHL); p2 = 2nd param ONLY if it lands in
   DE (else it's part of the stacked remainder and p2 stays -1, so the
   generic copy-in handles it). *ok=0 only if the 1st param isn't
   register-eligible (struct / wide 1st — deferred). >2 params are fine:
   everything past the register slots is stacked (STDC layout). */
static void sdcccall1_params(const Func *f, int *p1, int *p2,
                             Sc1Reg *r1, Sc1Reg *r2, int *ok)
{
    *p1 = *p2 = -1; *r1 = *r2 = SC1_STACK; *ok = 1;
    int idx = 0;
    for (int i = 0; i < f->n_vregs; i++) {
        if (!(f->vregs[i].flags & IR_VREG_PARAM)) continue;
        idx++;
        int w = f->vregs[i].width > 0 ? f->vregs[i].width : 2;
        if (idx == 1) {
            *r1 = sdcccall1_arg_reg(1, w, SC1_STACK);
            if (*r1 != SC1_STACK) *p1 = i; else *ok = 0;   /* 1st must be a reg */
        } else if (idx == 2) {
            Sc1Reg rr = sdcccall1_arg_reg(2, w, *r1);
            if (rr == SC1_DE || rr == SC1_L) { *p2 = i; *r2 = rr; }  /* else: stacked */
        }
        /* idx > 2: stacked remainder (handled by the copy-in loop). */
    }
}

/* Caller-stack width of the params NOT passed in registers: excludes the
   fastcall arg and the __sdcccall(1) register params (1st, and 2nd-if-DE). */
static int param_stack_width(const Func *f)
{
    int sc1p1 = -1, sc1p2 = -1;
    if (f->flags & SDCCCALL1) {
        Sc1Reg r1, r2; int ok;
        sdcccall1_params(f, &sc1p1, &sc1p2, &r1, &r2, &ok);
    }
    int total = 0;
    for (int i = 0; i < f->n_vregs; i++) {
        const VReg *v = &f->vregs[i];
        if ((v->flags & IR_VREG_PARAM) && !ir_is_reg_arg(f, v->id)
            && v->id != sc1p1 && v->id != sc1p2) {
            int w = (v->width > 0) ? v->width : 2;
            /* char promoted to int (2 bytes) at the smallc call site — except
               __z88dk_sdccdecl / __sdcccall(1), where a stacked char is 1 byte. */
            if (w == 1 && !(f->flags & (SDCCDECL | SDCCCALL1))) w = 2;
            total += w;
        }
    }
    return total;
}

/* [fclong-carry] An auto-pushed width-4 fastcall param stays in DE:HL past the prologue; one
   `ld bc,hl` re-establishes the DEHL cache invariant (adr/0043). Does the ENTRY block read `v` before anything that destroys
   the arrival registers anyway? Only then does the BC stash pay for itself. Past
   a call — or past the end of the entry block — the value has to come from its
   slot regardless, and the stash is a dead byte. The use test runs before the
   kind test so a call that reads `v` as an ARGUMENT still counts as a use. */
static int fclong_carry_pays(const Func *f, int v)
{
    if (f->n_bbs <= 0 || v < 0) return 0;
    const BB *bb = &f->bbs[0];
    for (int j = 0; j < bb->n_ops; j++) {
        const Op *o = &bb->ops[j];
        int u[16];
        int nu = ir_op_uses(o, u, (int)(sizeof u / sizeof u[0]));
        for (int i = 0; i < nu; i++) if (u[i] == v) return 1;
        switch (o->kind) {
        case IR_CALL: case IR_HCALL: case IR_ASM:
        case IR_ACC_BINOP: case IR_ACC_UNOP: case IR_ACC_CMP:
            return 0;
        default:
            break;
        }
    }
    return 0;
}

/* Both __z88dk_fastcall(1) arguments homed in the same register: tenants of
   it that reload from their slots (only possible when both keep one). */
static int fc1_shared_home(const Func *f)
{
    int A = ir_fastcall_de_arg_vreg(f), B = ir_fastcall_arg_vreg(f);
    if (A < 0 || B < 0 || !f->vreg_to_phys) return 0;
    PhysReg pa = ir_home_assigned(f, A), pb = ir_home_assigned(f, B);
    return pa != IR_PR_SPILL && pa == pb;
}

/* __z88dk_fastcall(1) fast entry: every register argument either spilled
   (pushed at the top of the frame, its slot) or in a slotless word home in
   DE, BC or an index register (one move before the frame allocation). Any
   other shape takes the general placement in emit_prologue. Sets L.fc1_fast
   and the auto-push flags; returns 1 if either changed (the slots then need
   assigning again). */
static int fc1_decide(Func *f)
{
    int was = L.fc1_fast;
    int da = ir_fastcall_de_arg_vreg(f), ha = ir_fastcall_arg_vreg(f);
    uint16_t fa = da >= 0 ? f->vregs[da].flags : 0, fh = ha >= 0 ? f->vregs[ha].flags : 0;
    L.fc1_fast = 0;
    if (da >= 0) {
        f->vregs[da].flags &= ~IR_VREG_AUTOPUSH;
        f->vregs[ha].flags &= ~IR_VREG_AUTOPUSH;
    }
    if (da >= 0 && !opt_disabled("fastcall1-fast")) {
        int ok = 1, r[2] = { da, ha }, slotted[2] = { 0, 0 };
        for (int i = 0; i < 2 && ok; i++) {
            int v = r[i], w = f->vregs[v].width;
            PhysReg ph = ir_home_assigned(f, v);
            if (w != 1 && w != 2) ok = 0;
            else if (ph == IR_PR_SPILL) {
                /* Slot dropped: it stays in the pair it arrived in, so the
                   other argument must not move into that pair. */
                if ((f->vregs[v].flags & IR_VREG_SLOT_UNUSED)
                    && (w != 2 || (v == da && ir_home_assigned(f, ha) == IR_PR_DE)))
                    ok = 0;
                continue;
            }
            else if (w != 2) ok = 0;
            else if (!(ph == IR_PR_DE || ph == IR_PR_BC
                       || ((ph == IR_PR_IX || ph == IR_PR_IY) && vreg_in_idx2(f, v))))
                ok = 0;
            /* [fastcall1-slotted] A register home that keeps a slot: the push
               writes the slot, then one move fills the home. */
            else if (ir_home_requires_slot(f, v)) {
                if (opt_disabled("fastcall1-slotted")) ok = 0;
                else slotted[i] = 1;
            }
        }
        /* Sharing one register is only sound when both keep a slot: then
           both are pushed and neither moves (see fc1_shared_home). */
        if (ok && fc1_shared_home(f) && !(slotted[0] && slotted[1])) ok = 0;
        if (ok) {
            L.fc1_fast = 1;
            for (int i = 0; i < 2; i++)
                if (slotted[i] || (ir_home_assigned(f, r[i]) == IR_PR_SPILL
                    && !(f->vregs[r[i]].flags & IR_VREG_SLOT_UNUSED)))
                    f->vregs[r[i]].flags |= IR_VREG_AUTOPUSH;
        }
    }
    return was != L.fc1_fast
        || (da >= 0 && (fa != f->vregs[da].flags || fh != f->vregs[ha].flags));
}

/* __z88dk_fastcall(1) fast entry: move a register argument from the pair it
   arrived in ("hl" or "de") to its slotless word home (BC, DE or an index
   register). */
static void fc1_move_from(FILE *out, Func *f, int v, const char *pair)
{
    PhysReg ph = ir_home_assigned(f, v);
    int from_hl = pair[0] == 'h';
    if (ph == IR_PR_BC) {
        if (from_hl) emit_hl_to_bc(out);
        else { emit(out, "ld\tb,d"); emit(out, "ld\tc,e"); }
    } else if (ph == IR_PR_DE) {
        if (from_hl) emit_ex_de_hl(out);       /* only when DE is already free */
    } else {                                   /* IX / IY */
        emit(out, "push\t%s", pair);
        emit(out, "pop\t%s", vreg_idx_name(f, v));
    }
}

/* Place a register-passed argument, now in DE, in its allocated home: a
   register move (free when the home is DE), an index register, or a slot
   store. A register home that also has a slot (a ranged home, ADR 0027) gets
   the slot written too. */
static void place_reg_arg_from_de(FILE *out, Func *f, int v)
{
    /* A register home over part of the function (a ranged home, ADR 0027)
       still reads the slot elsewhere: write it first. store_hl leaves the
       value in DE, as the moves below expect. */
    if (f->vregs[v].width == 2 && f->vreg_spill_slot
        && f->vreg_spill_slot[v] >= 0
        && (vreg_is_pr_de(f, v) || vreg_in_pr_bc(f, v)
            || vreg_in_idx2(f, v)
            || ir_home_assigned(f, v) == IR_PR_HL)) {
        emit_ex_de_hl(out);
        store_hl(out, f, v);
    }
    if (f->vregs[v].width == 1) {
        emit(out, "ld\ta,e");                /* low byte */
        if (vreg_in_register_pool(f, v) && !vreg_in_idx2(f, v)
            && !vreg_in_exx(f, v))
            cache_a(v);
        else
            store_a_byte(out, f, v);
    } else if (vreg_is_pr_de(f, v)) {
        cache_de(v);                   /* already in DE — no move */
    } else if (vreg_in_pr_bc(f, v)) {
        emit(out, "ld\tb,d");
        emit(out, "ld\tc,e");
        cache_bc(v);
    } else if (vreg_in_idx2(f, v)) {
        /* An index-register home (a read-only parameter): the body reads
           the index register, never HL. */
        emit_ex_de_hl(out);
        emit_hl_to_idx_word(out, f, v);
        invalidate_hl_cache();
        cache_hl(v);
    } else if (vreg_in_register_pool(f, v)) {   /* PR_HL */
        emit_ex_de_hl(out);
        cache_hl(v);
    } else {                                 /* spill slot */
        emit_ex_de_hl(out);
        store_hl(out, f, v);
    }
}

/* A vreg homed in DE or in one of its halves. */
static int reg_arg_home_in_de(const Func *f, int v)
{
    if (vreg_is_pr_de(f, v)) return 1;
    PhysReg p = byte_home_phys(f, v);
    return p == IR_PR_E || p == IR_PR_D;
}

static void emit_prologue(FILE *out, Func *f)
{
    /* Register-save prologue: interrupt enter, critical enter, then frame
       push. Matching teardown in lower_ret. */
    if (f->is_interrupt) {
        /* Rabbit has no ei. A bare interrupt restores priority with ipres. A critical interrupt keeps the
           priority the hardware gave it, as sccz80's gen_interrupt_enter does. */
        if (IS_RABBIT()) {
            if (!(f->flags & CRITICAL) && f->interrupt_irq < 0)
                emit(out, "ipres");
        } else if (!(f->flags & CRITICAL) && f->interrupt_irq < 0)
            emit(out, "ei");
        emit(out, "push\taf");
        emit(out, "push\tbc");
        emit(out, "push\tde");
        emit(out, "push\thl");
        /* 8080, 8085, VM1 and gbz80 have no IX or IY. */
        if (!IS_808x() && !IS_GBZ80()) {
            emit(out, "push\tix");
            emit(out, "push\tiy");
        }
    } else if (f->flags & CRITICAL) {
        /* Rabbit: ipset 3 (no data-stack push); gbz80/8080: bare di — the IFF
           state can't be read back (no asm_cpu_push_di), so leave re-enables
           unconditionally with ei (no stack push, no frame offset); z80 (and
           8085, which expands the z80 form) save DI state on the stack via
           l_push_di (frame offsets account for the 2 bytes). */
        if (IS_RABBIT())
            emit(out, "ipset\t3");
        else if (!CPU_HAS_DI_SAVE())
            emit(out, "di");
        else
            emit(out, "call\tl_push_di");
    }
    if (frame_has_saved_fp(f))      /* gen_push_frame: preserve caller's IX */
        emit(out, "push\t%s", frame_reg());
    if (frame_has_saved_iy(f))      /* idx3: preserve caller's IY (callee-saved),
                                       below the return address / above the frame */
        emit(out, "push\tiy");
    if (frame_has_saved_ix(f)) /* sp-mode fn that uses IX: preserve the caller's
                                       IX (callee-saved — frame ptr for fp/sdcc
                                       callers, #13-flip's fp caller) */
        emit(out, "push\tix");
    if (frame_has_saved_althl(f))   /* VM1 idx2 home: preserve the caller's h'l'.
                                       Pushed last, so it pops first. */
        emit(out, "push\thl'");
    if (frame_has_debug_fp(f))      /* no-IX -debug: chain __debug_framepointer.
                                       Pushes 2 bytes, preserves HL (fastcall arg),
                                       clobbers BC — must precede the fastcall/sc1
                                       register stash below and the frame alloc. */
        emit(out, "call\tl_debug_push_frame");

    /* FRAMEPTR setup. Point IX at entry-sp when FP addressing is active;
       must be set BEFORE the frame alloc so it captures sp between locals
       and caller's frame for full [-128,+127] reach per slot. Teardown is
       ours too (IR emits `ret` directly, gen_pop_frame doesn't fire). */
    if (fp_active(f) && !L.cur_frameless) {
        const char *fr = frame_reg();
        if (IS_KC160()) {
            /* kc160: IX/IY = SP in one op (`ld ix,sp` ED 06 / `ld iy,sp` ED 16),
               vs the generic `ld <fr>,0; add <fr>,sp`. */
            emit(out, "ld\t%s,sp", fr);
        } else {
            emit(out, "ld\t%s,0", fr);
            emit(out, "add\t%s,sp", fr);
        }
    }
    /* Fastcall arg arrives in HL (width 1/2), DEHL (width 4), or the
       memory accumulator fa / __i64_acc (width 5/6/8) — not on the caller
       stack. The frame alloc below clobbers HL, so stash the register
       cases across it: width 1/2 → DE (free); width 4 → the low half in BC
       (free at fastcall entry — only DEHL holds the arg), DE keeps the high
       half. A wide acc arg is memory-resident and survives the frame alloc,
       so it needs no stash. Placed into the param's home after the frame. */
    int fc_vreg = ir_fastcall_arg_vreg(f);
    int fc_autopush = (fc_vreg >= 0)
                   && (f->vregs[fc_vreg].flags & IR_VREG_AUTOPUSH);
    int autopush_bytes = 0;
    if (L.fc1_fast) {
        /* __z88dk_fastcall(1), A in DE and B in HL: push the spilled ones (B
           first: its slot sits above A's), then move each register-homed one
           into its home. The frame allocation below touches neither BC, DE nor
           the index registers. B into DE waits for A to leave DE. */
        int A = ir_fastcall_de_arg_vreg(f), B = fc_vreg;
        int pa = (f->vregs[A].flags & IR_VREG_AUTOPUSH) != 0;
        if (fc_autopush) { emit(out, "push\thl"); autopush_bytes += 2; }
        if (pa)          { emit(out, "push\tde"); autopush_bytes += 2; }
        /* A spilled one stays where it arrived (pushed or not); one with a
           register home moves there, pushed too when it keeps a slot. */
        int shared = fc1_shared_home(f);
        int ra = ir_home_assigned(f, A) != IR_PR_SPILL && !shared;
        int rb = ir_home_assigned(f, B) != IR_PR_SPILL && !shared;
        if (rb && ir_home_assigned(f, B) == IR_PR_DE) {
            if (ra) fc1_move_from(out, f, A, "de");
            emit_ex_de_hl(out);
        } else {
            if (rb) fc1_move_from(out, f, B, "hl");
            if (ra) fc1_move_from(out, f, A, "de");
        }
    } else if (fc_autopush) {
        /* Materialise the param on the stack at the TOP of the frame: push it
           here (after any IX setup, before the frame alloc) so it lands just
           below the return address / saved IX. width 4 → `push de; push hl`
           leaves L,H,E,D low→high = correct little-endian long; width 2 →
           `push hl`. The push IS the store — no stash, no reconstruct, and it
           drops out of the frame alloc below. */
        int w = f->vregs[fc_vreg].width;
        if (w == 4) {
            emit(out, "push\tde"); emit(out, "push\thl"); autopush_bytes = 4;
            /* [IR_FCLONG_CARRY] The push materialised the slot but left the whole
               long in DE:HL. Stash the low half in BC (free at fastcall entry) to
               re-establish the DEHL cache invariant "BC = low half", so the first
               read is served from registers instead of reloading the 4 bytes we
               just pushed. One `ld bc,hl` buys a 12-byte (ix+d) pair reload. */
            if (fclong_carry_pays(f, fc_vreg))
                emit_hl_to_bc(out);
        }
        else        { emit(out, "push\thl");                        autopush_bytes = 2; }
    } else if (fc_vreg >= 0) {
        int w = f->vregs[fc_vreg].width;
        if (w == 4) {
            emit_hl_to_bc(out);          /* low half → BC */
        } else if (ir_fastcall_de_arg_vreg(f) >= 0) {
            emit_hl_to_bc(out);          /* __z88dk_fastcall(1): DE holds the other arg */
        } else if (w <= 2) {
            emit_ex_de_hl(out);      /* arg → DE */
        }
        /* w > 4: fa / __i64_acc is in memory, no register stash needed. */
    }

    /* __sdcccall(1) args arrive in registers: 1st in A (char) / HL (int),
       2nd in DE. Stash the 1st across the frame alloc — A survives it, but
       HL is clobbered, so move HL→BC (free at entry; DE holds the 2nd). */
    int sc1 = (f->flags & SDCCCALL1) != 0;
    int sc1_p1 = -1, sc1_p2 = -1, sc1_ok = 1;
    Sc1Reg sc1_r1 = SC1_STACK, sc1_r2 = SC1_STACK;
    if (sc1) {
        sdcccall1_params(f, &sc1_p1, &sc1_p2, &sc1_r1, &sc1_r2, &sc1_ok);
        if (sc1_ok && sc1_r1 == SC1_HL) {
            emit_hl_to_bc(out);          /* 1st (int) → BC across frame alloc */
        } else if (sc1_ok && sc1_r1 == SC1_DEHL) {
            emit_ex_de_hl(out);      /* sc1 HLDE -> native DEHL (HL=lo, DE=hi) */
            emit_hl_to_bc(out);          /* low half → BC across frame alloc */
        } else if (sc1_ok && sc1_r2 == SC1_L) {
            emit(out, "ld\tc,l");        /* 2nd char (L) → C across frame alloc
                                            (1st char in A survives) */
        }
    }

    /* Allocate the frame. An auto-pushed param already occupies the top
       `autopush_bytes` of the frame (materialised by the push above), so
       allocate only the remainder; the epilogue still reclaims the full
       frame_size (the push included). */
    int alloc_size = f->frame_size - autopush_bytes;
    int sff = 0;
    if (alloc_size > 0) {
        if (gb_small_frame(alloc_size)) {
            emit(out, alloc_size == 2 ? "push\taf" : "dec\tsp");
        } else if (use_add_sp(f, -alloc_size, 0)) {
            emit_add_sp_chain(out, -alloc_size);
        } else if ((sff = small_frame_form(alloc_size, fc_autopush || L.fc1_fast)) == 2) {
            for (int k = 0; k < 4; k++) emit(out, "dec\tsp");
        } else if (alloc_size <= 4 && !sff) {
            /* Small frame: reserve with `push af` (2 bytes) + `dec sp` (1) — 1-2
               instructions vs the 5-byte `ld hl,-N; add hl,sp; ld sp,hl`, and
               clobbers no register (push af leaves A/F unchanged; the ld-hl form
               destroys HL). The pushed garbage becomes frame slots, overwritten
               by spills before any read (same as the ld-hl form leaves garbage). */
            int n = alloc_size;
            while (n >= 2) { emit(out, "push\taf"); n -= 2; }
            if (n) emit(out, "dec\tsp");
        } else {
            /* The frame register was set before any auto-pushed param. The
               full frame size, not alloc_size, is its displacement. */
            if (IS_EZ80() && fp_active(f) && !L.cur_frameless
                && fp_offset_fits(-f->frame_size)) {
                emit(out, "lea\thl,%s-%d", frame_reg(), f->frame_size);
            } else {
                emit(out, "ld\thl,-%d", alloc_size);
                emit(out, "add\thl,sp");
            }
            emit(out, "ld\tsp,hl");
        }
    }

    if (L.fc1_fast) {
        /* Both args are where they live: a pushed one is its slot, a moved one
           its register. Only the beliefs are left to set. */
        int A = ir_fastcall_de_arg_vreg(f), B = fc_vreg;
        invalidate_hl_bc();
        invalidate_de_cache();
        for (int i = 0; i < 2 && !fc1_shared_home(f); i++) {
            int v = i ? B : A;
            PhysReg ph = ir_home_assigned(f, v);
            if (ph == IR_PR_BC) cache_bc(v);
            else if (ph == IR_PR_DE) cache_de(v);
        }
        /* A push leaves the register as it was: a pushed word is still in
           the pair it arrived in. DE survives every frame allocation; HL only
           the small forms (none, `push af`, `dec sp`), as for the one-argument
           auto-push. */
        if (!opt_disabled("fastcall1-keep")) {
            int sa = ir_home_assigned(f, A) == IR_PR_SPILL;
            int sb = ir_home_assigned(f, B) == IR_PR_SPILL;
            if (sa && f->vregs[A].width == 2)
                cache_de(A);
            if (sb && f->vregs[B].width == 2 && alloc_size <= 4)
                hl_about_to_change(B);
        }
    } else if (fc_autopush) {
        /* Already materialised on the stack (its slot IS the pushed word). `push hl` left the param in HL; whether
           it survives depends on the FRAME ALLOC (`ld hl,-N` destroys HL; `dec sp`/`push af` (alloc_size<=4) and a
           zero-size alloc do not). When HL is preserved and the param fits (width<=2), advertise HL=param so the
           first use reads from HL instead of reloading the slot just pushed. Autopush fires only for a SOLE
           fastcall param, so no caller-stack read can race this belief. A byte's high half may be junk, but
           width-1 reads go through load_byte_to_a and any widen re-zeroes H. */
        if (alloc_size <= 4 && f->vregs[fc_vreg].width <= 2)
            hl_about_to_change(fc_vreg);
        else
            invalidate_hl_bc();
        invalidate_de_cache();
        /* [IR_FCLONG_CARRY] DE still holds the high half and BC the low one (the
           stash above); the frame alloc touches neither. Claim DEHL last —
           invalidate_de_cache/invalidate_hl_cache both clear rs.dehl. When the
           alloc also left HL intact, say so: the cache hit then emits nothing at
           all rather than `ld hl,bc`. */
        if (f->vregs[fc_vreg].width == 4
            && fclong_carry_pays(f, fc_vreg)) {
            if (alloc_size <= 4) hl_about_to_change(fc_vreg);
            cache_dehl(fc_vreg);
        }
    } else if (fc_vreg >= 0 && f->vregs[fc_vreg].width > 4) {
        /* wide (acc-tier) arg: still in fa / __i64_acc (memory) — store it
           to the param's slot, like gen_ld_mem's wide path. */
        emit_acc_slot_addr(out, f, fc_vreg, 0);
        emit_acc_store_hl(out, f, fc_vreg);
        invalidate_hl_bc();
        *wide_acc_cell(f, fc_vreg) = fc_vreg;
    } else if (fc_vreg >= 0 && f->vregs[fc_vreg].width == 4) {
        /* width-4: the arg's high half survived in DE and the low half in BC
           (the pre-frame stash); HL was clobbered by the frame alloc.
           Reconstruct DEHL (low half from BC) and place it in the param's
           home (DEHL register or slot). */
        emit_bc_to_hl(out);
        store_dehl_finalize(out, f, fc_vreg);
    } else if (fc_vreg >= 0 && ir_fastcall_de_arg_vreg(f) >= 0) {
        /* __z88dk_fastcall(1): the first arg is in DE, the second was stashed
           in BC before the frame alloc. Place them one at a time through DE;
           the one whose home is DE goes last. */
        int da = ir_fastcall_de_arg_vreg(f);
        /* The saved arg sits on top of the frame while the other is placed:
           sp-relative slot accesses must step over it. */
        if (reg_arg_home_in_de(f, da)) {
            emit(out, "push\tde");
            L.cur_sp_adjust += 2;
            emit(out, "ld\td,b");
            emit(out, "ld\te,c");
            place_reg_arg_from_de(out, f, fc_vreg);
            invalidate_hl_cache();
            emit(out, "pop\tde");
            L.cur_sp_adjust -= 2;
            invalidate_de_cache();
            place_reg_arg_from_de(out, f, da);
        } else {
            emit(out, "push\tbc");
            L.cur_sp_adjust += 2;
            place_reg_arg_from_de(out, f, da);
            invalidate_hl_cache();
            emit(out, "pop\tde");
            L.cur_sp_adjust -= 2;
            invalidate_de_cache();
            place_reg_arg_from_de(out, f, fc_vreg);
        }
    } else if (fc_vreg >= 0) {
        /* The arg is now in DE (stashed before the frame alloc). */
        place_reg_arg_from_de(out, f, fc_vreg);
    }

    /* __sdcccall(1) register args → their (forced) spill slots. Place the
       2nd (DE) first: store_hl leaves the value in DE, so doing the 1st
       first would clobber the 2nd. The 1st int was stashed HL→BC above; a
       1st char survives the frame alloc in A. */
    if (sc1 && sc1_ok && sc1_r2 == SC1_L) {
        /* two chars: 1st in A, 2nd stashed in C. Distinct byte slots — order
           free; store 1st (A) then 2nd (via A). */
        if (sc1_p1 >= 0) store_a_byte(out, f, sc1_p1);
        if (sc1_p2 >= 0) { emit(out, "ld\ta,c"); store_a_byte(out, f, sc1_p2); }
        invalidate_hl_bc();
        invalidate_de_cache();
    } else if (sc1 && sc1_ok) {
        if (sc1_p2 >= 0) {                 /* 2nd arg in DE */
            emit_ex_de_hl(out);
            store_hl(out, f, sc1_p2);
        }
        if (sc1_p1 >= 0) {
            if (sc1_r1 == SC1_A) {         /* 1st char in A */
                store_a_byte(out, f, sc1_p1);
            } else if (sc1_r1 == SC1_DEHL) { /* 1st long: low in BC, high in DE */
                emit_bc_to_hl(out);        /* native DEHL: HL=low (from BC) */
                store_dehl_finalize(out, f, sc1_p1);
            } else {                       /* 1st int stashed in BC */
                emit_bc_to_hl(out);
                store_hl(out, f, sc1_p1);
            }
        }
        invalidate_hl_bc();
        invalidate_de_cache();
    }

    /* Copy caller-pushed args into our local frame slots so the rest of
       the lowerer can treat params identically to other vregs. Push order
       determines the layout: SMALLC / CALLEE push left-to-right (param0
       deepest → HIGHEST sp offset); STDC (and __z88dk_sdccdecl, which is
       flagged __stdc) pushes right-to-left (param0 on top → LOWEST offset,
       just above the return address). */
    int args_total = param_stack_width(f);
    int rl_layout = !(f->flags & SMALLC) && !(f->flags & CALLEE)
                  && !(f->flags & FASTCALL);
    /* When entry pushed IX (frame_has_saved_fp), the saved IX sits between
       the locals and the return address — args start 2 bytes higher. A
       long long return adds a stuffed pointer just above the return
       address, shifting args up another 2. */
    int retaddr_off = f->frame_size + (frame_has_saved_fp(f) ? 2 : 0)
                    + (frame_has_saved_iy(f) ? 2 : 0)   /* saved IY (idx3) */
                    + (frame_has_saved_althl(f) ? 2 : 0) /* saved h'l' (VM1 idx2) */
                    + (frame_has_saved_ix(f) ? 2 : 0)  /* [#13] flipped-fn saved IX */
                    + (f->returns_longlong ? 2 : 0)
                    /* Interrupt saves: zinterruptoffset is 8 with no
                       IX or IY, else 12. A critical word is stored
                       only when the CPU can read the enable flag. */
                    + (f->is_interrupt ? zinterruptoffset(NULL)
                       : ((f->flags & CRITICAL)
                          && CPU_HAS_DI_SAVE() ? 2 : 0));
    /* R→L: walk up from just above the return address; L→R: walk down
       from the top of the arg block. __z88dk_params_offset(N) (and TICALC
       banked) inserts N extra bytes below the params. */
    int base = retaddr_off + 2 + f->params_offset;
    int caller_off = rl_layout ? base : (base + args_total);

    /* Walk PARAM vregs in declaration order (creation order). */
    int param_count = 0;
    for (int i = 0; i < f->n_vregs; i++) {
        VReg *v = &f->vregs[i];
        if (!(v->flags & IR_VREG_PARAM)) continue;
        if (ir_is_reg_arg(f, v->id)) continue;  /* fastcall arg(s): placed from HL/DE above */
        if (sc1 && sc1_ok && (v->id == sc1_p1 || v->id == sc1_p2))
            continue;                     /* sc1 register arg: placed above */
        param_count++;
        int width = (v->width > 0) ? v->width : 2;
        /* Char params are pushed as int (2 bytes) by smallc; consume
           2 caller-bytes but only store the low byte into the vreg.
           __z88dk_sdccdecl pushes a char as 1 byte. */
        int caller_w = (width == 1)
                     ? ((f->flags & (SDCCDECL | SDCCCALL1)) ? 1 : 2) : width;
        int poff;
        if (rl_layout) { poff = caller_off; caller_off += caller_w; }
        else           { caller_off -= caller_w; poff = caller_off; }
        /* idx2 resident param: load its value into the spare index
           register once here (read from the caller slot at poff, via HL).
           The body reads it with `push <idx>;pop de`, never touching the
           slot again. */
        if (vreg_in_idx2(f, v->id) && width == 2) {
            /* [idx-fill] Where the CPU can load the index pair straight from
               (hl), form only the ADDRESS and let it do the rest — the
               value never rides HL and there is no push/pop. See
               emit_idx_word_from_hl_ptr. */
            /* [idx-fill] fp mode: the caller slot is at a known displacement
               from the frame register. IX is pointed at sp AFTER every
               callee-save push and BEFORE the frame alloc (see the FRAMEPTR
               setup above), so sp == IX - frame_size here and the param sits
               at (IX + poff - frame_size) — the same place the BC-homed param
               path reaches with `ld bc,(ix+6)`. One instruction, no address
               formation, no HL clobber. */
            if (emit_idx_word_from_frame(out, f, v->id,
                                         poff - f->frame_size))
                continue;      /* one instruction; clobbers neither HL nor A */
            if (emit_idx_word_from_sp(out, f, v->id, poff))
                continue;      /* kc160 sp-mode: same, straight off sp */
            if (IS_EZ80()) {
                               /* address only; `ld <idx>,(hl)` does the rest */
                emit(out, "ld\thl,%d", poff);
                emit(out, "add\thl,sp");
                emit_idx_word_from_hl_ptr(out, f, v->id);
                invalidate_hl_cache();
                continue;
            }
            load_sp_off_to_hl(out, poff);
            emit_hl_to_idx_word(out, f, v->id);
            invalidate_hl_cache();
            cache_hl(v->id);           /* the copy into the index leaves HL holding it */
            continue;
        }
        /* exx/alt-bank invariant param: load it into the alt pair ONCE. In the
           alt bank (`exx`) read the caller slot via the alt HL (scratch) into
           the home pair's halves, then swap back. sp is unchanged by exx, so
           poff is valid; the alt bank isn't stacked, so no offset shift. */
        if (vreg_in_exx(f, v->id) && width == 2) {
            emit(out, "exx");
            emit(out, "ld\thl,%d", poff);
            emit(out, "add\thl,sp");
            emit(out, "ld\t%s,(hl)", exx_half_lo(f));
            emit(out, "inc\thl");
            emit(out, "ld\t%s,(hl)", exx_half_hi(f));
            emit(out, "exx");
            continue;
        }
        /* Read-only params live in place on the caller's stack — no
           copy-in. slot_off() returns their caller offset directly so
           later loads/stores in the body walk into the caller frame. */
        if (v->flags & IR_VREG_PARAM_IN_PLACE) continue;
        if (width == 1) {
            /* Caller pushed a 2-byte int (or 1-byte sdcccall/sdcccdecl char);
               take its low byte. The raw `ld hl,poff;add hl,sp` clobbers HL
               to the caller-slot address, so invalidate the byte slot-address
               cache — else store_a_byte's inc/dec-from-cached-slot fast path
               would apply a delta to this (now unrelated) HL. */
            emit(out, "ld\thl,%d", poff);
            emit(out, "add\thl,sp");
            emit(out, "ld\ta,(hl)");
            invalidate_hl_cache();
            store_a_byte(out, f, v->id);
        } else if (width == 2) {
            load_sp_off_to_hl(out, poff);
            store_hl(out, f, v->id);
        } else if (width == 4) {
            /* Long param: read 4 bytes from caller stack into DEHL,
               then store_dehl to the local slot. */
            emit(out, "ld\thl,%d", poff);
            emit(out, "add\thl,sp");
            load_byte_adv(out, "c", 0);
            load_byte_adv(out, "b", 0);
            load_byte_adv(out, "e", 0);
            load_byte_adv(out, "d", 1);
            emit(out, "ld\thl,bc");
            store_dehl(out, f, v->id);
        } else {
            fprintf(stderr,
                "ir_lower: param vreg %d width %d not supported in prologue\n",
                v->id, width);
            continue;
        }
    }
    (void)param_count;

    /* PR_BC prologue init: load the PR_BC vreg whose first use comes
       earliest. Others are loaded on demand via emit_bc_reload
       (called from load_to_hl_adj / load_to_de).

       PARAM_IN_PLACE only — LOCAL PR_BC vregs get their BC stamp at the
       producer op, not at function entry. They have no slot
       allocated, so a prologue reload would read garbage. */
    int prologue_v = -1;
    int prologue_first = -1;
    for (int i = 0; i < f->n_vregs; i++) {
        if (ir_home_assigned(f, i) != IR_PR_BC) continue;
        if (!(f->vregs[i].flags & IR_VREG_PARAM_IN_PLACE)) continue;
        const LiveRange *lr = ir_live_range(f, i);
        int first = lr ? lr->start : 0;
        if (prologue_v < 0 || (first >= 0 && first < prologue_first)) {
            prologue_v = i;
            prologue_first = first;
        }
    }
    if (prologue_v >= 0)
        emit_bc_reload(out, f, prologue_v, 0);
}

/* Which src position the next op's lowerer loads to DEHL first, for the width-4 cache-hit / dead-safe
   lookahead: 0 (src[0]), 1 (src[1]) or -1 (no recognised DEHL load). Long IR_ADD pushes the RHS first (to
   pop it into BC after the LSW), so a variable-RHS ADD loads src[1] first; every other long binop loads
   src[0]. Const-RHS variants always load src[0] (the literal contributes via immediates). */
static int nxt_first_dehl_src(const Op *nxt)
{
    switch (nxt->kind) {
    case IR_ADD:
        return (nxt->src[1] >= 0) ? 1 : 0;
    case IR_SUB:
    case IR_AND: case IR_OR:  case IR_XOR:
    case IR_SHL: case IR_SHR: case IR_ROTL:
    case IR_NEG: case IR_NOT:
    case IR_ST_MEM:
        return 0;
    case IR_PUSH_DEHL_LONG:
        /* Reads src[0] from DEHL. The producer's store_dehl_finalize
           skips its slot spill (cur_dehl_dst_dead_safe machinery) —
           the push captures DEHL directly, no intermediate slot
           write. */
        return 0;
    case IR_MOV:
        /* A width-4 MOV copies src[0] via load_to_dehl (cache hit off the
           producer). When src is dead here, the producer's store is dead —
           the MOV does the single store to its own dst. */
        return 0;
    default:
        return -1;
    }
}

/* For a BR_ZERO/BR_COND at bb->ops[j]: is the tested value src[0] DEAD after the
   branch (not live-out, not addr-observable, no later in-BB use)? If so the
   zero-test needn't materialise the value in a register (the fall-through won't
   reuse it) — emit_test_zero can test a slot word in place. Mirror of
   def_dst_dead's liveness logic for the src side. */
static int br_value_dead_after(const Func *f, const BB *bb, int j)
{
    const Op *op = &bb->ops[j];
    if (op->kind != IR_BR_ZERO && op->kind != IR_BR_COND) return 0;
    int v = op->src[0];
    if (v < 0 || v >= f->n_vregs) return 0;
    if (f->vregs[v].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE)) return 0;
    if (bb->live_out && ir_bitset_get((const BitSet *)bb->live_out, v)) return 0;
    for (int k = j + 1; k < bb->n_ops; k++) {
        int u[16]; int nu = ir_op_uses(&bb->ops[k], u, (int)(sizeof u / sizeof u[0]));
        for (int i = 0; i < nu; i++) if (u[i] == v) return 0;
        if (bb->ops[k].dst == v) return 1;   /* redefined → old value dead */
    }
    return 1;
}

static int cmp_bytewise_mem_shape_ok(const Func *f, const Op *o);

/* Does the store through pointer `v` leave A alone? Only when a register holds
   the pointer: to read it from a slot may go through A. */
static int ptr_load_keeps_a(const Func *f, int v)
{
    return f->vreg_to_phys && f->vreg_to_phys[v] != IR_PR_SPILL
        && f->vreg_to_phys[v] != IR_PR_NONE
        && !(f->vregs[v].flags & IR_VREG_CALL_SPLIT);
}

/* Is the def at bb->ops[j] "dst-dead" — its result is consumed only from the
   HL/DEHL/A register cache and never re-read from a frame slot, so its spill
   store can be skipped? Pure (f, bb, j); the render sets L.la.cur_dst_dead from
   it, and the slot allocator's no-slot pruning reuses it (same predicate → the
   two never disagree on whether a slot is touched). Extracted verbatim from the
   render's inline computation. */
static int def_dst_dead(const Func *f, const BB *bb, int j)
{
    const Op *op = &bb->ops[j];
    if (op->dst < 0) return 0;
    int live_out_dst = bb->live_out
        && ir_bitset_get((const BitSet *)bb->live_out, op->dst);
    int addr_observable = (f->vregs[op->dst].flags
        & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE)) != 0;
    /* [home-dst-live] A value homed in BC or DE must be written to its home: a
       later op may read the home register rather than HL (an add whose other
       operand is in a slot loads that into HL and adds the home). Skipping the
       write left the home a step behind (idxderef fpcalls_sum, BC-homed sum,
       once nop-drop put two adds side by side). */
    if (f->vreg_to_phys && !opt_disabled("home-dst-live")
        && (f->vreg_to_phys[op->dst] == IR_PR_BC
            || f->vreg_to_phys[op->dst] == IR_PR_DE))
        return 0;
    /* An index register home too, where the next reader steps it in place:
       `r ^= a; r += b;` adds b to IY itself. */
    if (f->vreg_to_phys
        && (f->vreg_to_phys[op->dst] == IR_PR_IX
            || f->vreg_to_phys[op->dst] == IR_PR_IY)) {
        for (int k = j + 1; k < bb->n_ops; k++) {
            int uses[16];
            int nu = ir_op_uses(&bb->ops[k], uses, (int)(sizeof uses / sizeof uses[0]));
            int reads = 0;
            for (int u = 0; u < nu; u++) reads |= uses[u] == op->dst;
            if (reads && bb->ops[k].dst == op->dst) return 0;
            if (reads || bb->ops[k].dst == op->dst) break;
        }
    }
    /* Byte copy-loop idiom `while ((*d++ = v))` — a width-1 dst stored then
       zero-branched, no other use: rides A across both (see the render). */
    if (!addr_observable && !live_out_dst
        && f->vregs[op->dst].width == 1 && j + 2 < bb->n_ops) {
        const Op *st = &bb->ops[j + 1];
        const Op *br = &bb->ops[j + 2];
        if (st->kind == IR_ST_MEM && st->mem.kind == IR_MEM_VREG
            && st->src[0] == op->dst && st->mem.base != op->dst
            && !st->mem.bank_fn
            && ptr_load_keeps_a(f, st->mem.base)
            && (br->kind == IR_BR_ZERO || br->kind == IR_BR_COND)
            && br->src[0] == op->dst) {
            int only_two = 1;
            for (int k = j + 3; k < bb->n_ops && only_two; k++) {
                int uu[16];
                int nu2 = ir_op_uses(&bb->ops[k], uu,
                                     (int)(sizeof uu / sizeof uu[0]));
                for (int u = 0; u < nu2; u++)
                    if (uu[u] == op->dst) { only_two = 0; break; }
            }
            if (only_two) return 1;
        }
    }
    if (!addr_observable && !live_out_dst) {
        int safe = 1;
        int allow_cache_hit = 1;
        int cache_pos = 0;
        if (j + 1 < bb->n_ops && f->vregs[op->dst].width == 4) {
            int p = nxt_first_dehl_src(&bb->ops[j + 1]);
            if (p >= 0) cache_pos = p;
        }
        for (int k = j + 1; k < bb->n_ops && safe; k++) {
            int uses[16];
            int nu = ir_op_uses(&bb->ops[k], uses,
                                (int)(sizeof uses / sizeof uses[0]));
            int k_redefs_dst = 0;
            if (bb->ops[k].kind == IR_POSTSTEP
                || (bb->ops[k].kind == IR_LD_MEM
                    && bb->ops[k].mem.post_step != 0)) {
                int kd[2];
                int knd = ir_op_defs(&bb->ops[k], kd, 2);
                for (int d = 0; d < knd; d++)
                    if (kd[d] == op->dst) { k_redefs_dst = 1; break; }
            }
            for (int u = 0; u < nu; u++) {
                if (uses[u] != op->dst) continue;
                /* An int→acc conversion loads its int operand with
                   load_to_hl / load_to_dehl, so it is served by the cache the
                   same way (the operand sits in hcall->args, not src[]). */
                const Op *ko = &bb->ops[k];
                int conv_served = !opt_disabled("acc-conv-hl")
                    && ko->kind == IR_ACC_UNOP && ko->hcall
                    && ko->hcall->acc_subkind == ACC_SUB_INT2ACC
                    && ko->hcall->n_args == 1 && ko->hcall->args[0] == op->dst
                    && (f->vregs[op->dst].width == 2 || f->vregs[op->dst].width == 4)
                    /* A widen that waits for its partner's load and push reads the int
                       after the registers are gone. */
                    && acc_late_partner(f, bb, k, ko->hcall->ret_vreg) < 0;
                /* The fp slot-to-slot compare reads both operands in place,
                   whatever the registers hold. */
                int slot_cmp = ko->kind >= IR_CMP_ULT && ko->kind <= IR_CMP_UGE
                    && cmp_bytewise_mem_shape_ok(f, ko);
                int cache_served =
                    allow_cache_hit &&
                    k == j + 1 &&
                    !slot_cmp &&
                    !k_redefs_dst &&
                    (conv_served || ir_hl_arg_const(f, ko, op->dst) >= 0 ||
                     (ko->src[cache_pos] == op->dst &&
                      ko->src[1 - cache_pos] != op->dst));
                if (!cache_served) { safe = 0; break; }
                allow_cache_hit = 0;
            }
            if (!safe) break;
            if (bb->ops[k].kind == IR_PUSH_DEHL_LONG
                && bb->ops[k].src[0] == op->dst)
                break;
            int defs[2];
            int nd = ir_op_defs(&bb->ops[k], defs, 2);
            int redef = 0;
            for (int d = 0; d < nd; d++)
                if (defs[d] == op->dst) { redef = 1; break; }
            if (redef) break;
        }
        if (safe) return 1;
    }
    return 0;
}

/* Is op an HCALL whose one stacked operand is the pending inline push? Its own
   lowering takes that image off the stack, so the marker is not stale for
   anything the op produces. */
static int op_pops_inline_push(const Op *op)
{
    return !opt_disabled("f32-prepush-pop")
        && op->kind == IR_HCALL && op->hcall && op->hcall->n_stacked == 1
        && op->hcall->args[0] == L.la.cur_dehl_inline_push
        && L.cur_sp_adjust == L.la.cur_dehl_inline_push_base_sp;
}

/* [f32-prepush] May the 4-byte def of `v` at (bb, j) be pushed for its sole
   use, the stacked operand of a later HCALL in the block? The stack must stay
   LIFO up to that HCALL: no argument group, struct push, asm, switch, return,
   long push or PR_STACK park in the window, no value defined there outliving
   it, and no read there of a value pushed earlier and still pending. */
static int f32_prepush_ok(const Func *f, const BB *bb, int j, int v)
{
    int k = -1;
    for (int b2 = 0; b2 < f->n_bbs; b2++)
        for (int i = 0; i < f->bbs[b2].n_ops; i++) {
            const Op *o = &f->bbs[b2].ops[i];
            int u[16]; int nu = ir_op_uses(o, u, 16);
            for (int q = 0; q < nu; q++)
                if (u[q] == v) {
                    if (k >= 0 || &f->bbs[b2] != bb || i <= j) return 0;
                    k = i;
                }
        }
    if (k < 0) return 0;
    const Op *c = &bb->ops[k];
    if (c->kind != IR_HCALL || !c->hcall || c->hcall->n_stacked != 1
        || c->hcall->n_args < 1 || c->hcall->args[0] != v)
        return 0;
    for (int a = 1; a < c->hcall->n_args; a++)
        if (c->hcall->args[a] == v) return 0;
    int wdepth = 0;   /* argument groups opened and closed inside the window */
    for (int i = j + 1; i < k; i++) {
        const Op *o = &bb->ops[i];
        switch (o->kind) {
        case IR_PUSH_STRUCT: case IR_ASM: case IR_SWITCH:
        case IR_RET: case IR_PUSH_DEHL_LONG:
            return 0;
        case IR_PUSH_ARG:
            /* A call's arguments pushed above the value and popped by that call
               leave it where it was: allowed when the group opens and closes in
               the window (imm=1 marks a group's first push). */
            if (opt_disabled("f32-prepush-groups")) return 0;
            if (o->imm == 1) wdepth++;
            else if (wdepth == 0) return 0;
            break;
        case IR_CALL:
            if (!o->call) return 0;
            if (o->call->pre_pushed > 0) {
                if (opt_disabled("f32-prepush-groups") || wdepth == 0) return 0;
                wdepth--;
            }
            break;
        default: break;
        }
        int u[16]; int nu = ir_op_uses(o, u, 16);
        for (int q = 0; q < nu; q++) {
            if (u[q] < 0) continue;
            if (ir_home_at(f, u[q]) == IR_PR_STACK) return 0;
            for (int p = 0; p < dpp_n; p++) if (dpp_v[p] == u[q]) return 0;
        }
        int d[8]; int nd = ir_op_defs(o, d, 8);
        for (int q = 0; q < nd; q++) {
            if (d[q] < 0) continue;
            if (ir_home_at(f, d[q]) == IR_PR_STACK) return 0;
            const BitSet *after = (k + 1 < bb->n_ops) ? ir_op_live_in(bb, k + 1) : bb->live_out;
            if (!after || ir_bitset_get(after, d[q])) return 0;
        }
    }
    return wdepth == 0;
}

/* A later binary helper may have a short chain of wide load/helper operands
   between the producer and its stacked use.  The ordinary proof rejects the
   chain when one of those temporary operands is stack-homed, even though each
   temporary is consumed only by another HCALL and the existing HCALL lowering
   keeps its own argument pushes balanced. */
static int f32_hcall_chain_prepush_ok(const Func *f, const BB *bb, int j, int v)
{
    int consumer = -1;
    for (int b = 0; b < f->n_bbs; b++)
        for (int i = 0; i < f->bbs[b].n_ops; i++) {
            const Op *o = &f->bbs[b].ops[i];
            int u[16], nu = ir_op_uses(o, u, 16);
            for (int q = 0; q < nu; q++)
                if (u[q] == v) {
                    if (consumer >= 0 || &f->bbs[b] != bb || i <= j) return 0;
                    consumer = i;
                }
        }
    if (consumer < 0 || consumer <= j + 1) return 0;
    const Op *c = &bb->ops[consumer];
    if (c->kind != IR_HCALL || !c->hcall || c->hcall->n_stacked != 1
        || c->hcall->args[0] != v)
        return 0;
    /* Only the stacked operand is pushed. A value that is also another operand
       (`x * x`) would be read for that one from a slot it was never stored to. */
    for (int a = 1; a < c->hcall->n_args; a++)
        if (c->hcall->args[a] == v) return 0;
    for (int i = j + 1; i < consumer; i++) {
        const Op *o = &bb->ops[i];
        if (o->kind != IR_LD_MEM && o->kind != IR_HCALL) return 0;
        int d[8], nd = ir_op_defs(o, d, 8);
        for (int q = 0; q < nd; q++) {
            if (d[q] < 0 || f->vregs[d[q]].width != 4) return 0;
            const Op *u = find_unique_use(f, d[q]);
            if (!u || u->kind != IR_HCALL || !u->hcall) return 0;
        }
    }
    return 1;
}

/* Every read of `v` is an argument of an IR_HCALL (loaded with load_to_dehl). */
static int imm32_only_hcall_args(const Func *f, int v)
{
    int n = 0;
    for (int b = 0; b < f->n_bbs; b++)
        for (int j = 0; j < f->bbs[b].n_ops; j++) {
            const Op *o = &f->bbs[b].ops[j];
            int u[16]; int nu = ir_op_uses(o, u, 16);
            for (int k = 0; k < nu; k++) {
                if (u[k] != v) continue;
                if (o->kind != IR_HCALL || !o->hcall) return 0;
                n++;
            }
        }
    return n > 0;
}

/* A rematerialisable NO_SLOT def (a global address `ld hl,_sym` or an immediate)
   whose value is never read again IN ITS OWN BB. Its register materialisation is
   then dead: every reader rematerialises (a same-cost `ld rp,_sym`/`ld rp,K`),
   so emitting the def just to have its register clobbered before any same-BB read
   is pure waste — the classic loop-preheader `ld hl,_sym` the body overwrites
   before use. KEEP it when a same-BB reader exists (that reader can share the
   register); cross-BB readers rematerialise regardless, so skipping is at worst
   byte-neutral there and a win when the def is otherwise dead. */
static int remat_def_materialization_dead(const Func *f, const BB *bb, int j)
{
    const Op *op = &bb->ops[j];
    if (op->dst < 0 || !vreg_is_remat(f, op->dst)) return 0;
    /* [hcall-const-hl] Moved up to a block boundary (see the hoist before
       allocation): the ops after it overwrite HL, and the helper call
       rematerialises K into DE itself. */
    if (op->kind == IR_LD_IMM && op->remat_hoisted) return 1;
    for (int k = j + 1; k < bb->n_ops; k++) {
        int u[16];
        int nu = ir_op_uses(&bb->ops[k], u, (int)(sizeof u / sizeof u[0]));
        for (int i = 0; i < nu; i++)
            if (u[i] == op->dst) return 0;   /* same-BB reader → keep the def */
    }
    return 1;
}

/* A NO_SLOT byte rides A from its def to its consumer and is never written back, which is sound only when
   the consumer READS it from A and can never need to spill it. Terminal A-readers qualify: a memory store of
   the byte (ST_MEM) and a branch test (BR_ZERO/BR_COND), the copy-loop / `while (*s)` / `*d = *s` shapes.
   Byte ALU / MOV / widening consumers do NOT: their operand staging can `store_a_byte` an A-resident operand
   (gen_sub spills the subtrahend to free A), which with no slot lands below the frame or aborts (the
   umaxd.c:49 abort). Those keep their slot. */
static int no_slot_consumer_safe(const Func *f, const BB *bb, int j)
{
    int v = bb->ops[j].dst;
    if (j + 1 >= bb->n_ops) return 0;
    const Op *use = &bb->ops[j + 1];
    switch (use->kind) {
    case IR_ST_MEM:                       /* store the byte to memory */
        /* The base!=v aliasing guard only applies to a VREG (pointer) store —
           a SYM/absolute store has no base vreg (mem.base is unused/0, which
           would spuriously alias a value vreg that happens to be id 0). */
        return use->src[0] == v
            && (use->mem.kind != IR_MEM_VREG || use->mem.base != v);
    case IR_BR_ZERO:                      /* test the byte, branch */
    case IR_BR_COND:
        return use->src[0] == v;
    case IR_CONV_ZX:                      /* widen byte→int/long: reads the */
    case IR_CONV_SX:                      /* byte from A (`ld l,a; ld h,0` / */
        return use->src[0] == v;          /* sign-extend), never from a slot */
    case IR_CMP_EQ: case IR_CMP_NE:       /* byte compare vs an IMMEDIATE: the */
    case IR_CMP_LT: case IR_CMP_LE:       /* one register operand is read from */
    case IR_CMP_GT: case IR_CMP_GE:       /* A (`cp n`), no second operand to */
    case IR_CMP_ULT: case IR_CMP_ULE:     /* stage → A never spills to a slot. */
    case IR_CMP_UGT: case IR_CMP_UGE:     /* (A two-register compare CAN spill */
        return use->src[0] == v           /* an operand — excluded.) */
            && use->src[1] < 0;
    default:
        return 0;
    }
    (void)f;
}

/* Dead-slot pruning: flag byte SPILL vregs that never touch a frame slot, so
   ir_assign_slots reserves none (shrinking frame_size, often to 0). A byte vreg
   is A-only iff EVERY def is dst-dead AND feeds a terminal A-reader
   (no_slot_consumer_safe) — then lowering keeps each result in A, serves the use
   from the cache, and never spills it. Runs after ir_alloc (needs phys) and
   before ir_assign_slots. Word/wider temps keep the ss dead-store pass; this is
   the byte analogue the ss machinery doesn't cover. */
static void compute_no_slot_bytes(Func *f)
{
    for (int v = 0; v < f->n_vregs; v++) {
        VReg *vr = &f->vregs[v];
        if (vr->width != 1) continue;
        if (vr->flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE
                         | IR_VREG_PARAM | IR_VREG_PARAM_IN_PLACE)) continue;
        if (ir_home_assigned(f, v) != IR_PR_SPILL) continue;
        int n_defs = 0, all_dead = 1;
        for (int b = 0; b < f->n_bbs && all_dead; b++) {
            const BB *bb = &f->bbs[b];
            for (int j = 0; j < bb->n_ops; j++) {
                int defs[2];
                int nd = ir_op_defs(&bb->ops[j], defs, 2);
                int is_def = 0;
                for (int k = 0; k < nd; k++) if (defs[k] == v) { is_def = 1; break; }
                if (!is_def) continue;
                n_defs++;
                /* Only a plain single-dst def can be an A-only byte: a POSTSTEP
                   or post-step LD_MEM redefines its base too (multi-def) — never
                   the A-cached shape. def_dst_dead vets the value flow; the
                   consumer must be a terminal A-reader that never spills it. */
                if (bb->ops[j].dst != v || !def_dst_dead(f, bb, j)
                    || !no_slot_consumer_safe(f, bb, j)) {
                    all_dead = 0; break;
                }
            }
        }
        if (n_defs >= 1 && all_dead)
            vr->flags |= IR_VREG_NO_SLOT;
    }
}

/* Is `kind` a commutative long binop where swapping src[0] and src[1]
   preserves semantics? Used by the lookahead to rotate dst into the
   first-loaded src position so the DEHL cache hits. */
static int op_is_commutative(OpKind kind)
{
    return kind == IR_ADD || kind == IR_AND
        || kind == IR_OR  || kind == IR_XOR;
}

/* Word DE-home tentative-pick gate. ir_alloc() gives the home exclusive DE speculatively, a net loss if no
   resident region forms. Region formation needs slots + bb_alias, so it is decided here with the same
   compute_home_region the render uses; no region restores the saved pre-pick allocation and re-slots.
   MUST be re-run after EVERY ir_alloc(f) call: a [home-demote] retry's [home-rearb] step re-runs ir_alloc
   from scratch and can re-pick a word-home with no memory that an earlier pick failed this validation.
   Left unchecked the render believes DE is live across a span the body clobbers and a loop-carried value
   never counts down (countborrow.c hung under IR_BC_STEP_CALL). The gap is general, not specific to that gate. */
/* Does every loop block that reads or writes v lie inside [lo,hi], and is every def of v
   outside it an LD_IMM or MOV? Those are the defs that note the home resident and dirty;
   any other (a NEG, a shift) leaves the slot stale for the preheader's re-home to read. */
static int home_region_covers_loops(const Func *f, int v, int lo, int hi)
{
    for (int b = 0; b < f->n_bbs; b++) {
        if (b >= lo && b <= hi) continue;
        const BB *bb = &f->bbs[b];
        for (int j = 0; j < bb->n_ops; j++) {
            const Op *o = &bb->ops[j];
            int d[8], nd = ir_op_defs(o, d, 8);
            for (int k = 0; k < nd; k++)
                if (d[k] == v && o->kind != IR_LD_IMM && o->kind != IR_MOV) return 0;
        }
    }
    for (int b = 0; b < f->n_bbs; b++) {
        if (b >= lo && b <= hi) continue;
        const BB *bb = &f->bbs[b];
        if (!bb_in_loop(f, bb)) continue;
        for (int j = 0; j < bb->n_ops; j++) {
            int d[8], u[16];
            int nd = ir_op_defs(&bb->ops[j], d, 8), nu = ir_op_uses(&bb->ops[j], u, 16);
            for (int k = 0; k < nd; k++) if (d[k] == v) return 0;
            for (int k = 0; k < nu; k++) if (u[k] == v) return 0;
        }
    }
    return 1;
}
static int whome_rejected;   /* [de-rearb] this lowering rejected a DE pick */
/* The retry below exists for the shift-and-test shape: a loop-carried word a
   constant shift redefines in place (`v >>= 1`). A general home kept for any
   other shape exposes unrelated latent faults (a Rabbit/kc160 counter home
   rehomed from its stale slot at the loop top), so the retry is discarded for
   those and the proven fallback stands. */
static int word_home_is_shift_loop(const Func *f, int v)
{
    if (v < 0 || v >= f->n_vregs || f->vregs[v].width != 2) return 0;
    for (int b = 0; b < f->n_bbs; b++)
        for (int j = 0; j < f->bbs[b].n_ops; j++) {
            const Op *o = &f->bbs[b].ops[j];
            if ((o->kind == IR_SHR || o->kind == IR_SHL || o->kind == IR_SHL_CXOR) && o->dst == v
                && o->src[0] == v && o->src[1] < 0)
                return 1;
        }
    return 0;
}
/* ---- DEHL region: selection, entry load, exit flush ---- */
static void dh_free(void)
{
    free(dh.in); free(dh.pre);
    dh.in = dh.pre = NULL;
    dh.home = dh.hdr = -1; dh.cnt = -1; dh.cnt_imm = 0; dh.n = 0; dh.active = 0;
}

/* A byte loop counter whose step and test leave HL, DE and BC alone: an index-
   register half, or an (ix+d) frame byte. (An sp-frame slot is read through HL.) */
static int dh_try_cnt = -1;     /* a counter the loop under test would keep in B */
static int dh_counter_base_ok(const Func *f, int c)
{
    if (c < 0 || c >= f->n_vregs) return 0;
    const VReg *vr = &f->vregs[c];
    if (vr->width != 1 || (vr->flags & (IR_VREG_VOLATILE | IR_VREG_ADDR_TAKEN))) return 0;
    if (idxhalf_phys(f, c) != IR_PR_NONE) return 1;
    return ir_home_assigned(f, c) == IR_PR_SPILL && fp_active(f) && !IS_GBZ80()
        && !L.cur_frameless && slot_off(f, c) >= 0
        && fp_offset_fits(slot_ix_off(f, c))
        && !(vr->flags & (IR_VREG_NO_SLOT | IR_VREG_DEAD_SPILL));
}

static int dh_counter_ok(const Func *f, int c)
{
    return c == dh_try_cnt || dh_counter_base_ok(f, c);
}

/* May counter `cnt` live in B for loop `in`? B is free once the value is in DE:HL and BC is
   not wanted by anything the loop uses. The counter is read only by its own step and the back
   test and the phantom zero guard, and set by one `ld K` in a preheader; dead after the loop. */
static int cnt_b_ok(const Func *f, const char *in, const char *pre, int hdr, int cnt, int *imm)
{
    if (cnt < 0 || cnt >= f->n_vregs) return 0;
    const VReg *cv = &f->vregs[cnt];
    /* A word counter is the 8085's K-flag countdown (`dec hl; jp nk`): it starts at N-1 and the
       loop ends on -1, so B starts at N and ends on zero. */
    if ((cv->width != 1 && !(cv->width == 2 && CPU_HAS_JP_K())) || ir_home_assigned(f, cnt) != IR_PR_SPILL
        || (cv->flags & (IR_VREG_VOLATILE | IR_VREG_ADDR_TAKEN | IR_VREG_PARAM))) return 0;
    int n = f->n_bbs, init = -1, dec = 0, test = 0, ktrip = 0;
    for (int b = 0; b < n; b++)
        for (int j = 0; j < f->bbs[b].n_ops; j++) {
            const Op *o = &f->bbs[b].ops[j];
            int u[16], nu = ir_op_uses(o, u, 16), dd[8], nd = ir_op_defs(o, dd, 8);
            int rd = 0, wr = 0;
            for (int q = 0; q < nu; q++) if (u[q] == cnt) rd = 1;
            for (int q = 0; q < nd; q++) if (dd[q] == cnt) wr = 1;
            if (!rd && !wr) continue;
            if (o->kind == IR_DEC && o->dst == cnt && o->src[0] == cnt && in[b]) { dec++; continue; }
            if (o->kind == IR_BR_COND && o->src[0] == cnt && in[b] && o->label == hdr) {
                if (o->imm == IR_BRCOND_KTRIP) ktrip = 1;
                test++; continue;
            }
            if (o->kind == IR_BR_ZERO && o->imm == IR_BRZ_PHANTOM && !wr) continue;
            if (o->kind == IR_LD_IMM && o->dst == cnt && !o->imm_sym && !rd && pre[b]
                && o->imm >= 0 && o->imm <= 255 && init < 0) { init = (int)o->imm; continue; }
            return 0;
        }
    if (dec != 1 || test != 1 || init < 0) return 0;
    if (cv->width == 2) { if (!ktrip || init > 254) return 0; init += 1; }
    else if (ktrip || init < 1) return 0;
    /* dead on every edge out of the loop */
    for (int b = 0; b < n; b++) {
        if (!in[b]) continue;
        for (int k = 0; k < ir_bb_n_succ(&f->bbs[b]); k++) {
            int t = ir_bb_succ_at(&f->bbs[b], k);
            if (t < 0 || t >= n || in[t]) continue;
            if (!f->bbs[t].live_in || ir_bitset_get((const BitSet *)f->bbs[t].live_in, cnt)) return 0;
        }
    }
    /* nothing held in BC is live through, or used in, the loop */
    for (int v = 0; v < f->n_vregs; v++) {
        PhysReg pv = ir_home_assigned(f, v);
        if (pv != IR_PR_BC && pv != IR_PR_B && pv != IR_PR_C) continue;
        const BB *h = &f->bbs[hdr];
        if (h->live_in && ir_bitset_get((const BitSet *)h->live_in, v)) return 0;
        for (int b = 0; b < n; b++) {
            if (!in[b]) continue;
            for (int j = 0; j < f->bbs[b].n_ops; j++) {
                const Op *o = &f->bbs[b].ops[j];
                int u[16], nu = ir_op_uses(o, u, 16), dd[8], nd = ir_op_defs(o, dd, 8);
                for (int q = 0; q < nu; q++) if (u[q] == v) return 0;
                for (int q = 0; q < nd; q++) if (dd[q] == v) return 0;
            }
        }
    }
    *imm = init;
    return 1;
}

/* `o` is `h = t OP imm` with t the shifted temp. */
static int dh_tmp_consumer(const Op *o, int h, int t)
{
    return (o->kind == IR_OR || o->kind == IR_XOR || o->kind == IR_AND)
        && o->dst == h && o->src[0] == t && o->src[1] == -1 && !o->imm_sym;
}

/* May this op sit in the region of home `h`? `j` is its index in `bb`. */
static int dh_op_ok(const Func *f, const BB *bb, int j, int h, const char *in)
{
    const Op *o = &bb->ops[j];
    switch (o->kind) {
    case IR_NOP: case IR_BR:
        return 1;
    case IR_BR_COND: case IR_BR_ZERO:
        if (o->label < 0 || o->label >= f->n_bbs || !in[o->label]) return 0;
        if (dh_counter_ok(f, o->src[0])) return 1;
        /* the test of the previous op */
        return j > 0 && bb->ops[j - 1].kind == IR_AND && bb->ops[j - 1].dst == o->src[0]
            && find_unique_use(f, o->src[0]) == o;
    case IR_DEC: case IR_INC:
        return o->dst == o->src[0] && dh_counter_ok(f, o->dst);
    case IR_SHL_CXOR:
        return o->dst == h && o->src[0] == h;
    case IR_SHL: case IR_SHR:
        if (o->src[0] != h || o->src[1] != -1 || o->imm_sym
            || (o->imm & 0x1f) < 1 || (o->imm & 0x1f) > 4
            || (o->kind == IR_SHR && (o->imm & ~(int64_t)0x1f))
            || (o->kind == IR_SHR && !CPU_HAS_CB_SHIFTS()))      /* srl/rr need the CB group */
            return 0;
        if (o->dst == h) return 1;
        /* into a temp whose only reader is the next in-place bit-op on the home */
        return o->dst >= 0 && f->vregs[o->dst].width == 4 && j + 1 < bb->n_ops
            && dh_tmp_consumer(&bb->ops[j + 1], h, o->dst)
            && find_unique_use(f, o->dst) == &bb->ops[j + 1];
    case IR_OR: case IR_XOR:
        return o->dst == h && o->src[1] == -1 && !o->imm_sym
            && (o->src[0] == h
                || (j > 0 && (bb->ops[j - 1].kind == IR_SHL || bb->ops[j - 1].kind == IR_SHR) && bb->ops[j - 1].dst == o->src[0]
                    && dh_tmp_consumer(o, h, o->src[0])));
    case IR_AND: {
        if (o->src[1] != -1 || o->imm_sym) return 0;
        if (o->dst == h && o->src[0] != h)
            return j > 0 && (bb->ops[j - 1].kind == IR_SHL || bb->ops[j - 1].kind == IR_SHR) && bb->ops[j - 1].dst == o->src[0]
                && dh_tmp_consumer(o, h, o->src[0]);
        if (o->src[0] != h) return 0;
        if (o->dst == h) return 1;
        /* the single-byte mask whose only reader is the branch right after it */
        uint32_t k = (uint32_t)o->imm; int nzc = 0;
        for (int i = 0; i < 4; i++) if ((k >> (8 * i)) & 0xff) nzc++;
        if (nzc != 1 || j + 1 >= bb->n_ops) return 0;
        const Op *br = &bb->ops[j + 1];
        return (br->kind == IR_BR_ZERO || br->kind == IR_BR_COND) && br->src[0] == o->dst
            && find_unique_use(f, o->dst) == br;
    }
    default:
        return 0;
    }
}

/* The natural loop of the back edge latch -> hdr, when it is a region candidate: one entry,
   through the header, each entry edge an unconditional last-op BR; every exit an unconditional
   last-op BR. Returns the size in blocks (0 = not a candidate) with the member and preheader
   marks in *pin / *ppre (caller frees). */
static int region_loop(const Func *f, int latch_id, int hdr, char **pin, char **ppre)
{
    int n = f->n_bbs, i = latch_id;
    char *in = calloc((size_t)n, 1); int *stk = malloc((size_t)n * sizeof(int));
    char *pre = calloc((size_t)n, 1);
    if (!in || !stk || !pre) { free(in); free(stk); free(pre); return 0; }
    int sp = 0, size = 0, ok = 1;
    in[hdr] = 1;
    if (i != hdr) { in[i] = 1; stk[sp++] = i; }
    while (sp > 0) {
        int x = stk[--sp];
        for (int p = 0; p < n; p++) {
            if (in[p]) continue;
            const BB *pb = &f->bbs[p];
            for (int k = 0; k < ir_bb_n_succ(pb); k++)
                if (ir_bb_succ_at(pb, k) == x) { in[p] = 1; stk[sp++] = p; break; }
        }
    }
    for (int b = 0; b < n; b++) if (in[b]) { size++; if (b < hdr) ok = 0; }
    /* entry only by the header, each such edge an unconditional last-op BR */
    for (int b = 0; b < n && ok; b++) {
        if (in[b]) continue;
        const BB *bb = &f->bbs[b];
        for (int k = 0; k < ir_bb_n_succ(bb); k++) {
            int t = ir_bb_succ_at(bb, k);
            if (t < 0 || t >= n || !in[t]) continue;
            if (t != hdr || bb->n_ops == 0) { ok = 0; break; }
            const Op *last = &bb->ops[bb->n_ops - 1];
            if (last->kind != IR_BR || last->label != hdr) { ok = 0; break; }
            pre[b] = 1;
        }
    }
    /* exits only by an unconditional last-op BR */
    for (int b = 0; b < n && ok; b++) {
        if (!in[b]) continue;
        const BB *bb = &f->bbs[b];
        for (int k = 0; k < ir_bb_n_succ(bb); k++) {
            int t = ir_bb_succ_at(bb, k);
            if (t < 0 || t >= n || in[t]) continue;
            const Op *last = bb->n_ops ? &bb->ops[bb->n_ops - 1] : NULL;
            if (!last || last->kind != IR_BR || last->label != t) { ok = 0; break; }
        }
    }
    free(stk);
    if (!ok) { free(in); free(pre); return 0; }
    *pin = in; *ppre = pre;
    return size;
}

static void dh_select(Func *f, const int *bb_alias)
{
    dh_free();
    if (opt_disabled("dehl-region") || !f || f->n_bbs < 2 || f->n_vregs < 1) return;
    for (int k = 0; k < f->n_bbs; k++) if (f->bbs[k].id != k) return;
    if (IS_808x() && opt_disabled("dehl-region-808x")) return;
    if (L.cur_func_ehome >= 0 || g_hc.func_whome >= 0) return; /* DE already a home */
    int n = f->n_bbs, best_h = -1, best_home = -1, best_sz = 1 << 30, best_cnt = -1, best_cnt_imm = 0;
    char *best_in = NULL, *best_pre = NULL;
    int saved_g = L.ss_cur_g; L.ss_cur_g = -1;
    for (int i = 0; i < n; i++) {
        const BB *latch = &f->bbs[i];
        for (int s = 0; s < ir_bb_n_succ(latch); s++) {
            int hdr = ir_bb_succ_at(latch, s);
            if (hdr < 0 || hdr >= n || hdr > i) continue;       /* a back edge */
            if (bb_alias && bb_alias[hdr] >= 0) continue;
            /* the natural loop: the header and everything reaching the latch without it */
            char *in = NULL, *pre = NULL;
            int size = region_loop(f, i, hdr, &in, &pre);
            int ok = size > 0;
            if (!ok) continue;
            int home = -1;
            /* a counter the base rule rejects (an sp-mode or gbz80 slot is read through HL) may
               live in B for the loop */
            dh_try_cnt = -1;
            int try_imm = 0;
            if (ok && size < best_sz && !opt_disabled("dehl-cnt-b")) {
                for (int b = 0; b < n && dh_try_cnt < 0; b++) {
                    if (!in[b]) continue;
                    for (int j = 0; j < f->bbs[b].n_ops; j++) {
                        const Op *o = &f->bbs[b].ops[j];
                        if (o->kind != IR_DEC || o->dst != o->src[0] || dh_counter_base_ok(f, o->dst)) continue;
                        if (cnt_b_ok(f, in, pre, hdr, o->dst, &try_imm)) { dh_try_cnt = o->dst; break; }
                    }
                }
            }
            if (ok && size < best_sz) {
                for (int v = 0; v < f->n_vregs && home < 0; v++) {
                    const VReg *vr = &f->vregs[v];
                    if (vr->width != 4 || ir_home_assigned(f, v) != IR_PR_SPILL) continue;
                    if (vr->flags & (IR_VREG_NO_SLOT
                                     | IR_VREG_VOLATILE | IR_VREG_ADDR_TAKEN | IR_VREG_DEAD_SPILL))
                        continue;
                    const BB *h = &f->bbs[hdr];
                    if (!h->live_in || !ir_bitset_get((const BitSet *)h->live_in, v)) continue;
                    int def = 0, bad = 0, any = 0;
                    for (int b = 0; b < n && !bad; b++) {
                        if (!in[b]) continue;
                        for (int j = 0; j < f->bbs[b].n_ops && !bad; j++) {
                            const Op *o = &f->bbs[b].ops[j];
                            int u[16], nu = ir_op_uses(o, u, 16), dd[8], nd = ir_op_defs(o, dd, 8);
                            int touches = 0;
                            for (int q = 0; q < nu; q++) if (u[q] == v) touches = 1;
                            for (int q = 0; q < nd; q++) if (dd[q] == v) { touches = 1; def = 1; }
                            if (touches) any = 1;
                            if (!dh_op_ok(f, &f->bbs[b], j, v, in)) bad = 1;
                        }
                    }
                    if (bad || !def || !any) continue;
                    /* nothing else in the loop may use DE, HL or BC: every vreg the loop's ops read
                       or write must be a byte counter or the mask-test result */
                    int clash = 0;
                    for (int b = 0; b < n && !clash; b++) {
                        if (!in[b]) continue;
                        for (int j = 0; j < f->bbs[b].n_ops && !clash; j++) {
                            const Op *o = &f->bbs[b].ops[j];
                            int u[16], nu = ir_op_uses(o, u, 16), dd[8], nd = ir_op_defs(o, dd, 8);
                            for (int q = 0; q < nu + nd; q++) {
                                int w = q < nu ? u[q] : dd[q - nu];
                                if (w < 0 || w == v) continue;
                                PhysReg pw = ir_home_assigned(f, w);
                                int mask_test = o->kind == IR_AND || o->kind == IR_SHL || o->kind == IR_SHR || o->kind == IR_XOR || o->kind == IR_OR
                                    || o->kind == IR_BR_ZERO || o->kind == IR_BR_COND;
                                if (pw == IR_PR_HL || pw == IR_PR_DE || pw == IR_PR_E || pw == IR_PR_D
                                    || pw == IR_PR_BC || pw == IR_PR_B || pw == IR_PR_C || pw == IR_PR_DEHL) {
                                    if (!(mask_test && pw == IR_PR_DEHL && f->vregs[w].width == 4))
                                        clash = 1;
                                }
                            }
                        }
                    }
                    if (!clash) home = v;
                }
            }
            if (home >= 0 && size < best_sz) {
                free(best_in); free(best_pre);
                best_in = in; best_pre = pre; best_h = hdr; best_home = home; best_sz = size;
                best_cnt = dh_try_cnt; best_cnt_imm = try_imm;
                in = pre = NULL;
            }
            dh_try_cnt = -1;
            free(in); free(pre);
        }
    }
    L.ss_cur_g = saved_g;
    if (best_home < 0) { free(best_in); free(best_pre); return; }
    dh.home = best_home; dh.hdr = best_h; dh.n = n; dh.in = best_in; dh.pre = best_pre; dh.active = 0;
    dh.cnt = best_cnt; dh.cnt_imm = best_cnt_imm;
}

/* The one entry edge: DE:HL = the value, from its slot. */
static void dh_load(FILE *out, Func *f)
{
    int sv = L.la.cur_dst_dead; L.la.cur_dst_dead = 0;
    load_to_dehl(out, f, dh.home);
    L.la.cur_dst_dead = sv;
    if (dh.cnt >= 0) emit(out, "ld\tb,%d", dh.cnt_imm);
    invalidate_hl_cache(); invalidate_de_cache(); invalidate_bc_cache(); invalidate_a_cache();
}

/* An exit edge: the slot gets the value back, if the exit still needs it. */
static void dh_flush(FILE *out, Func *f, int tgt)
{
    const BB *t = (tgt >= 0 && tgt < f->n_bbs) ? &f->bbs[tgt] : NULL;
    if (t && t->live_in && !ir_bitset_get((const BitSet *)t->live_in, dh.home)) return;
    pending_spill_resolve();
    ss_note_store(f, dh.home);
    store_dehl(out, f, dh.home);
    invalidate_hl_cache(); invalidate_de_cache(); invalidate_bc_cache(); invalidate_a_cache();
}

/* ---- BC -> HL region: selection, entry copy, exit copy ---- */
static void hw_free(void)
{
    free(hw.in); free(hw.pre);
    hw.in = hw.pre = NULL; hw.home = -1; hw.cnt = -1; hw.cnt_imm = 0; hw.active = 0;
}

/* Every op of the loop is the home's in-place `SHL_CXOR`, or steps/tests a byte counter that
   keeps HL and BC alone (a resident E home, an index-register half, an (ix+d) byte). */
static int hw_op_ok(const Func *f, const BB *bb, int j, int h, const char *in)
{
    const Op *o = &bb->ops[j];
    switch (o->kind) {
    case IR_NOP: case IR_BR:
        return 1;
    case IR_SHL_CXOR:
        return o->dst == h && o->src[0] == h;
    case IR_BR_COND: case IR_BR_ZERO:
        if (o->label < 0 || o->label >= f->n_bbs || !in[o->label]) return 0;
        /* fall through */
    case IR_DEC: case IR_INC: {
        int c = o->kind == IR_DEC || o->kind == IR_INC ? o->dst : o->src[0];
        if (o->kind == IR_DEC || o->kind == IR_INC) { if (o->dst != o->src[0]) return 0; }
        if (c < 0 || c >= f->n_vregs) return 0;
        if (f->vregs[c].flags & (IR_VREG_VOLATILE | IR_VREG_ADDR_TAKEN)) return 0;
        PhysReg pc = ir_home_assigned(f, c);
        /* a countdown counter kept in BC but stepped and tested through B alone */
        if (f->vregs[c].width == 2 && pc == IR_PR_BC && !bc_word_home_ok(f, h)
            && (f->vregs[c].flags & IR_VREG_CD_COUNTER) && ir_cd_b_shape(f, c))
            return 1;
        if (f->vregs[c].width != 1) return 0;
        if (pc == IR_PR_E || pc == IR_PR_D) return 1;
        if ((pc == IR_PR_B || pc == IR_PR_C) && !bc_word_home_ok(f, h)) return 1;
        return dh_counter_ok(f, c);
    }
    default:
        return 0;
    }
}

/* A word the loop keeps in a slot or at the top of the stack. */
static int hw_spilled_word_ok(const Func *f, int v)
{
    if (v < 0 || v >= f->n_vregs || f->vregs[v].width != 2) return 0;
    PhysReg p = ir_home_assigned(f, v);
    if (p != IR_PR_SPILL && p != IR_PR_STACK) return 0;
    return !(f->vregs[v].flags & (IR_VREG_NO_SLOT | IR_VREG_VOLATILE | IR_VREG_ADDR_TAKEN
                                  | IR_VREG_DEAD_SPILL | IR_VREG_CALL_SPLIT | IR_VREG_PARAM));
}

/* The region whose counter lives in B: BC is free inside it (the word is in HL), so the loop is
   `ld hl,bc; ld b,K; ... dec b; jp nz` (relaxed to `djnz`), against `dec e; jr nz`. One block
   holds the whole loop: the shift, the step and the test. The counter is read nowhere else. */
static void hw_select_cnt(Func *f, const int *bb_alias)
{
    hw_free();
    if (opt_disabled("bc-hl-region") || opt_disabled("bc-hl-djnz") || !f || f->n_bbs < 3) return;
    if (IS_808x() || IS_GBZ80() || !CPU_HAS_CB_SHIFTS() || dh.home >= 0 || hlpin.on) return;
    for (int k = 0; k < f->n_bbs; k++) if (f->bbs[k].id != k) return;
    int n = f->n_bbs;
    for (int lt = 0; lt < n; lt++) {
      for (int sx = 0; sx < ir_bb_n_succ(&f->bbs[lt]); sx++) {
        int hdr = ir_bb_succ_at(&f->bbs[lt], sx);
        if (hdr < 0 || hdr >= n || hdr > lt) continue;
        if (bb_alias && bb_alias[hdr] >= 0) continue;
        const BB *hb = &f->bbs[hdr];
        char *in = NULL, *pre = NULL;
        if (!region_loop(f, lt, hdr, &in, &pre)) continue;
        /* the loop's real ops, in order: SHL_CXOR, DEC, BR_COND back to the header, BR out; the
           unconditional jumps between its blocks and the NOPs do not count */
        const Op *ops[8]; int no = 0, over = 0;
        for (int b = 0; b < n; b++) {
            if (!in[b]) continue;
            const BB *bb = &f->bbs[b];
            for (int j = 0; j < bb->n_ops; j++) {
                const Op *o = &bb->ops[j];
                if (o->kind == IR_NOP) continue;
                if (o->kind == IR_BR && o->label >= 0 && o->label < n && in[o->label]) continue;
                if (no < 8) ops[no++] = o; else over = 1;
            }
        }
        int ok = !over && no == 4 && ops[0]->kind == IR_SHL_CXOR && ops[1]->kind == IR_DEC
            && ops[2]->kind == IR_BR_COND && ops[3]->kind == IR_BR && ops[3]->label >= 0
            && ops[3]->label < n && !in[ops[3]->label];
        if (!ok) { free(in); free(pre); continue; }
        int home = ops[0]->dst, cnt = ops[1]->dst;
        ok = ops[0]->src[0] == home && bc_word_home_ok(f, home)
            && ops[1]->src[0] == cnt && ops[2]->src[0] == cnt && ops[2]->label == hdr
            && ops[2]->imm != IR_BRCOND_KTRIP;
        if (ok && !(hb->live_in && ir_bitset_get((const BitSet *)hb->live_in, home))) ok = 0;
        if (ok) {
            const VReg *cv = &f->vregs[cnt];
            ok = cv->width == 1 && ir_home_assigned(f, cnt) == IR_PR_SPILL
                && !(cv->flags & (IR_VREG_VOLATILE | IR_VREG_ADDR_TAKEN | IR_VREG_PARAM));
        }
        const BB *xb = ok ? &f->bbs[ops[3]->label] : NULL;
        if (ok && (!xb->live_in || ir_bitset_get((const BitSet *)xb->live_in, cnt))) ok = 0;
        /* every def and use of the counter in the function: one `ld K` in a preheader, the step and
           the test, and the phantom zero guard */
        int init_imm = -1;
        for (int b = 0; b < n && ok; b++)
            for (int j = 0; j < f->bbs[b].n_ops && ok; j++) {
                const Op *o = &f->bbs[b].ops[j];
                int u[16], nu = ir_op_uses(o, u, 16), dd[8], nd = ir_op_defs(o, dd, 8);
                int rd = 0, wr = 0;
                for (int q = 0; q < nu; q++) if (u[q] == cnt) rd = 1;
                for (int q = 0; q < nd; q++) if (dd[q] == cnt) wr = 1;
                if (!rd && !wr) continue;
                if (o == ops[1] || o == ops[2]) continue;
                if (o->kind == IR_BR_ZERO && o->imm == IR_BRZ_PHANTOM && !wr) continue;
                if (o->kind == IR_LD_IMM && o->dst == cnt && !o->imm_sym && !rd && pre[b]
                    && o->imm >= 1 && o->imm <= 255 && init_imm < 0) { init_imm = (int)o->imm; continue; }
                ok = 0;
            }
        if (!ok || init_imm < 0) { free(in); free(pre); continue; }
        hw.home = home; hw.cnt = cnt; hw.cnt_imm = init_imm; hw.in = in; hw.pre = pre; hw.active = 0;
        ir_alloc_counter_e_skip(cnt);
        return;
      }
    }
}

static void hw_select(Func *f, const int *bb_alias)
{
    if (hw.home >= 0) return;          /* the counter-in-B form already chose */
    hw_free();
    if (opt_disabled("bc-hl-region") || !f || f->n_bbs < 2 || f->n_vregs < 1) return;
    if (dh.home >= 0 || hlpin.on) return;
    for (int k = 0; k < f->n_bbs; k++) if (f->bbs[k].id != k) return;
    if (!CPU_HAS_CB_SHIFTS() || IS_808x()) return;
    int n = f->n_bbs;
    for (int i = 0; i < n; i++) {
        const BB *latch = &f->bbs[i];
        for (int s = 0; s < ir_bb_n_succ(latch); s++) {
            int hdr = ir_bb_succ_at(latch, s);
            if (hdr < 0 || hdr >= n || hdr > i) continue;
            if (bb_alias && bb_alias[hdr] >= 0) continue;
            char *in = NULL, *pre = NULL;
            if (!region_loop(f, i, hdr, &in, &pre)) continue;
            int home = -1, bad = 0;
            for (int b = 0; b < n && !bad; b++) {
                if (!in[b]) continue;
                for (int j = 0; j < f->bbs[b].n_ops && !bad; j++) {
                    const Op *o = &f->bbs[b].ops[j];
                    if (o->kind == IR_SHL_CXOR) {
                        if (home < 0) home = o->dst;
                        else if (home != o->dst) bad = 1;
                    }
                }
            }
            if (home < 0 || bad || !(bc_word_home_ok(f, home) || hw_spilled_word_ok(f, home))) {
                free(in); free(pre); continue;
            }
            if (!f->bbs[hdr].live_in || !ir_bitset_get((const BitSet *)f->bbs[hdr].live_in, home)) {
                free(in); free(pre); continue;           /* the word is not carried into the loop */
            }
            /* the home is live into the loop and no other vreg of the loop is a register home */
            for (int b = 0; b < n && !bad; b++) {
                if (!in[b]) continue;
                for (int j = 0; j < f->bbs[b].n_ops && !bad; j++) {
                    const Op *o = &f->bbs[b].ops[j];
                    if (!hw_op_ok(f, &f->bbs[b], j, home, in)) { bad = 1; break; }
                    int u[16], nu = ir_op_uses(o, u, 16), dd[8], nd = ir_op_defs(o, dd, 8);
                    for (int q = 0; q < nu + nd; q++) {
                        int w = q < nu ? u[q] : dd[q - nu];
                        if (w < 0 || w == home) continue;
                        PhysReg pw = ir_home_assigned(f, w);
                        if (pw == IR_PR_HL || pw == IR_PR_DEHL) bad = 1;
                        if ((pw == IR_PR_BC || pw == IR_PR_B || pw == IR_PR_C)
                            && bc_word_home_ok(f, home)) bad = 1;
                    }
                }
            }
            if (bad) { free(in); free(pre); continue; }
            hw.home = home; hw.in = in; hw.pre = pre; hw.active = 0;
            return;
        }
    }
}

/* The one edge into the loop: HL = the home. */
static void hw_enter(FILE *out, Func *f)
{
    if (bc_word_home_ok(f, hw.home)) {
        emit(out, "ld\thl,bc");
        if (hw.cnt >= 0) emit(out, "ld\tb,%d", hw.cnt_imm);
    } else {
        int sv = L.la.cur_dst_dead; L.la.cur_dst_dead = 0;
        load_to_hl(out, f, hw.home);
        L.la.cur_dst_dead = sv;
    }
    invalidate_hl_cache(); invalidate_a_cache();
}

/* An edge out of the loop: BC = the home again, if the exit still reads it. */
static void hw_leave(FILE *out, Func *f, int tgt)
{
    const BB *t = (tgt >= 0 && tgt < f->n_bbs) ? &f->bbs[tgt] : NULL;
    if (t && t->live_in && !ir_bitset_get((const BitSet *)t->live_in, hw.home)) return;
    if (bc_word_home_ok(f, hw.home)) {
        emit(out, "ld\tbc,hl");
    } else {
        int sv = L.la.cur_dst_dead; L.la.cur_dst_dead = 0;
        pending_spill_resolve();
        commit_hl_word(out, f, hw.home);
        L.la.cur_dst_dead = sv;
    }
    invalidate_hl_cache(); invalidate_a_cache();
}

static void confirm_word_home_pick_core(Func *f, const int *bb_alias);
static void confirm_word_home_pick(Func *f, const int *bb_alias)
{
    confirm_word_home_pick_core(f, bb_alias);
    dh_select(f, bb_alias);
    ir_alloc_counter_e_skip(-1);
    hw_select_cnt(f, bb_alias);
    /* The DE pick is now settled, so DE is known to be free or not: a narrowed
       countdown counter can take E where it is (not where DE holds a long). */
    int ce = dh.home >= 0 ? -1 : ir_alloc_counter_e_home(f);
    if (ce >= 0) {
        /* E is only worth having where the whole counter loop keeps DE clean, so
           the home stays in E across it. Without that region every step is a
           slot round trip plus the E write, worse than the plain slot step. */
        int rlo = -1, rhi = -1;
        compute_home_region(f, ce, bb_alias, &rlo, &rhi);
        if (rlo < 0) {
            f->vreg_to_phys[ce] = IR_PR_SPILL;
            if (f->home_lo) f->home_lo[ce] = 0;
            if (f->home_hi) f->home_hi[ce] = INT_MAX;
        } else {
            ir_assign_slots(f);
            L.cur_frameless = frameless_ok(f);
        }
    }
    ir_alloc_counter_e_skip(-1);
    hw_select(f, bb_alias);
}
static void confirm_word_home_pick_core(Func *f, const int *bb_alias)
{
    if (!ir_alloc_word_home_picked()) return;
    if (f->word_home_vreg >= 0) {
        int wlo = -1, whi = -1;
        g_hc.home_is_word = 1;
        g_hc.func_whome = f->word_home_vreg;
        g_hc.branch_test_kind = 0;
        /* Same DE-home fold arming as the render, so op_de_clean's region
           proof here matches what the render will actually emit. */
        if (f->de_home_general) g_hc.de_home = f->word_home_vreg;
        compute_home_region(f, f->word_home_vreg, bb_alias, &wlo, &whi);
        g_hc.home_is_word = 0;
        g_hc.func_whome = -1;
        g_hc.de_home = -1;
        /* No region formed: the render cannot keep the promise the pick
           made, so reject it. The allocator reverts its own plan. */
        /* Admitted only through the register-pair forms: those were not part of the proof
           the allocator's pick was made under. Keep the home only when the region covers
           every loop block that touches it; a region over an inner loop alone leaves the
           outer loop to read and write the home's slot on every trip, which the tick
           estimate does not see (m4 josephus_no_mod: twice as slow). */
        if (wlo >= 0 && !opt_disabled("pair-forms-cover")) {
            int wlo2 = -1, whi2 = -1;
            g_hc.home_is_word = 1;
            g_hc.func_whome = f->word_home_vreg;
            g_hc.branch_test_kind = 0;
            if (f->de_home_general) g_hc.de_home = f->word_home_vreg;
            pair_forms_off = 1;
            compute_home_region(f, f->word_home_vreg, bb_alias, &wlo2, &whi2);
            pair_forms_off = 0;
            /* The pair forms must DEFINE the home (a pair SUB or MOV into it). Merely making
               a compare DE-clean lets a DE home through where the accumulator already had a
               better one: a plain `s += i` loop went from IY to DE and ran 10% slower. */
            int pair_def = 0;
            for (int b = wlo; b <= whi && !pair_def; b++)
                for (int j = 0; j < f->bbs[b].n_ops && !pair_def; j++) {
                    const Op *o = &f->bbs[b].ops[j];
                    if (o->dst == f->word_home_vreg
                        && (pair_mov_shape_ok(f, o) || pair_sub_home_shape_ok(f, o)))
                        pair_def = 1;
                }
            g_hc.home_is_word = 0;
            g_hc.func_whome = -1;
            g_hc.de_home = -1;
            if (wlo2 < 0 && (!pair_def || !home_region_covers_loops(f, f->word_home_vreg, wlo, whi)))
                wlo = -1;
        }
        if (wlo < 0) {
            int hv = f->word_home_vreg;
            int was_ptr = f->de_home_is_ptr;
            int was_acc = !f->de_home_general && !was_ptr;
            ir_alloc_word_home_reject(f);
            /* A rejected parameter home: re-allocate without offering it DE, so
               it keeps the home it had before the pick. */
            static int pdepth;
            if (hv >= 0 && ((f->vregs[hv].flags & IR_VREG_PARAM) || was_ptr) && pdepth < 4
                && !opt_disabled("de-param-retry")) {
                ir_alloc_word_home_done();
                if (was_ptr && !(f->vregs[hv].flags & IR_VREG_PARAM))
                    ir_alloc_de_localptr_veto_all(f);   /* back to the baseline in one step */
                else
                    ir_alloc_de_param_veto(f, hv);
                pdepth++;
                ir_alloc(f);
                confirm_word_home_pick(f, bb_alias);
                pdepth--;
                ir_assign_slots(f);
                L.cur_frameless = frameless_ok(f);
                return;
            }
            /* A rejected reduction accumulator: re-allocate without offering
               it DE, so a GENERAL candidate for the same pair (a loop value
               that is only shifted and tested) gets its chance. The retry is
               transactional: a re-allocation that lands no word home is a
               different (and sometimes worse) plan than the proven fallback,
               so restore the fallback in that case. */
            if (hv >= 0 && was_acc && !(f->vregs[hv].flags & IR_VREG_PARAM)
                && pdepth < 4 && !opt_disabled("de-acc-retry")) {
                int nv = f->n_vregs;
                int *sn_phys = f->home_lo && f->home_hi
                             ? malloc((size_t)nv * sizeof(int)) : NULL;
                int *sn_lo = malloc((size_t)nv * sizeof(int));
                int *sn_hi = malloc((size_t)nv * sizeof(int));
                if (sn_phys && sn_lo && sn_hi) {
                    memcpy(sn_phys, f->vreg_to_phys, (size_t)nv * sizeof(int));
                    memcpy(sn_lo, f->home_lo, (size_t)nv * sizeof(int));
                    memcpy(sn_hi, f->home_hi, (size_t)nv * sizeof(int));
                    ir_alloc_word_home_done();
                    ir_alloc_de_acc_veto(f, hv);
                    pdepth++;
                    ir_alloc(f);
                    confirm_word_home_pick(f, bb_alias);
                    pdepth--;
                    if (f->word_home_vreg < 0
                        || !word_home_is_shift_loop(f, f->word_home_vreg)) {
                        memcpy(f->vreg_to_phys, sn_phys, (size_t)nv * sizeof(int));
                        memcpy(f->home_lo, sn_lo, (size_t)nv * sizeof(int));
                        memcpy(f->home_hi, sn_hi, (size_t)nv * sizeof(int));
                        f->de_home_general = 0;
                        f->de_home_is_ptr = 0;
                        ir_alloc_de_acc_veto_clear(f);
                        /* Hand the discarded pick to [de-rearb] exactly as the
                           ordinary reject path does: its vetoed re-render is
                           what recovers a better fallback plan. */
                        whome_rejected = 1;
                    }
                    free(sn_phys); free(sn_lo); free(sn_hi);
                    ir_assign_slots(f);
                    L.cur_frameless = frameless_ok(f);
                    return;
                }
                free(sn_phys); free(sn_lo); free(sn_hi);
            }
            whome_rejected = 1;
            /* The restore can put a tenant back in a pair a later home now
               holds. Recover as [home-rearb] does: demote, veto, re-arbitrate. */
            static int depth;
            int clash[16];
            int nc = ir_alloc_word_home_clashes(clash, 16);
            if (nc > 0) {
                ir_alloc_word_home_done();
                for (int i = 0; i < nc; i++) {
                    ir_alloc_demote_home(f, clash[i]);
                    if (home_rearb_enabled()) ir_alloc_veto_add(clash[i]);
                }
                if (home_rearb_enabled() && depth < 4) {
                    depth++;
                    ir_alloc(f);
                    ir_alloc_veto_reset();
                    confirm_word_home_pick(f, bb_alias);
                    depth--;
                }
                ir_alloc_veto_reset();
                ir_assign_slots(f);
                L.cur_frameless = frameless_ok(f);
                return;
            }
        }
    }
    ir_alloc_word_home_done();
}

/* Function-wide def and use counts of vreg v. use_j (optional) receives the
   index of the last use in block bb, or -1. */
static void count_defs_uses(const Func *f, int v, int bb, int *ndef, int *nuse,
                            int *use_j)
{
    *ndef = *nuse = 0;
    if (use_j) *use_j = -1;
    for (int b2 = 0; b2 < f->n_bbs; b2++)
        for (int k = 0; k < f->bbs[b2].n_ops; k++) {
            const Op *p = &f->bbs[b2].ops[k];
            int df[8]; int nd = ir_op_defs(p, df, 8);
            for (int t = 0; t < nd; t++) if (df[t] == v) (*ndef)++;
            int us[16]; int nu = ir_op_uses(p, us, 16);
            for (int t = 0; t < nu; t++)
                if (us[t] == v) {
                    (*nuse)++;
                    if (use_j && b2 == bb) *use_j = k;
                }
        }
}

static int ir_lower_func_body(FILE *out, Func *f)
{
    if (!f) {
        fputs("ir_lower: null Func\n", stderr);
        return -1;
    }
    L.spill_ix = L.spill_sp = 0;   /* IR_SPILL_STATS: per-function reset */

    /* [de-ret] Latch this function's answer to "does a `ret` read DE?" before
       anything is emitted: the rendered-text passes at the end of this call
       read it, and the emitter may raise xf_ret_dispatch in between. */
    xf_ret_de_static = func_ret_reads_de(f);
    xf_ret_dispatch  = 0;
    xf_ret_a_static  = func_ret_reads_a(f);
    /* [de-call] the proved-clean call targets are per function too. */
    xf_decall_n = 0; xf_decall_full = 0;
    /* L.cur_frameless is the previous function's answer until this one has had
       its slots assigned. Passes that run before then ask fp_active(), which
       returns 1 for a frameless function, so a stale value made them behave
       as if this function were frameless. */
    if (!opt_disabled("frameless-reset")) L.cur_frameless = 0;

    /* __naked: emit the body verbatim — no prologue, no epilogue, no frame,
       no BB labels, no trailing `ret`. ir_build has already restricted the
       body to asm blocks and argument-free calls.

       Every op kind is accounted for, so a call cannot slip past this loop.
       IR_RET is the one deliberate skip — suppressing the epilogue is the
       point of __naked. */
    if (f->is_naked) {
        L.func_emit_idx++;
        for (int i = 0; i < f->n_bbs; i++) {
            BB *bb = &f->bbs[i];
            for (int o = 0; o < bb->n_ops; o++) {
                const Op *op = &bb->ops[o];
                switch (op->kind) {
                case IR_ASM:
                    gen_asm(out, f, op);
                    break;
                case IR_RET:
                    break;      /* the body provides its own ret/reti */
                case IR_NOP:
                    break;      /* emits nothing by definition */
                case IR_CALL: {
                    CallInfo *ci = op->call;
                    if (!ci || !ci->target || ci->n_args != 0) {
                        ir_lower_loc();
                        fprintf(stderr, "ir_lower: __naked '%s' has a call "
                                "shape that needs a frame\n",
                                f->fn ? ir_sym_name(f->fn) : "?");
                        ir_lower_src();
                        return -1;
                    }
                    if (ci->is_critical)
                        emit(out, (IS_RABBIT()) ? "ipset\t3" : "di");
                    emit(out, "call\t%s%s",
                         ir_sym_prefix(ci->target),
                         ci->target_name ? ci->target_name
                                         : ir_sym_name(ci->target));
                    break;
                }
                default:
                    ir_lower_loc();
                    fprintf(stderr, "ir_lower: __naked '%s' contains an "
                            "operation that needs a frame (ir op %d)\n",
                            f->fn ? ir_sym_name(f->fn) : "?", (int)op->kind);
                    ir_lower_src();
                    return -1;
                }
            }
        }
        return 0;
    }

    /* IR-level optimisations that mutate the IR shape — must run before
       liveness, since they change which vregs are read where. LICM
       runs first so hoisted ops are visible to the per-BB st2ld / CSE
       passes (which run within the pre-header where the hoisted op
       lands). Each returns the number of ops changed (IR_OPT_VERBOSE). */
    {
        /* Prune blocks unreachable from the entry first: ir_build leaves
           dead split/forwarding BBs whose ids can forge spurious back-edges,
           corrupting the loop/depth scans LICM and ir_alloc's residency picks
           rely on. Every later pass then sees a clean, contiguously-numbered
           CFG. */
        (void)ir_opt_switch_unreachable(f);
        int pruned  = ir_opt_prune_unreachable(f);
        /* A [[noreturn]] function with a reachable return: an explicit one, or
           control running off the end. */
        if (f->fn && f->fn->ctype && (f->fn->ctype->flags & NORETURN)) {
            const Op *ret = NULL;
            for (int i = 0; i < f->n_bbs && !ret; i++)
                for (int o = 0; o < f->bbs[i].n_ops; o++)
                    if (f->bbs[i].ops[o].kind == IR_RET
                        && f->bbs[i].ops[o].imm != IR_RET_UNREACH) { ret = &f->bbs[i].ops[o]; break; }
            if (ret)
                warningfmt_at("invalid-noreturn", ret->file, ret->line,
                              "'noreturn' function '%s' can return", ir_sym_name(f->fn));
        }
        (void)ir_opt_loop_trips(f);
        int aggpromoted = ir_opt_promote_aggregate_fields(f);
        int hoisted = ir_opt_licm(f);
        hoisted += ir_opt_licm_calls(f);
        if (ir_opt_loop_blockop(f)) (void)ir_opt_prune_unreachable(f);
        /* Spatial address CSE: clustered accesses (stencil a[k]/a[k±1], neighbour
           sums) share one anchor address + a folded byte offset. BEFORE ivsr so
           the shared base+index structure is still visible (ivsr would otherwise
           strength-reduce each clustered access into an independent stepped IV,
           hiding the common index); ivsr then reduces just the anchor and the
           offset loads ride it. */
        /* Fold a constant `&local + K` into the LEA before addr-cse groups
           addresses, so a struct member is one frame address rather than a
           base plus a run-time add. */
        int leaofs  = ir_opt_lea_offset(f);
        int addrcse = ir_opt_addr_cse(f);
        /* Strength-reduce indexed-array address recomputes to stepped
           pointers right after LICM (loops found, base invariants
           hoisted) and before the matcher/CSE/DCE that dedup the inits
           and clear the NOPed SHL/ADD. */
        int ivsr    = ir_opt_ivsr(f);
        (void)ir_opt_ivsr_mul(f);
        (void)ir_opt_dead_loops(f);
        (void)ir_opt_countdown(f);
        /* Early matcher phase (poststep, movfuse) runs BEFORE st2ld: its
           load-forwarding would otherwise multiply a MOV's use count past
           movfuse's single-use gate (an end-of-function `buf[i] += …` LD_MEM
           forwarded from the prologue's `UINT4 a = buf[0]` load). */
        int early   = ir_match_run_early(f);   /* incl. derefpp (`*p++`) */
        int fwd     = ir_opt_st2ld(f);
        /* Local const-fold + identity: simplify `x op identity` (e.g. the
           `acc = 0; acc op= …` idiom) to MOV/LD_IMM. After st2ld (which can
           forward a stored constant into a use) and before the matcher/CSE/
           DCE that dedup and clean up the resulting MOVs. */
        (void)ir_opt_self_ops(f);
        int cfold   = ir_opt_const_fold(f);
        cfold      += ir_opt_bswap_fold(f);
        cfold      += ir_opt_mulu32_const(f);
        cfold      += ir_opt_cond_inc(f);
        cfold      += ir_opt_shift_product_fold(f);
        cfold      += ir_opt_const_local(f);
        /* Table-driven pattern matcher (ir_match.c) — migrated fusion
           passes run here, in table order, to fixpoint. After st2ld
           (forwarding can expose imm→CONV chains), before CSE so identical
           folded constants merge, and before the byte/offset folds and the
           long-push inserter. */
        int match   = ir_match_run(f);
        /* Reassociate a reduction's add-tree into direct accumulates
           (`acc += a+b+c+…` → `acc+=a; acc+=b; …`), interleaving each load
           with its accumulate so the word DE-home can keep the accumulator
           resident — the tree form computes sub-sums through DE and blocks it.
           After ir_match (so field offsets are folded INTO the loads —
           `LD [base+k]`, not a separate live address-add), before CSE/DCE that
           clean the NOPs it leaves. Gated on c_word_resident ⇒ inert
           (byte-identical) when off. */
        int reassoc = ir_opt_reassoc_reduction(f);
        int rcoal   = ir_opt_reduce_coalesce(f);
        int cse     = ir_opt_cse(f);
        if (ir_opt_known_branch(f)) (void)ir_opt_prune_unreachable(f);
        /* After cse so duplicate per-lane address ADDs have been
           merged; before the long-push inserter. */
        int packs   = ir_match_run_packbytes(f);
        /* Late matcher phase (the extract-byte family) — after cse
           has deduped duplicate SHR/AND chains (EXTRACT_BYTE itself
           is not CSE-eligible) and after packs. */
        int late    = ir_match_run_late(f);
        int deadret = ir_opt_drop_dead_ret(f);
        /* Fold &symbol EQ/NE operands to immediates BEFORE dce (which then
           reclaims the dead LD_SYM). After cse so a folded compare's imm_sym
           can't confuse value numbering. */
        int symcmp  = ir_opt_sym_cmp_fold(f);
        (void)ir_opt_sym_addr_fold(f);   /* &g+K -> one symbol immediate */
        /* Then the DEREF of such an address -> an absolute load. After
           sym_addr_fold so a base it just folded is visible; before dce,
           which reclaims the LD_SYM once every use has folded. */
        (void)ir_opt_sym_deref_fold(f);
        /* Then the constant address temps in front of a deref (`t = p+K; *t`)
           into the deref's own offset, so the idx-deref rung can reach the
           field as `(iy+d)`. After sym_deref_fold (whose absolute form needs no
           base at all) and before dce, which reclaims the emptied ADDs. */
        (void)ir_opt_deref_offset(f);
        (void)ir_opt_long_mask_byte(f);   /* long & byte-const: a byte AND, zero-extended */
        (void)ir_opt_narrow_load(f);      /* a long/int load read only through a truncate loads just that many bytes */
        (void)ir_opt_conv_mask_fold(f);   /* AND(sx,mask)→zx; dce reclaims the sx */
        (void)ir_opt_rotl_bitop(f);       /* swap(swap(x) op K) -> x op swap(K) */
        (void)ir_opt_rmw_narrow(f);       /* word `*p |= K` touching one byte */
        int dce     = ir_opt_dce(f);
        /* Re-type promoted int ops whose result is only truncated to a
           byte as width-1 — must run after dce (fewer ops to scan, dead
           producers already gone) and before liveness/slots, which size
           frame slots off the (now-narrowed) widths. */
        /* Range-narrow bounded loop counters to a byte before narrow_byte
           and slot sizing (which reads the now-narrowed widths). */
        int ivnarrow = ir_opt_narrow_iv(f);
        int narrow  = ir_opt_narrow_byte(f);
        narrow += ir_opt_byte_cleanup(f);   /* identity masks; byte reads skip a widening */
        ir_opt_cmp_unsign(f);           /* drop the signed-compare sign tail */
        dce += ir_opt_cmp_byte(f) ? ir_opt_dce(f) : 0;   /* byte-valued operands compare as bytes */
        (void)ir_opt_step_cmp(f);       /* x++ == K  ->  stepped value == K+1 */
        /* narrow_byte turns promoting CONV_SX|ZX operands into
           byte-identity copies; propagate them away (else they spill to a
           slot) and DCE the now-dead copies. */
        int cprop   = ir_opt_copy_prop(f);
        cprop += ir_opt_copy_prop_global(f);   /* the same across blocks, for a copy of an unwritten param */
        if (cprop) dce += ir_opt_dce(f);
        /* A truncation of a constant that narrowing created is itself a
           constant; fold it so every store of it is an immediate. */
        if (!opt_disabled("cf-late") && ir_opt_const_fold(f)) dce += ir_opt_dce(f);
        /* A constant diamond becomes a default load plus an overwrite; the arm it
           empties is pruned at once so the CFG stays clean for liveness. */
        if (ir_opt_const_diamond(f)) { (void)ir_opt_prune_unreachable(f); dce++; }
        /* Mark consecutive fixed-offset aggregate stores so the lowerer can
           walk one destination pointer across the chain. Run after DCE and
           copy propagation, when the final base/offset form is visible. */
        (void)ir_opt_sink_trunc(f);
        int store_chain = ir_opt_store_chain(f);
        /* Fold single-use byte update-chain temps into their copy dst (the
           byte-home accumulator) so the char ternary's arms write the home
           directly — kills the per-arm widen + merge copy and lets the
           E-home carry the value across the diamond. After narrow_byte
           (MOV-narrow makes the temp byte) + copy_prop, before alloc. */
        int coal    = ir_opt_coalesce_copies(f);
        if (coal) dce += ir_opt_dce(f);
        (void)ir_opt_shl_inplace(f);
        ir_opt_param_copy(f);
        /* Long push/pop insertion runs last — it expects the IR in its
           final shape. Default ON in fp mode (small size win), OFF in sp
           mode where the staging costs slightly more than the slot writes
           it replaces. IR_LONG_PUSHES=0/=1 forces off/on regardless of
           mode (a value now, not an existence check). */
        int want_pushes = fp_active(f);
        {
            const char *lp = getenv("IR_LONG_PUSHES");
            if (lp) want_pushes = (atoi(lp) != 0);
        }
        /* Run the pass in both frame modes.  SP mode admits only the
           call-crossing fusion; the broader same-BB push/pop set remains
           gated by want_pushes because its staging cost is not generally
           profitable there. */
        ir_opt_commute_widen(f);
        int pushes  = ir_opt_insert_long_pushes(f, want_pushes);
        if ((hoisted > 0 || ivsr > 0 || fwd > 0 || cfold > 0
             || packs > 0 || dce > 0 || early > 0
             || late > 0 || match > 0 || narrow > 0 || ivnarrow > 0
             || cse > 0 || addrcse > 0 || leaofs > 0 || store_chain > 0
             || pushes > 0 || deadret > 0 || reassoc > 0
             || rcoal > 0 || pruned > 0 || symcmp > 0 || aggpromoted > 0)
            && getenv("IR_OPT_VERBOSE"))
            fprintf(stderr,
                    "ir_opt: %d prune, %d aggregate fields, %d licm, %d ivsr, %d early, %d st2ld, "
                    "%d cfold, %d reassoc, %d match, %d cse, %d addrcse, "
                    "%d packs, %d late, %d pushes, %d deadret, %d symcmp, "
                    "%d dce, %d narrow, %d ivnarrow in func\n",
                    pruned, aggpromoted, hoisted, ivsr, early, fwd, cfold, reassoc, match,
                    cse, addrcse, packs, late, pushes, deadret, symcmp, dce, narrow, ivnarrow);
    }

    /* Some indexed-global member offsets settle into MEM.displacement only
       after the matcher has run. Fold that final form once, outside the
       optimisation fixpoint, before vreg compaction and allocation. */
    (void)ir_opt_symidx_mem_late(f);
    (void)ir_opt_fuse_bswap_store(f);   /* swap16 + word store -> reversed store */
    (void)ir_opt_fuse_bswap_load(f);    /* word load + swap16 -> reversed load */
    if (ir_opt_enter_loop(f)) (void)ir_opt_prune_unreachable(f);
    (void)ir_opt_shl_cxor_expr(f);
    if (ir_opt_shl_cxor(f)) (void)ir_opt_prune_unreachable(f);

    /* [nop-drop] Remove the IR_NOPs the passes leave behind. They emit nothing,
       but every "the next op reads it" test (op_dst_spill_is_dead, def_dst_dead,
       the lowerer's one-op lookahead) looks at op j+1, so a NOP between a def and
       its reader put the value through a slot. A block keeps one op. */
    if (!opt_disabled("nop-drop"))
        for (int b = 0; b < f->n_bbs; b++) {
            BB *bb = &f->bbs[b];
            int n = 0;
            for (int j = 0; j < bb->n_ops; j++)
                if (bb->ops[j].kind != IR_NOP) {
                    if (n != j) bb->ops[n] = bb->ops[j];
                    n++;
                }
            if (n == 0 && bb->n_ops > 0) n = 1;   /* bb->ops[0] is still a NOP */
            bb->n_ops = n;
        }

    /* [tail-forward] A call that hands on this function's own trailing arguments
       becomes a jump (ir_opt_tail_forward). After the NOPs are gone, so the call
       is the op before the return. */
    (void)ir_opt_tail_forward(f);

    /* [hcall-const-hl] `x = ...; K = const; helper(x, K)`: move the constant load
       up, so x's one reader is the next op and x rides HL into the call instead
       of a slot. It goes above the chain of ops that each feed the next, so it
       splits no other def from its reader. The constant has no operands, so
       loading it earlier changes nothing else, and its def then emits nothing. */
    if (!opt_disabled("hcall-const-hl"))
        for (int b = 0; b < f->n_bbs; b++) {
            BB *bb = &f->bbs[b];
            for (int j = 0; j + 2 < bb->n_ops; j++) {
                const Op *a = &bb->ops[j], *k = &bb->ops[j + 1];
                const Op *c = &bb->ops[j + 2];
                if (k->kind != IR_LD_IMM || a->dst < 0 || a->dst == k->dst) continue;
                if (ir_hl_arg_const(f, c, a->dst) != k->dst) continue;
                /* Up past every op whose result the op after it reads, so the
                   constant splits no def from its next-op reader. */
                int at = j;
                while (at > 0 && bb->ops[at - 1].kind != IR_PHI) {
                    const Op *p = &bb->ops[at - 1];
                    int u[16], nu = ir_op_uses(&bb->ops[at], u, 16), feeds = 0;
                    for (int i = 0; i < nu; i++) if (p->dst >= 0 && u[i] == p->dst) feeds = 1;
                    if (!feeds) break;
                    at--;
                }
                Op kk = *k;
                kk.remat_hoisted = 1;
                memmove(&bb->ops[at + 1], &bb->ops[at], (size_t)(j + 1 - at) * sizeof(Op));
                bb->ops[at] = kk;
                j += 1;
            }
        }

    /* Drop orphan vregs (abandoned builder temps — in no op slot) before the
       id-indexed analysis/allocation tables get built. Renumbers survivors;
       order-preserving so allocation is unaffected. */
    (void)ir_opt_bb_order(f);
    int n_orphans = ir_compact_vregs(f);
    if (n_orphans && getenv("IR_DEAD"))
        fprintf(stderr, "ir_compact: removed %d orphan vreg(s)\n", n_orphans);
    ir_compute_liveness(f);
    ir_compute_op_liveness(f);
    ir_compute_live_ranges(f);
    ir_alloc(f);
    compute_no_slot_bytes(f);

    /* [IR_BYTE_REMAT] Byte-remat table has two proved slotless cases: a
       single-use, unchanged global byte load rematerialised at a supported
       byte read site; and, under sdccdecl-byte-const, a call-only byte traced
       through pure conversions/copies to a unique immediate and rematerialised
       by stacked-call marshalling. Each entry maps its vreg to the remat source.
       Both are default on; byte-remat disables the whole table and
       sdccdecl-byte-const disables only the immediate-call case. */
    g_hc.byte_remat = calloc((size_t)(f->n_vregs > 0 ? f->n_vregs : 1),
                             sizeof(const Op *));
    if (g_hc.byte_remat) {
        for (int b = 0; b < f->n_bbs; b++) {
            const BB *bb = &f->bbs[b];
            for (int j = 0; j < bb->n_ops; j++) {
                const Op *o = &bb->ops[j];
                int d = o->dst;
                if (d < 0 || d >= f->n_vregs) continue;
                if (f->vregs[d].width != 1) continue;
                if (f->vregs[d].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE))
                    continue;
                const Op *const_origin = NULL;
                if (byte_call_only_sdccdecl(f, d))
                    const_origin = byte_imm_origin(f, d, 0);
                if (const_origin) {
                    g_hc.byte_remat[d] = const_origin;
                    f->vregs[d].flags |= IR_VREG_NO_SLOT;
                    continue;
                }
                if (o->kind != IR_LD_MEM || o->mem.kind != IR_MEM_SYM) continue;
                if (o->mem.volatile_ || !o->mem.sym || ns_sym_bails(o->mem.sym))
                    continue;
                /* exactly one def + one use, use in this BB after j */
                int ndef, nuse, use_j;
                count_defs_uses(f, d, b, &ndef, &nuse, &use_j);
                if (ndef != 1 || nuse != 1 || use_j <= j) continue;
                if (bb->live_out
                    && ir_bitset_get((const BitSet *)bb->live_out, d)) continue;
                /* The single use MUST be an op that reads the value via
                   load_byte_to_a / byte_alu_operand — the only sites that
                   rematerialise. Skipping the slot store for a value read any
                   OTHER way (e.g. IR_RET, which does `ld l,(slot)`) leaves the
                   slot uninitialised → garbage. gen_bitop's width-1 AND/OR/XOR
                   is that path; restrict to it. */
                const Op *uop = &bb->ops[use_j];
                int use_ok = (uop->kind == IR_AND || uop->kind == IR_OR
                              || uop->kind == IR_XOR)
                             && uop->dst >= 0 && f->vregs[uop->dst].width == 1;
                /* Byte EQ/NE between two width-1 VREGS also qualifies: it takes gen_cmp_eq_ne's `cp` path, which reads one
                   operand through load_byte_to_a and the other through byte_alu_operand, both rematerialising. The
                   folds that run ahead (try_cmp_ixd_fold, try_exx_compare) are width-2 only. Requiring src[1] to be a
                   real vreg keeps the const-RHS shapes out (`b == 0` goes to emit_test_zero, an out-of-range constant
                   to the widened path; neither remats). This keeps the compared byte in A so the A-carry hands it to
                   the next block and its slot, often the whole frame, falls away. */
                if (!use_ok && (uop->kind == IR_CMP_EQ || uop->kind == IR_CMP_NE
                                || ((uop->kind == IR_CMP_ULT || uop->kind == IR_CMP_UGE
                                     || uop->kind == IR_CMP_UGT || uop->kind == IR_CMP_ULE)
                                    && !opt_disabled("cmp-byte")))
                    && uop->src[0] >= 0 && uop->src[0] < f->n_vregs
                    && uop->src[1] >= 0 && uop->src[1] < f->n_vregs
                    && f->vregs[uop->src[0]].width == 1
                    && f->vregs[uop->src[1]].width == 1)
                    use_ok = 1;
                /* A byte ADD or SUB reads src[0] through load_byte_to_a and src[1]
                   through byte_alu_operand, both of which rematerialise, so the
                   global is read at the add/sub and never takes a slot.
                   byte-remat-arith opts out. */
                if (!use_ok && (uop->kind == IR_ADD || uop->kind == IR_SUB)
                    && uop->dst >= 0 && uop->dst < f->n_vregs
                    && f->vregs[uop->dst].width == 1
                    && !opt_disabled("byte-remat-arith"))
                    use_ok = 1;
                /* A byte zero- or sign-extend reads its byte source through
                   load_byte_to_a, which rematerialises, so the global is read at
                   the extend and never takes a slot. byte-remat-conv opts out. */
                if (!use_ok && (uop->kind == IR_CONV_ZX || uop->kind == IR_CONV_SX)
                    && uop->src[0] == d && uop->dst >= 0 && uop->dst < f->n_vregs
                    && !opt_disabled("byte-remat-conv"))
                    use_ok = 1;
                /* [IR_CALL_BREMAT] A call ARGUMENT is a terminal consumer too:
                   the marshaller reads the byte once and pushes it, through
                   push_arg_byte_to_a (stacked), load_to_hl_adj (sc1 register)
                   or load_byte_to_a (fastcall) — all three rematerialise. */
                if (!use_ok && uop->kind == IR_CALL)
                    use_ok = 1;
                if (!use_ok) continue;
                /* no memory-writing op between the load and its use */
                int hazard = 0;
                for (int k = j + 1; k < use_j && !hazard; k++)
                    hazard = ir_op_writes_mem(&bb->ops[k]);
                if (!hazard) {
                    g_hc.byte_remat[d] = o;
                    /* No slot needed — rematerialised at its use, never spilled
                       or reloaded — so ir_assign_slots skips it, frame_size shrinks. */
                    f->vregs[d].flags |= IR_VREG_NO_SLOT;
                }
            }
        }
    }
    /* wide-mem: a float (>4 byte) global load read once, later in the same block
       with nothing between that can write memory, is not loaded and not spilled:
       its reader takes the address of the global instead of the address of a
       frame slot (emit_acc_slot_addr). Re-reading the global costs less than the
       frame temp, which needs a store and a reload. */
    /* A earlier lowering of this function marked its wide-mem values NO_SLOT;
       take those marks back so this one decides afresh. */
    for (int v = 0; v < f->n_vregs; v++)
        if (f->vregs[v].flags & IR_VREG_WIDE_MEM)
            f->vregs[v].flags &= (uint16_t)~(IR_VREG_WIDE_MEM | IR_VREG_NO_SLOT);
    g_hc.wide_mem = calloc((size_t)(f->n_vregs > 0 ? f->n_vregs : 1),
                           sizeof(const Op *));
    if (g_hc.wide_mem && !opt_disabled("wide-mem")) {
        for (int b = 0; b < f->n_bbs; b++) {
            const BB *bb = &f->bbs[b];
            for (int j = 0; j < bb->n_ops; j++) {
                const Op *o = &bb->ops[j];
                int d = o->dst;
                if (o->kind != IR_LD_MEM || o->mem.kind != IR_MEM_SYM) continue;
                if (d < 0 || d >= f->n_vregs || f->vregs[d].width < 4) continue;
                if (f->vregs[d].kind == KIND_LONGLONG) continue;
                /* A wide float is read through the accumulator address helper.
                   A four-byte value (float, long, fixed point) is read through
                   load_to_dehl, and only the readers that go through it qualify
                   (checked below). */
                int w4 = (f->vregs[d].width == 4);
                if (!w4 && vreg_kind_is_integer(f, d)) continue;
                if (w4 && (o->mem.elem == KIND_CPTR
                           || ir_home_assigned(f, d) != IR_PR_SPILL))
                    continue;
                if (f->vregs[d].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE
                                         | IR_VREG_NO_SLOT | IR_VREG_CALL_SPLIT
                                         | IR_VREG_PARAM | IR_VREG_PARAM_IN_PLACE))
                    continue;
                if (o->mem.volatile_ || !o->mem.sym || ns_sym_bails(o->mem.sym)
                    || mem_bank_fn(&o->mem))
                    continue;
                /* acc-prepush pushes it at its def; its partner operand is
                   kept in the accumulator on that understanding. */
                if (wide_prepush_target(f, bb, j, d) >= 0) continue;
                int ndef, nuse, use_j;
                count_defs_uses(f, d, b, &ndef, &nuse, &use_j);
                if (ndef != 1 || nuse != 1 || use_j <= j) continue;
                if (bb->live_out && ir_bitset_get((const BitSet *)bb->live_out, d))
                    continue;
                if (w4) {
                    const Op *u = &bb->ops[use_j];
                    int ok = (u->kind == IR_PUSH_ARG
                              || u->kind == IR_RET || u->kind == IR_CALL
                              || (u->kind == IR_MOV && u->src[0] == d)
                              || (u->kind == IR_ST_MEM && u->src[0] == d
                                  && u->mem.base != d));
                    /* A helper takes its register operand last, after the
                       stacked ones are loaded and pushed, so reading the global
                       there leaves nothing in DEHL to lose. A stacked operand
                       is loaded first and would destroy a partner that arrives
                       in DEHL. */
                    if (u->kind == IR_HCALL && u->hcall
                        && u->hcall->n_stacked < u->hcall->n_args
                        && u->hcall->args[u->hcall->n_stacked] == d) {
                        ok = 1;
                        for (int a2 = 0; a2 < u->hcall->n_args; a2++)
                            if (a2 != u->hcall->n_stacked && u->hcall->args[a2] == d)
                                ok = 0;
                    }
                    if (!ok) continue;
                }
                if (!wm_span_safe(bb, j, use_j, w4)) continue;
                g_hc.wide_mem[d] = o;
                f->vregs[d].flags |= IR_VREG_NO_SLOT | IR_VREG_WIDE_MEM;
            }
        }
    }
    /* wide-mem, stored copy: a four-byte result stored to a global by the very
       next op, and read again later in the block with nothing that can write
       memory in between, is not kept in a frame slot. The store reads it from
       the registers, and the later readers read the global the store wrote. */
    if (g_hc.wide_mem && !opt_disabled("wide-mem") && !opt_disabled("wide-mem-store")) {
        for (int b = 0; b < f->n_bbs; b++) {
            const BB *bb = &f->bbs[b];
            for (int j = 0; j + 1 < bb->n_ops; j++) {
                const Op *o = &bb->ops[j];
                int df[8]; int nd = ir_op_defs(o, df, 8);
                if (nd != 1) continue;
                int v = df[0];
                if (v < 0 || v >= f->n_vregs || f->vregs[v].width != 4) continue;
                if (g_hc.wide_mem[v]) continue;
                if (f->vregs[v].kind == KIND_LONGLONG) continue;
                if (f->vregs[v].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE
                                         | IR_VREG_NO_SLOT | IR_VREG_CALL_SPLIT
                                         | IR_VREG_PARAM | IR_VREG_PARAM_IN_PLACE))
                    continue;
                if (ir_home_assigned(f, v) != IR_PR_SPILL) continue;
                int sj = j + 1;
                while (sj < bb->n_ops && bb->ops[sj].kind == IR_NOP) sj++;
                if (sj >= bb->n_ops) continue;
                const Op *st = &bb->ops[sj];
                if (st->kind != IR_ST_MEM || st->mem.kind != IR_MEM_SYM
                    || st->src[0] != v || st->mem.volatile_ || !st->mem.sym
                    || st->mem.post_step || ns_sym_bails(st->mem.sym)
                    || mem_bank_fn(&st->mem) || st->mem.elem == KIND_CPTR)
                    continue;   /* a store of a four-byte value writes all four bytes */
                int ndef = 0, nuse = 0, ok = 1, last = -1, far_use = 0;
                for (int bb2 = 0; bb2 < f->n_bbs; bb2++)
                    for (int k = 0; k < f->bbs[bb2].n_ops; k++) {
                        const Op *p = &f->bbs[bb2].ops[k];
                        int dd[8]; int ndd = ir_op_defs(p, dd, 8);
                        for (int t = 0; t < ndd; t++) if (dd[t] == v) ndef++;
                        int us[16]; int nu = ir_op_uses(p, us, 16);
                        for (int t = 0; t < nu; t++)
                            if (us[t] == v && p != st) {
                                nuse++;
                                if (bb2 != b || k <= sj) ok = 0;
                                else {
                                    last = k;
                                    if (!wm_reader_ok(p, v)) ok = 0;
                                    if (!wm_span_safe(bb, sj, k, 1)) ok = 0;
                                    int nx = sj + 1;
                                    while (nx < bb->n_ops && bb->ops[nx].kind == IR_NOP) nx++;
                                    if (k != nx) far_use = 1;
                                }
                            }
                    }
                if (ndef != 1 || nuse < 1 || !ok || !far_use || last < 0) continue;
                if (bb->live_out && ir_bitset_get((const BitSet *)bb->live_out, v))
                    continue;
                g_hc.wide_mem[v] = st;
                f->vregs[v].flags |= IR_VREG_NO_SLOT | IR_VREG_WIDE_MEM;
            }
        }
    }
    /* long-mem-rhs: a width-4 integer global load read once, by the very next
       op, as the right operand of a long ADD/SUB/AND/OR/XOR is not loaded; that
       op reads the global in place. */
    g_hc.long_mem = calloc((size_t)(f->n_vregs > 0 ? f->n_vregs : 1),
                           sizeof(const Op *));
    if (g_hc.long_mem && !opt_disabled("long-mem-rhs")) {
        for (int b = 0; b < f->n_bbs; b++) {
            const BB *bb = &f->bbs[b];
            for (int j = 0; j + 1 < bb->n_ops; j++) {
                const Op *o = &bb->ops[j], *u = &bb->ops[j + 1];
                int d = o->dst;
                if (o->kind != IR_LD_MEM || o->mem.kind != IR_MEM_SYM) continue;
                if (d < 0 || d >= f->n_vregs || f->vregs[d].width != 4) continue;
                if (!vreg_kind_is_integer(f, d)) continue;
                if (f->vregs[d].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE
                                         | IR_VREG_NO_SLOT | IR_VREG_CALL_SPLIT))
                    continue;
                if (o->mem.volatile_ || !o->mem.sym || ns_sym_bails(o->mem.sym)
                    || mem_bank_fn(&o->mem))
                    continue;
                if (u->kind != IR_ADD && u->kind != IR_SUB && u->kind != IR_AND
                    && u->kind != IR_OR && u->kind != IR_XOR) continue;
                int other = (u->src[1] == d) ? u->src[0]
                          : (u->kind != IR_SUB && u->src[0] == d) ? u->src[1] : -1;
                if (other < 0 || other == d
                    || u->dst < 0 || f->vregs[u->dst].width != 4
                    || !vreg_kind_is_integer(f, u->dst)
                    || f->vregs[other].width != 4)
                    continue;
                if (vreg_is_pr_dehl(f, d) || vreg_in_pr_bc(f, d)) continue;
                if (bb->live_out
                    && ir_bitset_get((const BitSet *)bb->live_out, d)) continue;
                int ndef, nuse;
                count_defs_uses(f, d, -1, &ndef, &nuse, NULL);
                if (ndef != 1 || nuse != 1) continue;
                /* The other operand parked on the data stack is popped by the
                   generic path only. */
                int parked = 0;
                for (int k = 0; k < bb->n_ops && !parked; k++)
                    if (bb->ops[k].kind == IR_PUSH_DEHL_LONG
                        && bb->ops[k].src[0] == other)
                        parked = 1;
                if (parked) continue;
                g_hc.long_mem[d] = o;
                f->vregs[d].flags |= IR_VREG_NO_SLOT;
            }
        }
    }
    /* word-mem-rhs: a width-2 integer global load read once, by the very next op,
       as an operand of a word ADD or SUB is not loaded; that op reads the global
       with `ld de,(sym)`, which leaves HL alone. Needs the absolute DE load, and a
       function with nothing homed in DE. */
    g_hc.word_mem = calloc((size_t)(f->n_vregs > 0 ? f->n_vregs : 1),
                           sizeof(const Op *));
    if (g_hc.word_mem && !opt_disabled("word-mem-rhs")
        && !IS_808x() && !IS_GBZ80() && !f->de_home_general) {
        int de_homed = 0, de_byte_homed = 0;
        for (int v = 0; v < f->n_vregs; v++) {
            PhysReg ph = ir_home_assigned(f, v);
            if (ph == IR_PR_DE) de_homed = 1;
            if (ph == IR_PR_E || ph == IR_PR_D) de_byte_homed = 1;
        }
        for (int b = 0; b < f->n_bbs && !de_byte_homed; b++) {
            const BB *bb = &f->bbs[b];
            for (int j = 0; j + 1 < bb->n_ops; j++) {
                const Op *o = &bb->ops[j];
                const Op *u = &bb->ops[j + 1];
                int d = o->dst;
                if (o->kind != IR_LD_MEM || o->mem.kind != IR_MEM_SYM) continue;
                if (d < 0 || d >= f->n_vregs || f->vregs[d].width != 2) continue;
                /* The user may come a few pure ops later: nothing between may
                   write memory, so the load can wait for it. */
                if (!opt_disabled("word-mem-defer")) {
                    int ku = -1;
                    for (int k = j + 1; k < bb->n_ops && ku < 0; k++) {
                        int us[16]; int nu = ir_op_uses(&bb->ops[k], us, 16);
                        for (int t = 0; t < nu; t++) if (us[t] == d) { ku = k; break; }
                        if (ku >= 0) break;
                        switch (bb->ops[k].kind) {
                        case IR_MOV: case IR_LD_IMM: case IR_LD_SYM: case IR_LD_STR:
                        case IR_LEA: case IR_ADD: case IR_SUB: case IR_RSUB:
                        case IR_AND: case IR_OR: case IR_XOR: case IR_SHL: case IR_SHR:
                        case IR_NEG: case IR_NOT: case IR_INC: case IR_DEC:
                        case IR_CONV_ZX: case IR_CONV_SX: case IR_CONV_TRUNC:
                            break;
                        case IR_LD_MEM:
                            if (bb->ops[k].mem.volatile_) k = bb->n_ops;
                            break;
                        default:
                            k = bb->n_ops;               /* anything else: stop */
                        }
                    }
                    if (ku < 0) continue;
                    u = &bb->ops[ku];
                }
                if (!vreg_kind_is_integer(f, d)) continue;
                if (f->vregs[d].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE
                                         | IR_VREG_NO_SLOT | IR_VREG_CALL_SPLIT
                                         | IR_VREG_PARAM))
                    continue;
                if (o->mem.volatile_ || !o->mem.sym || ns_sym_bails(o->mem.sym)
                    || mem_bank_fn(&o->mem) || o->mem.elem == KIND_CPTR)
                    continue;
                if (u->kind != IR_ADD && u->kind != IR_SUB) continue;
                if (u->src[0] < 0 || u->src[1] < 0) continue;
                int other = (u->src[1] == d) ? u->src[0]
                          : (u->kind == IR_ADD && u->src[0] == d) ? u->src[1] : -1;
                if (other < 0 || other == d
                    || u->dst < 0 || f->vregs[u->dst].width != 2
                    || !vreg_kind_is_integer(f, u->dst)
                    || f->vregs[other].width != 2
                    || (f->vregs[u->dst].flags & IR_VREG_VOLATILE))
                    continue;
                if (ir_home_assigned(f, d) != IR_PR_SPILL
                    && ir_home_assigned(f, d) != IR_PR_STACK)
                    continue;
                if (vreg_idx_home(f, u->dst) != IR_PR_NONE
                    || vreg_idx_home(f, other) != IR_PR_NONE
                    || vreg_in_exx(f, u->dst) || vreg_in_exx(f, other))
                    continue;
                if (bb->live_out
                    && ir_bitset_get((const BitSet *)bb->live_out, d)) continue;
                int ndef, nuse;
                count_defs_uses(f, d, -1, &ndef, &nuse, NULL);
                if (ndef != 1 || nuse != 1) continue;
                /* A value homed in DE other than the operands and the result
                   must not be live where the add reads the global. */
                if (de_homed) {
                    int gj = bc_op_global_index(f, bb, j);
                    int gu = gj + (int)(u - o);
                    int clash = (gj < 0);
                    for (int w = 0; w < f->n_vregs && !clash; w++) {
                        if (ir_home_assigned(f, w) != IR_PR_DE
                            || w == other || w == d || w == u->dst)
                            continue;
                        const LiveRange *lr = ir_live_range(f, w);
                        if (!lr || lr->start < 0
                            || (lr->start <= gu && lr->end >= gj))
                            clash = 1;
                    }
                    if (clash) continue;
                }
                g_hc.word_mem[d] = o;
                f->vregs[d].flags |= IR_VREG_NO_SLOT;
            }
        }
    }
    /* long-zx-fold: a single-use zero-extend of a frame word/byte, or constant
       shift by 8/16/24 of a frame long, whose only user is the next long
       AND/OR/XOR/ADD/SUB with a frame long as the other operand. The producer
       emits nothing when its user can read the bytes in place (frame-pointer
       mode); otherwise it is built as usual and handed over in the DEHL cache.
       Either way its result needs no slot. The frame mode is not final here, so
       it is tested where the ops are emitted. */
    g_hc.long_zx = calloc((size_t)(f->n_vregs > 0 ? f->n_vregs : 1),
                          sizeof(const Op *));
    g_hc.long_zx_keep = calloc((size_t)(f->n_vregs > 0 ? f->n_vregs : 1), 1);
    if (g_hc.long_zx && !opt_disabled("long-zx-fold")) {
        for (int b = 0; b < f->n_bbs; b++) {
            const BB *bb = &f->bbs[b];
            for (int j = 0; j + 1 < bb->n_ops; j++) {
                const Op *o = &bb->ops[j], *u = &bb->ops[j + 1];
                int d = o->dst, w = o->src[0];
                int is_zx = (o->kind == IR_CONV_ZX);
                int is_sh = ((o->kind == IR_SHR || o->kind == IR_SHL)
                             && o->src[1] < 0
                             && ((int)(o->imm & 0x1f) == 8 || (int)(o->imm & 0x1f) == 16
                                 || (int)(o->imm & 0x1f) == 24));
                if (!is_zx && !is_sh) continue;
                if (d < 0 || d >= f->n_vregs || f->vregs[d].width != 4) continue;
                if (w < 0 || w >= f->n_vregs) continue;
                if (is_zx && f->vregs[w].width != 1 && f->vregs[w].width != 2) continue;
                if (is_sh && f->vregs[w].width != 4) continue;
                if (!vreg_kind_is_integer(f, d) || !vreg_kind_is_integer(f, w)) continue;
                int arith_user = (u->kind == IR_ADD || u->kind == IR_SUB);
                if (u->kind != IR_AND && u->kind != IR_OR && u->kind != IR_XOR
                    && !arith_user) continue;
                /* ADD/SUB chain the carry: no sign fill, no zero first byte */
                if (arith_user && is_sh
                    && (o->kind == IR_SHL || (o->imm & IR_SHR_ARITH))) continue;
                if (u->src[0] < 0 || u->src[1] < 0) continue;
                int other = (u->src[0] == d) ? u->src[1] : (u->src[1] == d) ? u->src[0] : -1;
                if (other < 0 || other == d || other >= f->n_vregs
                    || f->vregs[other].width != 4 || !vreg_kind_is_integer(f, other))
                    continue;
                if (u->dst < 0 || u->dst >= f->n_vregs || f->vregs[u->dst].width != 4
                    || !vreg_kind_is_integer(f, u->dst)
                    || (f->vregs[u->dst].flags & (IR_VREG_VOLATILE | IR_VREG_ADDR_TAKEN)))
                    continue;
                if (f->vregs[d].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE
                                         | IR_VREG_NO_SLOT | IR_VREG_CALL_SPLIT))
                    continue;
                /* the sources must have a frame slot that holds the value, and
                   no register home that would leave the slot stale */
                if (!vreg_is_spilled(f, w) || !vreg_is_spilled(f, other)) continue;
                if (f->vregs[w].flags & (IR_VREG_NO_SLOT | IR_VREG_VOLATILE
                                         | IR_VREG_ADDR_TAKEN | IR_VREG_DEAD_SPILL))
                    continue;
                if (f->vregs[other].flags & (IR_VREG_NO_SLOT | IR_VREG_VOLATILE
                                             | IR_VREG_DEAD_SPILL))
                    continue;
                if (vreg_in_pr_bc(f, d)
                    || vreg_is_pr_de(f, u->dst) || vreg_in_pr_bc(f, u->dst))
                    continue;
                /* the folded operand's source is read from its slot: if the op
                   that defined it left it in the DEHL cache only (no store), the
                   slot is stale */
                {
                    int stale = 0;
                    for (int jd = j - 1; jd >= 0 && !stale; jd--) {
                        int df[8]; int nd = ir_op_defs(&bb->ops[jd], df, 8);
                        for (int t = 0; t < nd; t++)
                            if (df[t] == w) {
                                if (def_dst_dead(f, bb, jd)) stale = 1;
                                jd = -1;
                                break;
                            }
                    }
                    if (stale) continue;
                }
                if (bb->live_out
                    && ir_bitset_get((const BitSet *)bb->live_out, d)) continue;
                int dst_dead = def_dst_dead(f, bb, j + 1);
                if (!dst_dead && !vreg_is_pr_dehl(f, u->dst)
                    && (f->vregs[u->dst].flags & IR_VREG_NO_SLOT)) continue;
                int ndef, nuse;
                count_defs_uses(f, d, -1, &ndef, &nuse, NULL);
                if (ndef != 1 || nuse != 1) continue;
                int parked = 0;
                for (int k = 0; k < bb->n_ops && !parked; k++)
                    if (bb->ops[k].kind == IR_PUSH_DEHL_LONG
                        && (bb->ops[k].src[0] == other || bb->ops[k].src[0] == d))
                        parked = 1;
                if (parked) continue;
                g_hc.long_zx[d] = o;
                if (arith_user && g_hc.long_zx_keep) g_hc.long_zx_keep[d] = 1;
                else f->vregs[d].flags |= IR_VREG_NO_SLOT;
            }
        }
    }
    /* long-rmw-walk: `g op= h` on long globals, 8080 family and gbz80, where the
       result feeds only the store back to g: both globals are walked a byte at a
       time through A, so nothing is loaded or parked. */
    g_hc.long_rmw_ld = calloc((size_t)(f->n_vregs > 0 ? f->n_vregs : 1), sizeof(const Op *));
    g_hc.long_rmw_st = calloc((size_t)(f->n_vregs > 0 ? f->n_vregs : 1), sizeof(const Op *));
    if (g_hc.long_rmw_ld && g_hc.long_rmw_st && g_hc.long_mem
        && (IS_808x() || IS_GBZ80()) && !opt_disabled("long-rmw-walk")) {
        for (int b = 0; b < f->n_bbs; b++) {
            const BB *bb = &f->bbs[b];
            for (int j = 0; j + 3 < bb->n_ops; j++) {
                const Op *ld = &bb->ops[j], *op = &bb->ops[j + 2], *st = &bb->ops[j + 3];
                const Op *l2 = &bb->ops[j + 1];
                int v0 = ld->dst, v2 = l2->dst, v1 = op->dst;
                if (ld->kind != IR_LD_MEM || ld->mem.kind != IR_MEM_SYM) continue;
                if (l2->kind != IR_LD_MEM || !long_mem_of(f, v2)) continue;
                if (st->kind != IR_ST_MEM || st->mem.kind != IR_MEM_SYM || st->mem.chain) continue;
                if (op->kind != IR_ADD && op->kind != IR_SUB && op->kind != IR_AND
                    && op->kind != IR_OR && op->kind != IR_XOR) continue;
                if (v0 < 0 || v1 < 0 || v0 >= f->n_vregs || v1 >= f->n_vregs) continue;
                if (f->vregs[v0].width != 4 || !vreg_kind_is_integer(f, v0)) continue;
                if (ld->mem.volatile_ || st->mem.volatile_ || !ld->mem.sym || ns_sym_bails(ld->mem.sym)
                    || mem_bank_fn(&ld->mem) || mem_bank_fn(&st->mem))
                    continue;
                if (st->mem.sym != ld->mem.sym || st->mem.offset != ld->mem.offset) continue;
                if (st->src[0] != v1) continue;
                int ok = (op->src[0] == v0 && op->src[1] == v2)
                      || (op->kind != IR_SUB && op->src[0] == v2 && op->src[1] == v0);
                if (!ok) continue;
                if (f->vregs[v0].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE | IR_VREG_NO_SLOT
                                          | IR_VREG_CALL_SPLIT)) continue;
                if (f->vregs[v1].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE | IR_VREG_CALL_SPLIT))
                    continue;
                if (vreg_in_pr_bc(f, v0) || vreg_in_pr_bc(f, v1)) continue;
                /* v0 and v1: exactly one def and one use, none live out */
                int n0 = 0, n1 = 0, d0 = 0, d1 = 0;
                for (int bb2 = 0; bb2 < f->n_bbs; bb2++)
                    for (int k = 0; k < f->bbs[bb2].n_ops; k++) {
                        const Op *p = &f->bbs[bb2].ops[k];
                        int df[8]; int nd = ir_op_defs(p, df, 8);
                        for (int t = 0; t < nd; t++) { if (df[t] == v0) d0++; if (df[t] == v1) d1++; }
                        int us[16]; int nu = ir_op_uses(p, us, 16);
                        for (int t = 0; t < nu; t++) { if (us[t] == v0) n0++; if (us[t] == v1) n1++; }
                    }
                if (d0 != 1 || n0 != 1 || d1 != 1 || n1 != 1) continue;
                if (bb->live_out && (ir_bitset_get((const BitSet *)bb->live_out, v0)
                                     || ir_bitset_get((const BitSet *)bb->live_out, v1)))
                    continue;
                g_hc.long_rmw_ld[v0] = ld;
                g_hc.long_rmw_st[v1] = st;
                f->vregs[v0].flags |= IR_VREG_NO_SLOT;
                f->vregs[v1].flags |= IR_VREG_NO_SLOT;
            }
        }
    }
    /* Auto-push param: a fastcall register param that spills is materialised by a `push` at entry instead of
       stash+alloc+store. Flag it here (vreg_to_phys is final) so ir_assign_slots places it at the top frame
       offset and emit_prologue pushes it; the flag persists through the word-home revert re-run of
       ir_assign_slots. Width 1 too: the byte arrives in L, so `push hl` materialises it at the slot's low
       byte and it is treated as a 2-byte slot (a no-push register-resident form is a future refinement). */
    /* __z88dk_fastcall(1) fast entry: every register argument either spilled
       (pushed at the top of the frame, its slot) or in a slotless word home in
       DE, BC or an index register (one move before the frame allocation). Any
       other shape takes the general placement in emit_prologue. */
    fc1_decide(f);
    if (ir_fastcall_de_arg_vreg(f) < 0) {
        int fc = ir_fastcall_arg_vreg(f);
        /* Only when the fastcall arg is the SOLE parameter. With any caller-stack
           param (multi-arg fastcall: rightmost in HL, the rest pushed), the
           autopush `push hl` shifts sp, but the body reads those stack params
           sp-relative WITHOUT accounting for the push (and the epilogue doesn't
           reclaim it) — so `a` reads the return address and `ret` pops the pushed
           arg → wild jump. sccz80 compensates (read at sp+N, `pop bc` before ret);
           80cc doesn't, so exclude the multi-arg case (it reverts to the correct
           non-autopush path). */
        int other_stack_param = 0;
        if (fc >= 0)
            for (int v = 0; v < f->n_vregs; v++)
                if ((f->vregs[v].flags & IR_VREG_PARAM) && v != fc) {
                    other_stack_param = 1; break;
                }
        if (fc >= 0 && !other_stack_param
            && ir_home_assigned(f, fc) == IR_PR_SPILL) {
            int w = f->vregs[fc].width;
            if (w == 1 || w == 2 || w == 4)
                f->vregs[fc].flags |= IR_VREG_AUTOPUSH;
        }
    }
    /* Rematerialization table: a width-2 vreg with EXACTLY ONE def that is
       LD_IMM or LD_SYM (non-bailing, non-addr-taken, non-volatile) is a
       loop-invariant constant — remember its defining op so cache-miss loads
       re-emit the constant instead of reloading a slot. Built BEFORE
       ir_assign_slots so the NO_SLOT tagging (constants need no slot — they
       rematerialise) shrinks the frame and drops the def's spill store. */
    {   /* Single-def IR_LEA map: which frame slot (and displacement) a
           pointer vreg names. Ungated — it only records a fact. */
        int nv = f->n_vregs > 0 ? f->n_vregs : 1;
        int *nd = calloc((size_t)nv, sizeof(int));
        g_hc.lea_def = calloc((size_t)nv, sizeof(const Op *));
        if (nd && g_hc.lea_def) {
            for (int b = 0; b < f->n_bbs; b++)
                for (int j = 0; j < f->bbs[b].n_ops; j++) {
                    const Op *o = &f->bbs[b].ops[j];
                    if (o->dst >= 0 && o->dst < nv) {
                        nd[o->dst]++;
                        g_hc.lea_def[o->dst] = (o->kind == IR_LEA) ? o : NULL;
                    }
                }
            for (int v = 0; v < nv; v++)
                if (nd[v] != 1) g_hc.lea_def[v] = NULL;
        }
        free(nd);
    }
    g_hc.remat_def = calloc((size_t)(f->n_vregs > 0 ? f->n_vregs : 1),
                         sizeof(const Op *));
    if (g_hc.remat_def && !opt_disabled("remat")) {
        int *ndef = calloc((size_t)(f->n_vregs > 0 ? f->n_vregs : 1), sizeof(int));
        /* A symbol address used as a STORE base (`ld (hl/bc),a` write-back) is NOT
           NO_SLOT-eligible: the pointer-store RMW lowering holds the base in a
           register across the value computation and does not compose with
           just-in-time rematerialisation (the base in HL gets clobbered by the
           value's `pop hl`; bitfield store miscompile). Keep those slotted — their
           pre-change behaviour (read-remat + slot) is correct. */
        int *store_base = calloc((size_t)(f->n_vregs > 0 ? f->n_vregs : 1), sizeof(int));
        /* ...UNLESS every such store folds to an absolute `ld (sym+off),hl`.
           That path (gen_st_mem) never materialises the base at all, so the
           register-across-the-value hazard the exclusion guards simply does not
           arise, and keeping the slot leaves a DEAD store to a slot nothing ever
           reads. Track the stores that CANNOT fold; a base with none of those is
           safe to treat as the plain symbol-address constant it is. */
        int *store_base_hard = calloc((size_t)(f->n_vregs > 0 ? f->n_vregs : 1),
                                      sizeof(int));
        /* remat-LEA was gated to CALLLESS functions: a &local recomputed while
           call arguments are half-pushed must count those pushes (sortbench
           qsort_rec's cmp(&v[j],&pivot) took the wrong address). load_to_hl_adj
           now hands its sp_adj to the remat, so calls are allowed. It needs
           lea-call-args too: without it a calling function parks its frame
           addresses with pushes nothing pops, and SP no longer matches
           cur_sp_adjust. `--opt-disable=remat-lea-call` restores the gate. */
        int func_has_call = 0;
        if (ndef && store_base && store_base_hard) {
            for (int b = 0; b < f->n_bbs; b++)
                for (int j = 0; j < f->bbs[b].n_ops; j++) {
                    const Op *so = &f->bbs[b].ops[j];
                    if (so->kind == IR_CALL) func_has_call = 1;
                    if (so->kind == IR_ST_MEM && so->mem.kind == IR_MEM_VREG
                        && so->mem.base >= 0 && so->mem.base < f->n_vregs) {
                        store_base[so->mem.base] = 1;
                        /* Mirrors gen_st_mem's fold precondition. */
                        if (so->mem.post_step || so->src[0] < 0)
                            store_base_hard[so->mem.base] = 1;
                    }
                }
            /* Count via ir_op_defs — some ops define through a non-dst field
               (e.g. IR_POSTSTEP self-steps src[0]); counting op->dst alone
               undercounts and would mis-tag a loop-carried counter as a
               single-def constant. */
            for (int b = 0; b < f->n_bbs; b++)
                for (int j = 0; j < f->bbs[b].n_ops; j++) {
                    int defs[8];
                    int nd = ir_op_defs(&f->bbs[b].ops[j], defs, 8);
                    for (int k = 0; k < nd; k++)
                        if (defs[k] >= 0 && defs[k] < f->n_vregs) ndef[defs[k]]++;
                }
            for (int b = 0; b < f->n_bbs; b++)
                for (int j = 0; j < f->bbs[b].n_ops; j++) {
                    const Op *o = &f->bbs[b].ops[j];
                    int d = o->dst;
                    if (d < 0 || d >= f->n_vregs || ndef[d] != 1) continue;
                    /* [remat-imm32] A 4-byte constant read only as helper-call
                       arguments (f32 operands): each read is `ld hl;ld de`
                       via load_to_dehl, so it needs no def and no slot. */
                    if (f->vregs[d].width == 4 && o->kind == IR_LD_IMM
                        && !(f->vregs[d].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE
                                                  | IR_VREG_PARAM))
                        && !opt_disabled("remat-imm32")
                        && imm32_only_hcall_args(f, d)) {
                        g_hc.remat_def[d] = o;
                        f->vregs[d].flags |= IR_VREG_NO_SLOT;
                        continue;
                    }
                    if (f->vregs[d].width != 2) continue;
                    /* A parameter's incoming value is not counted by ndef. A
                       conditional assignment must not make it rematerialisable.
                       See test/suites/long_ir/parremat.c. */
                    if (f->vregs[d].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE
                                             | IR_VREG_PARAM))
                        continue;
                    const Op *rd = NULL;
                    if (o->kind == IR_LD_IMM)
                        rd = o;
                    else if (o->kind == IR_LD_SYM && o->mem.sym
                             && !ns_sym_bails(o->mem.sym))
                        rd = o;
                    /* A string-literal address is a link-time immediate. */
                    else if (o->kind == IR_LD_STR)
                        rd = o;
                    /* [remat-lea] Recompute `&local` at each use (emit_remat_word) instead of spilling and reloading it: the
                       slot offset is fixed per function and cur_sp_adjust is tracked. Two exclusions: a PR_STACK
                       tenant (parked with push/pop, so dropping the slot orphans half the pair and shifts every later
                       sp-relative offset: irgaps miscompiled), and store-base LEAs, which keep their slot. ez80 fp takes
                       it too (`--opt-disable=remat-lea-ez80fp` excludes it). adr/0040. */
                    else if (o->kind == IR_LEA && o->src[0] >= 0
                             && (!func_has_call || (!opt_disabled("remat-lea-call")
                                                    && !opt_disabled("lea-call-args")))
                             && ir_home_at(f, o->dst) != IR_PR_STACK
                             && !(IS_EZ80() && fp_active(f)
                                  && opt_disabled("remat-lea-ez80fp")))
                        rd = o;
                    if (rd) {
                        g_hc.remat_def[d] = rd;
                        /* A compile-time constant (immediate or symbol address) is rematerialisable at every use for the cost of a
                           slot reload, so it needs NO slot: skipping it drops the def's spill store (often dead) and the
                           frame slot, and reads rematerialise via emit_remat_word. EXCLUDE store bases: the pointer-store
                           RMW holds the base in a register across the value computation and does not compose with
                           just-in-time rematerialisation (the base in HL is clobbered by the value's `pop hl`: bitfield on
                           a global, MMIO `*(T*)K = v`); those keep their slot. */
                        if (store_base[d]
                            && (store_base_hard[d] || rd->kind != IR_LD_SYM))
                            continue;
                        f->vregs[d].flags |= IR_VREG_NO_SLOT;
                    }
                }
            free(ndef);
        }
        free(store_base); free(store_base_hard);
    }
    /* [long-zx-fold] reads its source from the slot, and a constant has just lost it */
    for (int d = 0; g_hc.long_zx && d < f->n_vregs; d++) {
        const Op *o = g_hc.long_zx[d];
        if (!o || !(f->vregs[o->src[0]].flags & IR_VREG_NO_SLOT)) continue;
        g_hc.long_zx[d] = NULL;
        if (g_hc.long_zx_keep && g_hc.long_zx_keep[d]) g_hc.long_zx_keep[d] = 0;
        else f->vregs[d].flags &= ~IR_VREG_NO_SLOT;
    }
    compute_no_slot_wide(f);
    ir_assign_slots(f);
    /* Frameless (Tier-B): decided once frame_size + homes are known; must be set
       before any fp_active/frame_has_saved_fp use (prepick region proof, render).
       Changes param_caller_off's saved-IX offset (frame_has_saved_fp=0 → +2). */
    L.cur_frameless = frameless_ok(f);
    /* IR_DUMP_ALLOC prints the IR with phys-reg assignments and live ranges
       (distinct from the pre-lower IR_DUMP — reflects the allocator's view). */
    if (getenv("IR_DUMP_ALLOC"))
        ir_dump_func(stderr, f);
    /* Bumped once per function — both lowering passes (when lazy spill
       does two) share the same func label prefix. */
    L.func_emit_idx++;
    /* Structural IR verify (opt-in via IR_VERIFY): runs after ir_alloc/
       ir_assign_slots so the spilled-slot check sees populated
       vreg_to_phys[]. Reports to stderr; IR_VERIFY_ABORT turns a
       violation fatal. `stage` carries func_emit_idx so a report maps to
       the L_f<idx> labels in the emitted asm. */
    lower_verify_on = getenv("IR_VERIFY") != NULL;
    if (getenv("IR_VERIFY")) {
        char stage[24];
        snprintf(stage, sizeof stage, "lower f%d", L.func_emit_idx);
        int viol = ir_verify_func(f, stage);
        /* Compaction ran above, so there must be no orphan vregs left — a
           residual one means a slot was missed or a later pass minted dead
           state. Folded into IR_VERIFY as a standing tripwire. */
        viol += ir_report_dead_vregs(f, stage, 1);
        if (viol && getenv("IR_VERIFY_ABORT"))
            abort();
    }

    /* No function label here — the surrounding legacy scaffolding
       (declparse.c + codegen.c) already emits `._<name>`. The render
       helper emits the prologue + body inside that label. */

    /* Per-BB hl_out: which vreg HL holds at the end of the BB's
       emission, or -1 if unknown. Used to carry the cache across
       BB boundaries when all already-lowered predecessors agree
       on the HL state. */
    int *bb_hl_out = malloc((size_t)f->n_bbs * sizeof(int));
    int *bb_lowered = calloc((size_t)f->n_bbs, sizeof(int));
    /* [hl-mem-carry] per-BB exit fact, and the BBs a switch can reach (those
       edges are not in succ[], so the predecessor table misses them). */
    L.bb_hlm_sym = calloc((size_t)f->n_bbs, sizeof(SYMBOL *));
    L.bb_hlm_off = calloc((size_t)f->n_bbs, sizeof(int));
    L.bb_sw_target = calloc((size_t)f->n_bbs, 1);
    if (L.bb_sw_target)
        for (int i = 0; i < f->n_bbs; i++)
            for (int j = 0; j < f->bbs[i].n_ops; j++) {
                const Op *o = &f->bbs[i].ops[j];
                if (o->kind != IR_SWITCH || !o->sw) continue;
                for (int c = 0; c < o->sw->n_cases; c++)
                    if (o->sw->target_bb[c] >= 0 && o->sw->target_bb[c] < f->n_bbs)
                        L.bb_sw_target[o->sw->target_bb[c]] = 1;
                if (o->sw->default_bb >= 0 && o->sw->default_bb < f->n_bbs)
                    L.bb_sw_target[o->sw->default_bb] = 1;
            }
    /* Per-BB pending-spill out: which width-2 vreg (if any) left this BB
       deferred (unstored, riding the HL carry) — the dual of bb_hl_out
       for the lazy-spill cross-BB carry. -1 = none. */
    int *bb_pending_out = malloc((size_t)f->n_bbs * sizeof(int));
    /* Byte-home cross-BB residency map: which slot-backed
       home (E/D) each BB exits with in its register. Module-static so it
       needn't thread through lower_func_render's signature. */
    L.bb_byte_out = malloc((size_t)f->n_bbs * sizeof(int));
    if (L.bb_byte_out)
        for (int i = 0; i < f->n_bbs; i++) L.bb_byte_out[i] = -1;
    L.bb_byte_out_dirty = calloc((size_t)f->n_bbs, sizeof(int));
    L.bb_a_out = malloc((size_t)f->n_bbs * sizeof(int));
    if (L.bb_a_out)
        for (int i = 0; i < f->n_bbs; i++) L.bb_a_out[i] = -1;
    L.vreg_wc = (f->n_vregs > 0) ? calloc((size_t)f->n_vregs, sizeof(int)) : NULL;
    if (L.vreg_wc)
        for (int i = 0; i < f->n_bbs; i++)
            for (int j = 0; j < f->bbs[i].n_ops; j++) {
                const Op *o = &f->bbs[i].ops[j];
                if (o->dst >= 0 && o->dst < f->n_vregs) L.vreg_wc[o->dst]++;
                if (o->kind == IR_POSTSTEP && o->src[0] >= 0
                    && o->src[0] < f->n_vregs) L.vreg_wc[o->src[0]]++;
            }
    /* (remat_def table built earlier, BEFORE ir_assign_slots, so its NO_SLOT
       tagging is seen by slot assignment — see the block above gen ir_assign_slots.) */
    /* Predecessor table: bb_preds[bb] = list of pred bb ids,
       bb_pred_cnt[bb] = length. Derived from succ[] of every BB plus the
       targets of a switch, which succ[] does not list: without them a case
       block reached by fall-through looked single-predecessor and inherited
       the fall-through's HL. */
    int *bb_pred_cnt = calloc((size_t)f->n_bbs, sizeof(int));
    int **bb_preds = calloc((size_t)f->n_bbs, sizeof(int *));
    int *sl = malloc((size_t)(f->n_bbs > 0 ? f->n_bbs : 1) * sizeof(int));
    for (int i = 0; i < f->n_bbs; i++) {
        bb_hl_out[i] = -1;
        bb_pending_out[i] = -1;
        int ns = sl ? bb_all_succ(f, i, sl) : 0;
        for (int s = 0; s < ns; s++) bb_pred_cnt[sl[s]]++;
    }
    for (int i = 0; i < f->n_bbs; i++) {
        if (bb_pred_cnt[i] > 0)
            bb_preds[i] = malloc(bb_pred_cnt[i] * sizeof(int));
    }
    {
        int *fill = calloc((size_t)f->n_bbs, sizeof(int));
        for (int i = 0; i < f->n_bbs; i++) {
            int ns = sl ? bb_all_succ(f, i, sl) : 0;
            for (int s = 0; s < ns; s++)
                bb_preds[sl[s]][fill[sl[s]]++] = i;
        }
        free(fill);
    }
    free(sl);

    /* Trampoline elision: a BB whose only op is IR_BR emits as a
       `defc L_fN_bb_X = L_fN_bb_Y` label alias instead of label+jp —
       saves 3 bytes and a 10T hop on every path through. Chains are
       chased to the final target; cycles (`while(1);`) and the entry
       BB (the prologue falls through into it) are excluded. z80asm
       resolves forward defc references at link time. */
    int *bb_alias = calloc((size_t)f->n_bbs, sizeof(int));
    if (bb_alias) {
        for (int i = 0; i < f->n_bbs; i++) {
            bb_alias[i] = -1;
            if (i == 0) continue;
            BB *bb = &f->bbs[i];
            if (bb->n_ops == 1 && bb->ops[0].kind == IR_BR)
                bb_alias[i] = bb->ops[0].label;
        }
        for (int i = 0; i < f->n_bbs; i++) {
            if (bb_alias[i] < 0) continue;
            int t = bb_alias[i], hops = 0;
            while (t >= 0 && t < f->n_bbs && bb_alias[t] >= 0
                   && hops < f->n_bbs) {
                t = bb_alias[t];
                hops++;
            }
            if (hops >= f->n_bbs || t < 0 || t >= f->n_bbs || t == i)
                bb_alias[i] = -1;       /* cycle / bogus — emit normally */
            else
                bb_alias[i] = t;
        }
    }

    /* Word DE-home tentative-pick gate — see confirm_word_home_pick below. */
    confirm_word_home_pick(f, bb_alias);

    /* === Pass driver ===
       Flag-off: a single render with deferral off. Flag-on: pass 1 renders
       deferral-off into a throwaway stream purely to populate the COMPLETE
       bb_hl_out HL-tenant map (deferral never changes which vreg HL holds at
       a BB end), then pass 2 renders for real with deferral on, its cross-BB
       defer decision consulting that complete map. */
    int rc;
    /* Render the function body to a scratch file, then copy to `out` dropping
       dead BB labels (emit_dropping_dead_bb_labels).
       to writing `out` directly. */
    int elide_labels = 1;
    int max_bb = -1;
    for (int i = 0; i < f->n_bbs; i++)
        if (f->bbs[i].id > max_bb) max_bb = f->bbs[i].id;
    int *bb_hl_out_p1 = NULL;
    FILE *rout;
    int df_retry_done = 0;   /* dead-frame elision: at most one re-lower */
    int ds_retry_done = 0;   /* [dead-store] dead byte-spill elision: one re-lower */
    hlpin_off = 0; hlpin_clear();   /* [hl-pin] per function */
    int dsd_retry = 0;       /* [dead-slot-drop] 1 = dropped, 2 = restored */
    dsd_narrow_only = 0;
    int ssr_off = 0, ssr_viol = 0;   /* [ss-evidence] fallen back / to fall back */
    char *ss_keep = NULL; int ss_nkeep = 0, ss_tries = 0;   /* stores the check found live, by op number */
    long dsd_pre = 0;        /* render size before the drop */
    dsd_ncand = 0;
    int bpk_done = 0;        /* [byte-park] 1 = parked, not yet accepted, 2 = settled */
    long bpk_pre = 0;        /* render size before the park */
    long bpk_pre_t = 0;      /* ...and its tick estimate */
    int bpk_dropped = 0;
    int *bpk_slots = NULL, bpk_frame = 0;
    rearb_bias = 0;
    int hd_retries = 0;      /* [home-demote] unrealizable homes: re-lowers so far */
    ir_alloc_veto_reset();   /* vetoes last across the retries of ONE function */
    ir_alloc_de_veto_state_reset();
    /* [IR_HOMEMAP] Inert: dump every vreg's home, slot and residency window.
       hr_recoverability_verify only compares vregs that BOTH carry a pair/byte
       home in vreg_to_phys, so it is blind to a home clobbered by a register
       used as SCRATCH. This shows the raw map so the two can be told apart. */
    if (getenv("IR_HOMEMAP")) {
        for (int v = 0; v < f->n_vregs; v++) {
            PhysReg pr = ir_home_assigned(f, v);
            const LiveRange *lr = ir_live_range(f, v);
            fprintf(stderr, "HOMEMAP %-16s v%-4d phys=%-6s slot=%-5d "
                    "home=[%d,%d] live=[%d,%d] w=%d flags=%#x\n",
                    f->fn ? ir_sym_name(f->fn) : "?", v, ir_phys_name(pr),
                    f->vreg_spill_slot ? f->vreg_spill_slot[v] : -1,
                    ir_home_lo_of(f, v), ir_home_hi_of(f, v),
                    lr ? lr->start : -1, lr ? lr->end : -1,
                    f->vregs[v].width, f->vregs[v].flags);
        }
    }
    /* The lowering swaps commutative operands in place, so a re-render of this
       function would start from the first render's mutated IR. Take the
       operands as the first render finds them and put them back before each
       render. */
    if (!retry_src_snap && !opt_disabled("retry-ir-restore")) {
        int t = 0;
        for (int b = 0; b < f->n_bbs; b++) t += f->bbs[b].n_ops;
        retry_src_n = t;
        retry_src_snap = t ? malloc((size_t)t * 2 * sizeof(int)) : NULL;
        if (retry_src_snap) {
            int q = 0;
            for (int b = 0; b < f->n_bbs; b++)
                for (int o = 0; o < f->bbs[b].n_ops; o++) {
                    retry_src_snap[q++] = f->bbs[b].ops[o].src[0];
                    retry_src_snap[q++] = f->bbs[b].ops[o].src[1];
                }
        }
    }
 deadframe_retry:
    /* A re-render can find a register argument's slot gone: decide again. */
    if (fc1_decide(f)) {
        ir_assign_slots(f);
        L.cur_frameless = frameless_ok(f);
    }
    if (retry_src_snap) {
        int q = 0;
        for (int b = 0; b < f->n_bbs; b++)
            for (int o = 0; o < f->bbs[b].n_ops; o++) {
                f->bbs[b].ops[o].src[0] = retry_src_snap[q++];
                f->bbs[b].ops[o].src[1] = retry_src_snap[q++];
            }
    }
    dsd_viol = 0;
    bpk_viol = 0; bpk_pushes = 0; bpk_pops = 0;
    /* Render into a DISCARDABLE buffer. The dead-store / dead-frame retries below `goto deadframe_retry` and
       discard the first attempt with `fclose(rout)`, which discards nothing unless rout is a temp file; with
       rout aliased to `out` the retry APPENDED a second copy of the function and z80asm rejected the
       duplicate L_f<n>_bb_0. If tmpfile() is unavailable we write `out` directly and must suppress the
       retries, since there is no way to take the first render back. */
    rout = tmpfile();
    if (!rout) { rout = out; elide_labels = 0; }
    /* [home-demote] Recovery needs a discardable render and one attempt only. */
    hd_nbad = 0;
    hd_retry_ok = (rout != out) && hd_retries < HD_MAX_RETRIES;
    /* [hl-pin] Plan against this attempt's allocation. It needs a discardable
       render: a violation is only found after the fact. */
    L.hlpin_viol = 0; L.hlpin_used = 0; L.hlpin_watch = 0; L.hlpin_exempt = 0;
    if (rout != out) hlpin_plan(f); else hlpin_clear();
    /* [IR_BC_STEP_CALL] Rebuild the watch list each attempt — a home-demote
       retry re-runs ir_alloc, which can change who holds PR_BC. Only a
       WRITTEN PARAM_IN_PLACE vreg is at risk (a read-only one is always
       correct to re-derive from its slot); write_count is a cheap static
       scan, not allocator state, so this is independent of ir_alloc's own
       bookkeeping which is already out of scope by this point. */
    bcstep_nwatch = 0;
    if (getenv("IR_BC_STEP_CALL"))
        for (int v = 0; v < f->n_vregs; v++) {
            if (ir_home_assigned(f, v) != IR_PR_BC) continue;
            if (!(f->vregs[v].flags & IR_VREG_PARAM_IN_PLACE)) continue;
            int wc = 0;
            for (int b = 0; b < f->n_bbs; b++)
                for (int j = 0; j < f->bbs[b].n_ops; j++)
                    if (f->bbs[b].ops[j].dst == v) wc++;
            if (wc == 0) continue;
            if (bcstep_nwatch < (int)(sizeof bcstep_watch / sizeof bcstep_watch[0])) {
                bcstep_watch[bcstep_nwatch] = v;
                bcstep_reload_count[bcstep_nwatch] = 0;
                bcstep_nwatch++;
            }
        }
    /* Static lazy-spill state — off unless the two-pass path arms it. */
    L.ss_phase = 0;
    L.ss_op_base = NULL;
    L.ss_op_store = NULL;
    L.ss_op_reload = NULL;
    L.ss_op_cacheread = NULL;
    L.ss_store_dead = NULL;
    L.ss_cur_g = -1;
    L.ss_pinned = 0;
    bb_hl_out_p1 = malloc((size_t)f->n_bbs * sizeof(int));
    /* Snapshot the only operands the lowering loop mutates in place
       (the commutative-swap at the DEHL-cache lookahead, ~src[0]<->
       src[1] of the next op). Pass 1 re-applies that swap; without a
       restore, pass 2 would lower already-swapped IR and its
       downstream lookaheads (e.g. the inline-push predictor) would
       diverge from a single pass. */
    int total_ops = 0;
    int *op_base = malloc((size_t)(f->n_bbs > 0 ? f->n_bbs : 1)
                          * sizeof(int));
    for (int b = 0; b < f->n_bbs; b++) {
        if (op_base) op_base[b] = total_ops;
        total_ops += f->bbs[b].n_ops;
    }
    int osz = total_ops > 0 ? total_ops : 1;
    int *op_store = malloc((size_t)osz * sizeof(int));
    int *op_reload = malloc((size_t)osz * 2 * sizeof(int));
    int *op_cacheread = malloc((size_t)osz * 2 * sizeof(int));
    if (op_store) for (int i = 0; i < osz; i++) op_store[i] = -1;
    if (op_reload) for (int i = 0; i < osz * 2; i++) op_reload[i] = -1;
    if (op_cacheread) for (int i = 0; i < osz * 2; i++) op_cacheread[i] = -1;
    int *src_snap = total_ops
        ? malloc((size_t)total_ops * 2 * sizeof(int)) : NULL;
    if (src_snap) {
        int t = 0;
        for (int b = 0; b < f->n_bbs; b++)
            for (int o = 0; o < f->bbs[b].n_ops; o++) {
                src_snap[t++] = f->bbs[b].ops[o].src[0];
                src_snap[t++] = f->bbs[b].ops[o].src[1];
            }
    }
    int alloc_ok = bb_hl_out_p1 && op_base && op_store && op_reload
        && op_cacheread && (src_snap || !total_ops);
    /* [ss-evidence] Needs a discardable render to fall back from. */
    ssr_mode = alloc_ok && !ssr_off && rout != out
               && !opt_disabled("ss-evidence");
    if (ssr_mode) {
        ssr_nops = osz; ssr_bail = 0; ssr_f = f;
        ssr_read = calloc((size_t)osz * SSR_K * 2, sizeof(int));
        if (!ssr_read) ssr_mode = 0;
    }
    /* Scratch sink for pass 1: only its slot-store side-effects (the ss_op_*
       arrays) matter — the rendered text is discarded. tmpfile() is portable;
       open_memstream is POSIX-only (absent on mingw/Windows). */
    FILE *scratch = alloc_ok ? tmpfile() : NULL;
    if (!scratch) {
        /* Degraded (OOM / no memstream): single deferral-off pass.
           Correct, just forgoes the lazy win. */
        rc = lower_func_render(rout, f, 0, NULL, bb_hl_out, bb_lowered,
                               bb_pending_out, bb_pred_cnt, bb_preds,
                               bb_alias);
        free(src_snap);
    } else {
        /* Pass 1: record the slot stores/reloads the lowerer emits. */
        L.ss_op_base = op_base;
        L.ss_op_store = op_store;
        L.ss_op_reload = op_reload;
        L.ss_op_cacheread = op_cacheread;
        L.ss_store_dead = NULL;
        L.ss_pinned = 0;
        L.ss_phase = 1;
        rc = lower_func_render(scratch, f, 0, NULL, bb_hl_out,
                               bb_lowered, bb_pending_out, bb_pred_cnt,
                               bb_preds, bb_alias);
        L.ss_phase = 0;
        fclose(scratch);
        /* Restore the operands pass 1 swapped in place (see snapshot
           above) so pass 2 lowers the same IR a single pass would. */
        if (src_snap) {
            int t = 0;
            for (int b = 0; b < f->n_bbs; b++)
                for (int o = 0; o < f->bbs[b].n_ops; o++) {
                    f->bbs[b].ops[o].src[0] = src_snap[t++];
                    f->bbs[b].ops[o].src[1] = src_snap[t++];
                }
        }
        if (rc == 0) {
            /* Backward slot-liveness → which spill stores are dead.
               ss_pinned (an op with >2 distinct reloads — never seen
               in practice) bails to no elision, which is correct. */
            if (ssr_mode && ssr_bail) ssr_mode = 0;
            signed char *store_dead = L.ss_pinned ? NULL
                : ss_compute_dead(f, op_base, total_ops, op_store,
                                  op_reload, op_cacheread);
            /* A store an earlier attempt dropped and then found it needed. */
            if (store_dead && ss_keep && ss_nkeep == total_ops)
                for (int g = 0; g < total_ops; g++)
                    if (ss_keep[g]) store_dead[g] = 0;
            /* [ss-evidence] Pass 2 records its own reads: a store it
               dropped must still be dead by them. */
            if (ssr_mode) {
                memset(ssr_read, 0, (size_t)ssr_nops * SSR_K * 2 * sizeof(int));
                for (int i = 0; i < osz * 2; i++) op_reload[i] = op_cacheread[i] = -1;
            }
            /* Pass 2: skip the dead stores. */
            L.ss_store_dead = store_dead;
            L.ss_phase = store_dead ? 2 : 0;
            rc = lower_func_render(rout, f, 1, bb_hl_out_p1, bb_hl_out,
                                   bb_lowered, bb_pending_out,
                                   bb_pred_cnt, bb_preds, bb_alias);
            L.ss_phase = 0;
            L.ss_store_dead = NULL;
            if (rc == 0 && ssr_mode && store_dead) {
                signed char *chk = (ssr_bail || L.ss_pinned) ? NULL
                    : ss_compute_dead(f, op_base, total_ops, op_store,
                                      op_reload, op_cacheread);
                for (int g = 0; g < total_ops; g++)
                    if (store_dead[g] && (!chk || !chk[g])) {
                        ssr_viol = 1;
                        if (ss_nkeep != total_ops) {
                            free(ss_keep);
                            ss_keep = calloc((size_t)osz, 1);
                            ss_nkeep = ss_keep ? total_ops : 0;
                        }
                        if (ss_keep) ss_keep[g] = 1;
                    }
                free(chk);
            }
            free(store_dead);
        }
        free(src_snap);
    }
    free(op_base);
    free(op_store);
    free(op_reload);
    free(op_cacheread);
    L.ss_op_base = NULL;
    L.ss_op_store = NULL;
    L.ss_op_reload = NULL;
    L.ss_op_cacheread = NULL;
    free(ssr_read);
    ssr_read = NULL; ssr_mode = 0;
    /* [ss-evidence] Pass 2 read a slot whose store pass 1 found dead: render
       again with the store kept by the conservative rule. */
    if (ssr_viol && rout != out) {
        ssr_viol = 0;
        ssr_off = !ss_keep || ++ss_tries >= 4;   /* checked again, unless it does not settle */
        free(bb_hl_out_p1); bb_hl_out_p1 = NULL;
        fclose(rout);
        if (!opt_disabled("hlpin-reset")) hlpin_off = 0;   /* [hl-pin] this retry may remove what the pin tripped on */
        goto deadframe_retry;
    }
    /* [hl-pin] Something in the loop wrote HL, or the pinned compare was not the
       one emitted: lower again with the bound read as it always was. */
    L.hlpin_watch = 0;
    if (hlpin.on && rout != out && (L.hlpin_viol || !L.hlpin_used)) {
        hlpin_off = 1;
        free(bb_hl_out_p1); bb_hl_out_p1 = NULL;
        fclose(rout);
        goto deadframe_retry;
    }
    /* [byte-park] Keep the parks only if every one was popped by its reader and the
       function got smaller, and no slower unless size is what was asked for;
       otherwise put the slots back. */
    if (bpk_home && rout != out) {
        int bad = rc != 0 || bpk_viol || bpk_pushes != bpk_pops;
        /* Give the bytes that did not work their slots back and keep the others. */
        int left = 0, dropped = 0;
        if (rc == 0 && bpk_viol)
            for (int v = 0; v < f->n_vregs; v++) {
                if (bpk_home[v] == 2) {
                    if (f->vreg_to_phys[v] == IR_PR_STACK) f->vreg_to_phys[v] = IR_PR_SPILL;
                    bpk_home[v] = 0;
                    dropped++;
                } else if (bpk_home[v]) {
                    left++;
                }
            }
        if (dropped && left && !bpk_dropped) {
            bpk_dropped = 1;           /* once: each try is another render */
            hd_nbad = 0;
            ir_assign_slots(f);
            L.cur_frameless = frameless_ok(f);
            free(bb_hl_out_p1); bb_hl_out_p1 = NULL;
            fclose(rout);
            if (!opt_disabled("hlpin-reset")) hlpin_off = 0;
            goto deadframe_retry;
        }
        if (!bad && bpk_done == 1) {
            long pos = ftell(rout);
            bad = render_size(rout) >= bpk_pre;
            /* The pop takes HL, so a slot address the code was stepping along may have
               to be formed again: smaller, and slower in a loop. */
            if (!bad && !c_opt_code_size && !opt_disabled("byte-park-ticks"))
                bad = slot0_ticks(rout, f) > bpk_pre_t;
            fseek(rout, pos, SEEK_SET);
        }
        if (bad) {
            for (int v = 0; v < f->n_vregs; v++)
                if (bpk_home[v] && f->vreg_to_phys[v] == IR_PR_STACK)
                    f->vreg_to_phys[v] = IR_PR_SPILL;
            free(bpk_home); bpk_home = NULL;
            if (bpk_done == 1 && bpk_slots) {
                memcpy(f->vreg_spill_slot, bpk_slots, (size_t)f->n_vregs * sizeof(int));
                f->frame_size = bpk_frame;
            } else {
                ir_assign_slots(f);
            }
            bpk_done = 2;
            hd_nbad = 0;
            L.cur_frameless = frameless_ok(f);
            free(bb_hl_out_p1); bb_hl_out_p1 = NULL;
            fclose(rout);
            if (!opt_disabled("hlpin-reset")) hlpin_off = 0;
            goto deadframe_retry;
        }
        bpk_done = 2;
    }
    /* [home-demote] The render found a register home it could not realize (a
       slotless value read with its register gone). Demote those vregs to
       IR_PR_SPILL so ir_assign_slots gives them a frame slot, and render again.
       Costs the slot traffic the home was meant to save; the alternative was
       exit(1). Runs before the elisions below because it is a correctness
       fallback, not an optimisation. */
    if (hd_nbad > 0 && hd_retries < HD_MAX_RETRIES && rout != out) {
        int demoted = 0;
        for (int i = 0; i < hd_nbad; i++) {
            int v = hd_bad[i];
            /* The DE-home pickers keep their own veto list, and the re-run of
               ir_alloc would otherwise put the same value straight back. Read
               the home before the demote clears it. */
            int was_de = ir_home_assigned(f, v) == IR_PR_DE;
            if (!ir_alloc_demote_home(f, v)) continue;
            if (home_rearb_enabled()) ir_alloc_veto_add(v);
            if (was_de) ir_alloc_de_param_veto(f, v);
            demoted++;
        }
        if (demoted) {
            hd_retries++;
            hd_nbad = 0;
            /* [home-rearb] Re-ARBITRATE, don't just re-slot. Demoting alone
               leaves the register the value vacated offered to nobody, because
               the arbiter never runs again — so the next-best candidate stays
               spilled for the whole function. Vetoing the unrealizable value
               and re-running ir_alloc hands its register to whoever is next.
               Default-on; see home_rearb_enabled. */
            if (home_rearb_enabled()) {
                ir_alloc(f);
                /* ir_alloc() can tentatively re-pick a word-DE-home candidate
                   from scratch, with no memory that an earlier pick already
                   failed this exact validation — re-run the confirm/reject
                   gate or the fresh pick ships unconfirmed. See
                   confirm_word_home_pick. */
                confirm_word_home_pick(f, bb_alias);
            }
            ir_assign_slots(f);
            L.cur_frameless = frameless_ok(f);
            free(bb_hl_out_p1); bb_hl_out_p1 = NULL;
            fclose(rout);
            if (!opt_disabled("hlpin-reset")) hlpin_off = 0;   /* [hl-pin] this retry may remove what the pin tripped on */
            goto deadframe_retry;
        }
    }
    /* [dead-idx-home] */
    if (rc == 0 && rout != out && dead_idx_retry(f, rout)) {
        L.cur_frameless = frameless_ok(f);
        free(bb_hl_out_p1); bb_hl_out_p1 = NULL;
        fclose(rout);
        if (!opt_disabled("hlpin-reset")) hlpin_off = 0;
        goto deadframe_retry;
    }
    /* [dead-store] Dead byte-spill elision: the render's read/write split (rec_end) listed byte spills WRITTEN
       but never READ (ds_dead), coalescing-checked. Mark them IR_VREG_DEAD_SPILL, recompute slots (the frame
       shrinks) and re-lower: the store helper skips the store and the value rides its register to the readers.
       Composes with the dead-FRAME retry below. WIDTH 1 (rides A) needs the A-carry; WIDTH 2 (store_hl /
       store_hl_keep_hl, rides HL) needs the HL-carry. The width-2 half exists because ss_compute_dead does not
       see a CALL RESULT store, the commonest word dead-store shape (46 in the bench corpus, 15 in emu.c).
       Runs before deadframe. */
    if (!ds_retry_done && rc == 0 && ds_ndead > 0) {
        /* EXCLUDE STORE BASES (width-2 only — the pointer case). The read/write
           counts come from render #1, where a store base is cache-served and so
           shows zero slot reads; but the pointer-store RMW holds the base in a
           register across the value computation, and dropping its slot makes the
           re-lower need a reload that did not exist before — i.e. eliding can
           CREATE the reader it was told did not exist. Same exclusion the
           symbol-address remat makes, for the same reason (long_ir storecall.c:
           `*(u16 *)ralign(p,1) = v`, a store through a call-returned pointer). */
        char *st_base = calloc((size_t)(f->n_vregs > 0 ? f->n_vregs : 1), 1);
        if (st_base)
            for (int b = 0; b < f->n_bbs; b++)
                for (int j = 0; j < f->bbs[b].n_ops; j++) {
                    const Op *so = &f->bbs[b].ops[j];
                    if (so->kind == IR_ST_MEM && so->mem.kind == IR_MEM_VREG
                        && so->mem.base >= 0 && so->mem.base < f->n_vregs
                        && !ir_st_byte_keeps_hl(f, &f->bbs[b], j))
                        st_base[so->mem.base] = 1;
                }
        int marked = 0;
        for (int i = 0; i < ds_ndead; i++) {
            int v = ds_dead[i];
            if (v < 0 || v >= f->n_vregs) continue;
            int w = f->vregs[v].width;
            if (w != 1 && w != 2)
                continue;
            if (w == 2 && (!st_base || st_base[v])) continue;
            /* EXCLUDE gbz80 from the width-2 half: it has no `ex de,hl`, which
               the store_hl skip path relies on to honour the DE=value contract,
               and its word values ride different registers so the HL carry does
               not reach the readers (long_ir/string strrev_empty aborts with a
               slotless read). 8080/8085 keep it — they have `xchg`. */
            if (w == 2 && IS_GBZ80()) continue;
            if (f->vregs[v].flags & IR_VREG_DEAD_SPILL) continue;
            f->vregs[v].flags |= IR_VREG_DEAD_SPILL;
            marked++;
        }
        free(st_base);
        /* rout==out means tmpfile() failed: the first render is already in the
           output and cannot be taken back, so a retry would duplicate it. */
        if (marked && rout != out) {
            ds_retry_done = 1;
            ir_assign_slots(f);                 /* drop dead slots, recompact */
            L.cur_frameless = frameless_ok(f);
            free(bb_hl_out_p1); bb_hl_out_p1 = NULL;
            if (rout != out) fclose(rout);
            if (!opt_disabled("hlpin-reset")) hlpin_off = 0;   /* [hl-pin] this retry may remove what the pin tripped on */
            goto deadframe_retry;
        }
    }
    /* [byte-park] A byte this render stored to its slot and read back once rides
       the stack instead. */
    if (!bpk_done && rc == 0 && rout != out
        && (!fp_active(f) || !opt_disabled("byte-park-fp")) && bpk_use && bpk_wr
        && f->vreg_spill_slot && f->frame_size > 0) {
        bpk_done = 2;
        bpk_home = calloc((size_t)f->n_vregs, 1);
        bpk_slots = malloc((size_t)f->n_vregs * sizeof(int));
        if (bpk_home && bpk_slots) {
            memcpy(bpk_slots, f->vreg_spill_slot, (size_t)f->n_vregs * sizeof(int));
            bpk_frame = f->frame_size;
            if (ir_byte_park_pick(f, bpk_use, bpk_wr, bpk_home, fp_active(f))) {
                bpk_done = 1;
                bpk_pre = render_size(rout);
                bpk_pre_t = slot0_ticks(rout, f);
                ir_assign_slots(f);
                L.cur_frameless = frameless_ok(f);
                free(bb_hl_out_p1); bb_hl_out_p1 = NULL;
                fclose(rout);
                if (!opt_disabled("hlpin-reset")) hlpin_off = 0;
                goto deadframe_retry;
            }
        }
        free(bpk_home); bpk_home = NULL;
    }
    /* Dead-frame elision: the render just proved (rec_end) that every spill slot is dead. Re-lower once with
       frame_size=0 so the spill vregs shed their slots and the frame_size==0 IX-elision makes it frameless.
       Safe by construction (a dead slot is never addressed); the scratch render is discarded. Not with an
       auto-pushed param: the prologue `push` stores it, so the frame looks dead, but the re-render still
       pushes it while the epilogue with frame_size=0 reclaims nothing, and `ret` pops the argument. */
    int df_autopush = 0;
    for (int v = 0; v < f->n_vregs; v++)
        if (f->vregs[v].flags & IR_VREG_AUTOPUSH) df_autopush = 1;
    /* __z88dk_fastcall(1) arguments pushed at entry but never read from their
       slots: with the slots marked unused the entry leaves them in the
       registers they arrived in and pushes nothing, so the frame can go. */
    if (!df_retry_done && rc == 0 && df_autopush && L.fc1_fast
        && L.frame_fully_dead && rout != out && !opt_disabled("fastcall1-noslot")) {
        int okk = 1, r[2] = { ir_fastcall_de_arg_vreg(f), ir_fastcall_arg_vreg(f) };
        for (int v = 0; v < f->n_vregs; v++)
            if ((f->vregs[v].flags & IR_VREG_AUTOPUSH)
                && (!ir_is_reg_arg(f, v) || f->vregs[v].width != 2))
                okk = 0;
        if (okk) {
            uint16_t sv[2] = { f->vregs[r[0]].flags, f->vregs[r[1]].flags };
            for (int i = 0; i < 2; i++)
                if (f->vregs[r[i]].flags & IR_VREG_AUTOPUSH)
                    f->vregs[r[i]].flags |= IR_VREG_SLOT_UNUSED;
            fc1_decide(f);
            if (!L.fc1_fast) {
                f->vregs[r[0]].flags = sv[0]; f->vregs[r[1]].flags = sv[1];
                fc1_decide(f);
            } else {
                df_autopush = 0;
                for (int v = 0; v < f->n_vregs; v++)
                    if (f->vregs[v].flags & IR_VREG_AUTOPUSH) df_autopush = 1;
            }
        }
    }
    if (!df_retry_done && rc == 0 && !df_autopush
        && L.frame_fully_dead && f->frame_size > 0 && rout != out) {
        df_retry_done = 1;
        /* Clear every slot. A vreg with a RANGED register home also owns a frame slot (where it lives outside its
           range) yet its vreg_to_phys is the REGISTER, not PR_SPILL, so a sweep restricted to PR_SPILL left it
           holding an offset into a frame that no longer exists. Offset 0 then reads as a valid slot at sp+0,
           which in a frameless function is the RETURN ADDRESS (SMSlib menu loop: every iteration overwrote it
           with the joypad word). frame_fully_dead proves no slot is read, so dropping them all is safe. */
        for (int v = 0; v < f->n_vregs; v++)
            if (f->vreg_spill_slot && f->vreg_spill_slot[v] >= 0)
                f->vreg_spill_slot[v] = -1;
        f->frame_size = 0;
        L.cur_frameless = frameless_ok(f);
        free(bb_hl_out_p1); bb_hl_out_p1 = NULL;
        if (rout != out) fclose(rout);
        if (!opt_disabled("hlpin-reset")) hlpin_off = 0;   /* [hl-pin] this retry may remove what the pin tripped on */
        goto deadframe_retry;
    }
    /* [dead-slot-drop] A partly dead frame: the render proved some values never
       touch their slot. Give them none, recompact the frame and render again.
       The new layout can change what the render does, so that render is
       checked: if it reached a dropped slot after all, the slots come back and
       the function is rendered once more as it was. */
    /* A dropped four-byte slot re-packs the frame, which can move a word spill
       off the cheap top-of-stack slot. Keep the drop only if the render did not
       grow; otherwise take the same way back as a dropped slot being reached. */
    if (dsd_retry == 1 && rc == 0 && rout != out && !dsd_viol && dsd_wide_drop
        && !opt_disabled("dead-slot-guard")) {
        long pos = ftell(rout);
        long after = render_size(rout);
        fseek(rout, pos, SEEK_SET);
        if (after > dsd_pre)
            dsd_viol = 1;
    }
    if (dsd_retry == 1 && rc == 0 && rout != out && dsd_viol) {
        /* A rolled-back set that held a four-byte value must not take the
           narrow drops down with it: they stand on their own proof. */
        int again = dsd_wide_drop && !dsd_narrow_only;
        dsd_retry = again ? 0 : 2;
        if (again) dsd_narrow_only = 1;
        dsd_viol = 0;
        for (int v = 0; v < dsd_drop_nv && v < f->n_vregs; v++)
            if (dsd_drop[v]) f->vregs[v].flags &= ~IR_VREG_SLOT_UNUSED;
        free(dsd_drop); dsd_drop = NULL; dsd_drop_nv = 0;
        if (dsd_slot_save && f->vreg_spill_slot) {
            memcpy(f->vreg_spill_slot, dsd_slot_save,
                   (size_t)f->n_vregs * sizeof(int));
            f->frame_size = dsd_frame_save;
        } else {
            ir_assign_slots(f);
        }
        L.cur_frameless = frameless_ok(f);
        free(bb_hl_out_p1); bb_hl_out_p1 = NULL;
        fclose(rout);
        if (!opt_disabled("hlpin-reset")) hlpin_off = 0;   /* [hl-pin] this retry may remove what the pin tripped on */
        goto deadframe_retry;
    }
    if (!dsd_retry && rc == 0 && rout != out && dsd_ncand > 0
        && !opt_disabled("dead-slot-drop")) {
        dsd_retry = 1;
        dsd_wide_drop = dsd_wide;
        free(dsd_slot_save); dsd_slot_save = NULL;
        if (f->vreg_spill_slot) {
            dsd_slot_save = malloc((size_t)f->n_vregs * sizeof(int));
            if (dsd_slot_save)
                memcpy(dsd_slot_save, f->vreg_spill_slot,
                       (size_t)f->n_vregs * sizeof(int));
            dsd_frame_save = f->frame_size;
        }
        free(dsd_drop);
        dsd_drop = calloc((size_t)f->n_vregs, 1);
        dsd_drop_nv = dsd_drop ? f->n_vregs : 0;
        for (int i = 0; dsd_drop && i < dsd_ncand; i++) {
            dsd_drop[dsd_cand[i]] = 1;
            f->vregs[dsd_cand[i]].flags |= IR_VREG_SLOT_UNUSED;
        }
        if (dsd_drop) {
            dsd_pre = render_size(rout);
            ir_assign_slots(f);
            L.cur_frameless = frameless_ok(f);
            free(bb_hl_out_p1); bb_hl_out_p1 = NULL;
            fclose(rout);
            if (!opt_disabled("hlpin-reset")) hlpin_off = 0;   /* [hl-pin] this retry may remove what the pin tripped on */
            goto deadframe_retry;
        }
    }
    if (dsd_retry == 1 && rc == 0 && rout != out) {
        long pos = ftell(rout);
        rearb_bias += dsd_pre - render_size(rout);
        fseek(rout, pos, SEEK_SET);
    }
    free(dsd_drop); dsd_drop = NULL; dsd_drop_nv = 0;
    free(bpk_home); bpk_home = NULL;
    free(bpk_slots);
    free(ss_keep);
    /* [IR_IX_VERIFY] sp-mode INDEX-preservation completeness check (debug-gated):
       if the render touched IX/IY but frame_has_saved_ix/iy decided NOT to save
       it, the caller's callee-saved index reg is clobbered — a hole in the save
       predicate. Scans the rendered body (tmpfile only). 1 = warn, 2 = abort.
       Prove-completeness harness for the IX-callee-saved arc + the #13 flip's
       idx3=IY / idxhalf saves: run across the corpus; expect zero hits.
       Covers BOTH index registers — the IY analog underpins guard #1
       (frame_has_saved_iy) of the frameless-via-sp flip. */
    if (rc == 0 && elide_labels && rout != out && c_framepointer_is_ix != 1) {
        const char *v = getenv("IR_IX_VERIFY");
        int chk_ix = (v && v[0]) ? !frame_has_saved_ix(f) : 0;
        int chk_iy = (v && v[0]) ? !frame_has_saved_iy(f) : 0;
        if (chk_ix || chk_iy) {
            rewind(rout);
            char ln[1024]; int tix = 0, tiy = 0;
            while (fgets(ln, sizeof ln, rout)) {
                if (chk_ix && !tix
                    && (strstr(ln, "\tix") || strstr(ln, ",ix") || strstr(ln, "(ix")))
                    tix = 1;
                if (chk_iy && !tiy
                    && (strstr(ln, "\tiy") || strstr(ln, ",iy") || strstr(ln, "(iy")))
                    tiy = 1;
                if ((!chk_ix || tix) && (!chk_iy || tiy)) break;
            }
            if (tix)
                fprintf(stderr, "IR_IX_VERIFY: %s touches IX in sp mode with NO "
                        "save (frame_has_saved_ix missed it)\n",
                        f->fn ? ir_sym_name(f->fn) : "?");
            if (tiy)
                fprintf(stderr, "IR_IX_VERIFY: %s touches IY in sp mode with NO "
                        "save (frame_has_saved_iy missed it)\n",
                        f->fn ? ir_sym_name(f->fn) : "?");
            if ((tix || tiy) && v[0] == '2') abort();
        }
    }
    if (rout != out) {
        if (elide_labels && rc == 0)
            emit_dropping_dead_bb_labels(out, rout, max_bb, f);
        else { rewind(rout); char buf[1024];   /* verbatim: no elision, or error */
               while (fgets(buf, sizeof buf, rout)) fputs(buf, out); }
        fclose(rout);
    }
    free(bb_hl_out_p1);

    free(bb_alias);
    free(bb_hl_out);
    free(L.bb_hlm_sym); L.bb_hlm_sym = NULL;
    free(L.bb_hlm_off); L.bb_hlm_off = NULL;
    free(L.bb_sw_target); L.bb_sw_target = NULL;
    free(bb_pending_out);
    free(L.bb_byte_out); L.bb_byte_out = NULL;
    free(L.bb_a_out); L.bb_a_out = NULL;
    free(L.vreg_wc); L.vreg_wc = NULL;
    free(L.bb_byte_out_dirty); L.bb_byte_out_dirty = NULL;
    free(retry_src_snap); retry_src_snap = NULL; retry_src_n = 0;
    free(g_hc.remat_def); g_hc.remat_def = NULL;
    hlpin_clear(); L.hlpin_watch = 0;
    free(g_hc.byte_remat); g_hc.byte_remat = NULL;
    free(g_hc.long_mem); g_hc.long_mem = NULL;
    free(g_hc.wide_mem); g_hc.wide_mem = NULL;
    ir_alloc_veto_reset();      /* the vetoes belong to this function's retries */
    ir_alloc_de_veto_state_reset();
    free(g_hc.word_mem); g_hc.word_mem = NULL;
    free(g_hc.long_zx); g_hc.long_zx = NULL;
    free(g_hc.long_zx_keep); g_hc.long_zx_keep = NULL;
    free(g_hc.long_rmw_ld); g_hc.long_rmw_ld = NULL;
    free(g_hc.long_rmw_st); g_hc.long_rmw_st = NULL;
    free(bb_lowered);
    free(bb_pred_cnt);
    for (int i = 0; i < f->n_bbs; i++) free(bb_preds[i]);
    free(bb_preds);
    ir_free_liveness(f);
    if (spill_stats_on > 0)
        fprintf(stderr, "SPILL %-24s ix=%-5d sp=%-5d\n",
                f->fn ? ir_sym_name(f->fn) : "?", L.spill_ix, L.spill_sp);
    dead_idx_mask = 0; dead_idx_off = 0;
    return rc;
}

/* Z80-encoding byte estimate of one rendered line, for comparing two renders
   of the same function. Not a bound in either direction. */
static int rearb_line_bytes(const char *l)
{
    const char *s = l;
    while (*s == '\t' || *s == ' ') s++;
    if (s == l || !*s || *s == '\n' || *s == ';') return 0;
    char m[12]; size_t k = 0;
    while (s[k] && s[k] != '\t' && s[k] != ' ' && s[k] != '\n' && k + 1 < sizeof m) {
        m[k] = s[k]; k++;
    }
    m[k] = 0;
    const char *a = s + k;
    while (*a == '\t' || *a == ' ') a++;
    char arg[64]; k = 0;
    while (a[k] && a[k] != '\n' && a[k] != ';' && k + 1 < sizeof arg) { arg[k] = a[k]; k++; }
    while (k > 0 && (arg[k - 1] == ' ' || arg[k - 1] == '\t')) k--;
    arg[k] = 0;
    int idx = strstr(arg, "ix") || strstr(arg, "iy");
    int ixd = strstr(arg, "(ix") || strstr(arg, "(iy");
    int mem = strchr(arg, '(') != NULL;
    const char *c = strchr(arg, ',');
    #define IS(x) (!strcmp(m, x))
    #define PAIR(p) (!strncmp(p, "hl", 2) || !strncmp(p, "de", 2) \
                     || !strncmp(p, "bc", 2) || !strncmp(p, "sp", 2))
    if (!strncmp(m, "EXTERN", 6) || !strncmp(m, "GLOBAL", 6)
        || !strncmp(m, "C_LINE", 6) || !strncmp(m, "SECTION", 7)
        || !strncmp(m, "PUBLIC", 6) || !strcmp(m, "defc"))
        return 0;
    if (IS("ld")) {
        if (!c) return 3;
        const char *src = c + 1;
        int dpair = PAIR(arg) || !strncmp(arg, "ix", 2) || !strncmp(arg, "iy", 2);
        int spair = PAIR(src);
        if (ixd) {
            if (!(dpair || spair)) return 3;
            /* native word index loads/stores */
            if (IS_EZ80()) return 3;
            if ((IS_RABBIT() || IS_KC160())
                && (!strncmp(arg, "hl", 2) || !strncmp(src, "hl", 2))) return 3;
            return 6;
        }
        if (dpair && spair) return !strncmp(arg, "sp", 2) ? 1 + idx : 2;
        if (dpair && *src == '(') return !strncmp(arg, "hl", 2) ? 3 : 4;
        if (*arg == '(' && spair) {
            if (!strcmp(arg, "(hl)") || !strcmp(arg, "(de)") || !strcmp(arg, "(bc)"))
                return 2;
            return !strncmp(src, "hl", 2) ? 3 : 4;
        }
        if (dpair) return 3 + idx;
        if (strstr(arg, "(hl+)") || strstr(arg, "(hl-)")) return IS_GBZ80() ? 1 : 2;
        if (!strcmp(arg, "(hl)") || !strcmp(src, "(hl)") || !strcmp(src, "(bc)")
            || !strcmp(src, "(de)") || !strcmp(arg, "(bc)") || !strcmp(arg, "(de)"))
            return (*src >= '0' && *src <= '9') || *src == '-' ? 2 : 1;
        if (mem) return 3;
        if (src[0] && !src[1] && strchr("abcdehl", src[0])) return 1;
        return 2;
    }
    if (IS("push") || IS("pop")) return idx ? 2 : 1;
    if (IS("inc") || IS("dec")) return ixd ? 3 : idx ? 2 : 1;
    if (IS("add") || IS("adc") || IS("sbc") || IS("sub") || IS("and") || IS("or")
        || IS("xor") || IS("cp")) {
        if (PAIR(arg) || !strncmp(arg, "ix", 2) || !strncmp(arg, "iy", 2)) {
            const char *o = c ? c + 1 : "";
            if (!PAIR(o) && strncmp(o, "ix", 2) && strncmp(o, "iy", 2)) return 6;
            return (IS("add") && !idx) ? 1 : 2;
        }
        const char *o = c ? c + 1 : arg;
        if (ixd) return 3;
        if (!strcmp(o, "(hl)")) return 1;
        if (o[0] && !o[1] && strchr("abcdehl", o[0])) return 1;
        return 2;
    }
    if (IS("jp")) return !strcmp(arg, "(hl)") ? 1 : 3;
    if (IS("jr") || IS("djnz")) return IS_808x() ? 3 : 2;
    if (IS("call")) return 3;
    if (IS("ex")) return idx ? 2 : 1;
    if (IS("bit") || IS("set") || IS("res") || IS("rl") || IS("rr") || IS("rlc")
        || IS("rrc") || IS("sla") || IS("sra") || IS("srl") || IS("swap"))
        return ixd ? 4 : 2;
    if (IS("neg") || IS("ldir") || IS("lddr") || IS("ldi") || IS("ldd")) return 2;
    if (IS("lea") || IS("pea")) return 3;
    #undef IS
    #undef PAIR
    return 1;
}

static long render_size(FILE *fp)
{
    char ln[1024], prev[1024] = ""; long n = 0;
    rewind(fp);
    while (fgets(ln, sizeof ln, fp)) {
        /* `ld hl,N; add hl,sp` has a shorter native form on these CPUs
           (`ld hl,sp+N`, LDSI, `(sp+n)` addressing): charge the pair 2. */
        if (!strcmp(ln, "\tadd\thl,sp\n") && !strncmp(prev, "\tld\thl,", 7)
            && (prev[7] == '-' || (prev[7] >= '0' && prev[7] <= '9'))
            && (IS_GBZ80() || IS_8085() || IS_RABBIT() || IS_KC160())) {
            n -= 2;
            strcpy(prev, ln);
            continue;
        }
        n += rearb_line_bytes(ln);
        if (strncmp(ln, "\tC_LINE", 7)) strcpy(prev, ln);
    }
    return n;
}

/* Lower f with DE re-arbitration's render a size estimate, f's own render
   (rc, into buf) already done. The estimate leaves out the size-for-speed
   frame forms (sff_off): they apply to whichever render is picked and must
   not pick it. */
static long rearb_render(Func *g, int veto, FILE **fp, int *rc)
{
    *fp = tmpfile();
    if (!*fp) { *rc = -1; return 0; }
    sff_off = 1;
    if (veto) ir_alloc_de_veto(1);
    warning_mute_push();
    *rc = ir_lower_func_body(*fp, g);
    warning_mute_pop();
    if (veto) ir_alloc_de_veto(0);
    sff_off = 0;
    return render_size(*fp) + rearb_bias;
}

static long slot0_ticks(FILE *render, const Func *f)
{
    /* Score the text as it will be emitted: the caller folds every render with ir_lower_fold_mulchain_de. */
    FILE *fo = tmpfile();
    if (!fo) return render_ticks(render, f);
    rewind(render);
    ir_lower_fold_mulchain_de(fo, render);
    long t = render_ticks(fo, f);
    fclose(fo);
    return t;
}

/* Estimates for the seeded and the unseeded render, with a loop of unknown bound counted as long
   (a list walk or a scan runs far past the default) and with the cost of each callee at its call. */
static void slot0_estimate(FILE *seeded, FILE *unseeded, const Func *f, long *ts, long *tu)
{
    long sv_t = rt_unknown_trips, sv_c = rt_wcap; int sv_k = rt_callees;
    rt_unknown_trips = 256; rt_wcap = 1L << 24; rt_callees = 1;
    *ts = slot0_ticks(seeded, f);
    *tu = slot0_ticks(unseeded, f);
    rt_unknown_trips = sv_t; rt_wcap = sv_c; rt_callees = sv_k;
}

/* What one call of this function costs, for the 808x render estimates of its
   callers (callee_cost_of). */
static void record_callee_cost(FILE *src, Func *f)
{
    if (!IS_808x() || !f->fn || opt_disabled("slot0-808x")) return;
    long sv_t = rt_unknown_trips, sv_c = rt_wcap; int sv_k = rt_callees;
    rt_unknown_trips = 256; rt_wcap = 1L << 24; rt_callees = 1;
    callee_cost_put(ir_sym_name(f->fn), slot0_ticks(src, f));
    rt_unknown_trips = sv_t; rt_wcap = sv_c; rt_callees = sv_k;
}

/* [de-rearb] A rejected word DE-home pick is reverted to the plan the allocator snapshotted when it
   made the pick, but every pack placed after that point saw the pick's register picture, so the
   revert can leave the function worse than if the pick had never been proposed. Lower a pristine
   clone again with the DE class vetoed (the plan the allocator makes without the proposal) and emit
   it when it is clearly smaller.
   [cse-alias-pick] CSE by alias shares values the allocator may then have to keep alive across more
   code. When it fired in this function, lower a pristine clone again without it and keep the alias
   render only when it is clearly smaller (the estimate misses what copt does afterwards). */
static int lower_pipeline(FILE *out, Func *f, int veto, long *size_out)
{
    Func *c = ir_clone_func(f);
    FILE *buf = c ? tmpfile() : NULL;
    if (!buf) {
        if (c) ir_free_cloned_func(c);
        ir_cse_alias_veto = veto;
        int rcd = ir_lower_func_body(out, f);
        ir_cse_alias_veto = 0;
        if (size_out) *size_out = -1;
        return rcd;
    }
    ir_cse_alias_veto = veto;
    whome_rejected = 0;
    sff_used = 0;
    ir_cse_alias_fired = 0;
    ir_slot0_fired = 0;
    ir_lftr_fired = 0;
    ir_bb_order_fired = 0;
    ir_bb_order_veto = 0;
    int rc = ir_lower_func_body(buf, f);
    long so = render_size(buf) + rearb_bias;
    FILE *src = buf;
    Func *fin = NULL;
    int alias_off = 0;
    /* [bb-order-pick] The blocks were renumbered so each follows its forward
       predecessors (ir_opt_bb_order). That lets the lowerer carry HL/BC/DE into
       those blocks, but it also moves which variable gets slot offset 0. Render the original order too and keep the new one only when
       the tick estimate says it is at least 5% faster (the estimate was wrong in
       sign for a 1.4% gap: lexbench's lex() on the z80). The veto stays on for the
       renders below when the original order is kept. `--opt-disable=bb-order-pick`
       keeps the new order unconditionally. */
    FILE *bobuf = NULL;
    Func *bofin = NULL;
    if (rc == 0 && ir_bb_order_fired && !opt_disabled("bb-order-pick")) {
        Func *cb = ir_clone_func(c);
        FILE *bb2 = cb ? tmpfile() : NULL;
        if (bb2) {
            int sv_wr = whome_rejected, sv_sff = sff_used;
            int sv_ix = ds_ixaccess, sv_fr = ds_last_framed;
            int sv_cse = ir_cse_alias_fired, sv_s0 = ir_slot0_fired;
            long sv_bias = rearb_bias;
            ir_bb_order_veto = 1;
            warning_mute_push();
            int rcb = ir_lower_func_body(bb2, cb);
            warning_mute_pop();
            long tn = slot0_ticks(buf, f);
            long to = rcb == 0 ? slot0_ticks(bb2, cb) : 0;
            int keep_old = rcb == 0 && tn > 0 && to > 0 && tn * 100 > to * 95;
            if (keep_old) {
                src = bb2; bobuf = bb2; bofin = cb; so = render_size(bb2) + rearb_bias;
                f->frame_size = cb->frame_size;
                /* The later estimates read f's loop trip counts by block id. */
                if (cb->n_bbs == f->n_bbs)
                    for (int k = 0; k < f->n_bbs; k++) f->bbs[k].trips = cb->bbs[k].trips;
                if (cb->n_vregs == f->n_vregs && cb->vreg_spill_slot && f->vreg_spill_slot)
                    memcpy(f->vreg_spill_slot, cb->vreg_spill_slot,
                           (size_t)f->n_vregs * sizeof(int));
            } else {
                ir_bb_order_veto = 0;
                fclose(bb2);
                ir_free_cloned_func(cb);
                whome_rejected = sv_wr; sff_used = sv_sff; rearb_bias = sv_bias;
                ds_ixaccess = sv_ix; ds_last_framed = sv_fr;
                ir_cse_alias_fired = sv_cse; ir_slot0_fired = sv_s0;
            }
        } else if (cb) {
            ir_free_cloned_func(cb);
        }
    }
    /* [slot0-pick] The hottest word at offset 0 is chosen from access counts,
       which do not say what each access costs, so it can lose to the layout it
       replaced. When it fired, render a pristine clone without it and keep that
       one only when it is smaller (by a margin, unless --opt-code-size is on).
       The DE re-arbitration below then works from
       the kept render, with the veto still in force for the renders it makes.
       `--opt-disable=slot0-pick` keeps the seeded render unconditionally. */
    FILE *s0buf = NULL;
    Func *s0fin = NULL;
    if (rc == 0 && ir_slot0_fired && !alias_off && !opt_disabled("slot0-pick")) {
        Func *cs = ir_clone_func(c);
        FILE *bs = cs ? tmpfile() : NULL;
        if (bs) {
            /* Each body render overwrites the per-function statistics the DE
               re-arbitration reads afterwards: keep the first render's unless
               this one is the one kept. */
            int sv_wr = whome_rejected, sv_sff = sff_used;
            int sv_ix = ds_ixaccess, sv_fr = ds_last_framed;
            long sv_bias = rearb_bias;
            ir_slot0_veto = 1;
            warning_mute_push();
            int rcs = ir_lower_func_body(bs, cs);
            warning_mute_pop();
            long sv = render_size(bs) + rearb_bias;
            /* Without --opt-code-size a few bytes do not outweigh the speed the
               seeded layout buys, so the unseeded render must save more than a
               small margin; with it, any saving wins. */
            long s0m = c_opt_code_size ? 0 : 6;
            int unseed = rcs == 0 && sv + s0m < so;
            if (rcs == 0 && IS_808x() && !c_opt_code_size && !opt_disabled("slot0-808x")) {
                /* No IX frame here, so the size rule above never judges the seed, and it
                   can lose a loop to first-fit. Drop it when the unseeded render is much faster by
                   estimate; a few percent is within what the estimate gets wrong. */
                long ts, tu;
                slot0_estimate(src, bs, f, &ts, &tu);
                unseed = ts > 0 && tu * 100 <= ts * 92;
            }
            if (unseed) {
                src = bs; s0buf = bs; s0fin = cs; so = sv;     /* veto stays on */
                f->frame_size = cs->frame_size;
                if (cs->n_vregs == f->n_vregs && cs->vreg_spill_slot && f->vreg_spill_slot)
                    memcpy(f->vreg_spill_slot, cs->vreg_spill_slot,
                           (size_t)f->n_vregs * sizeof(int));
            } else {
                ir_slot0_veto = 0;
                fclose(bs);
                ir_free_cloned_func(cs);
                whome_rejected = sv_wr; sff_used = sv_sff; rearb_bias = sv_bias;
                ds_ixaccess = sv_ix; ds_last_framed = sv_fr;
            }
        } else if (cs) {
            ir_free_cloned_func(cs);
        }
    }
    if (rc == 0 && whome_rejected && !alias_off && !opt_disabled("de-rearb")) {
        /* With the frame forms on, compare like with like: both again
           without them. A pristine clone stands in for f. */
        Func *p = sff_used ? ir_clone_func(c) : NULL;
        Func *c3 = ir_clone_func(c);
        FILE *bp = NULL, *b2 = NULL;
        int rcp = 0, rc2 = -1;
        if (p) {
            so = rearb_render(p, 0, &bp, &rcp);
            if (rcp) so = -1;
        }
        long sn = rearb_render(c, 1, &b2, &rc2);
        int take = rc2 == 0 && so >= 0 && sn + so / 33 < so;
        /* The size rule alone throws away a render that is far faster for a few bytes.
           Take the vetoed render too when its estimate is much lower and it is not much
           larger; a few percent of estimate is within what the static sum gets wrong. */
        if (!take && rc2 == 0 && so >= 0 && !c_opt_code_size && !opt_disabled("rearb-ticks")
            && sn <= so + so / 20) {
            long t1 = slot0_ticks(bp ? bp : src, f), t2 = slot0_ticks(b2, f);
            take = t1 > 0 && t2 * 100 <= t1 * (opt_disabled("rearb-margin") ? 92 : 100);
        }
        /* ...and the mirror: a vetoed render taken for its size can be much
           slower (a walking pointer losing its register home). Refuse it when
           the estimate says so, unless size is what was asked for. */
        if (take && rc2 == 0 && !c_opt_code_size && !opt_disabled("rearb-ticks-guard")) {
            long t1 = slot0_ticks(bp ? bp : src, f), t2 = slot0_ticks(b2, f);
            if (t1 > 0 && t2 * 100 > t1 * 101) take = 0;
        }
        if (take) {
            /* The veto render wins: render it for real, frame forms on. */
            FILE *b3 = NULL; int rc3 = -1;
            if (c3 && (b3 = tmpfile())) {
                ir_alloc_de_veto(1);
                warning_mute_push();
                rc3 = ir_lower_func_body(b3, c3);
                warning_mute_pop();
                ir_alloc_de_veto(0);
            }
            if (rc3 == 0) { src = b3; fin = c3; }
            else { if (b3) fclose(b3); src = b2; b2 = NULL; fin = c; }
            /* -debug reads the frame layout off f after lowering. */
            f->frame_size = fin->frame_size;
            if (fin->n_vregs == f->n_vregs && fin->vreg_spill_slot && f->vreg_spill_slot)
                memcpy(f->vreg_spill_slot, fin->vreg_spill_slot,
                       (size_t)f->n_vregs * sizeof(int));
        }
        if (bp) fclose(bp);
        if (b2) fclose(b2);
        if (p) ir_free_cloned_func(p);
        if (c3) ir_free_cloned_func(c3);
    }
    whome_rejected = 0;
    if (size_out) *size_out = rc == 0 ? render_size(src) + rearb_bias : -1;
    rewind(src);
    char ch[4096]; size_t n;
    while ((n = fread(ch, 1, sizeof ch, src)) > 0) fwrite(ch, 1, n, out);
    ir_slot0_veto = 0;
    ir_bb_order_veto = 0;
    ir_cse_alias_veto = 0;
    if (src != buf) fclose(src);
    if (s0buf && s0buf != src) fclose(s0buf);
    fclose(buf);
    if (s0fin) ir_free_cloned_func(s0fin);
    if (bobuf && bobuf != src) fclose(bobuf);
    if (bofin) ir_free_cloned_func(bofin);
    if (alias_off && fin) ir_free_cloned_func(fin);
    ir_free_cloned_func(c);
    return rc;
}

/* [cse-alias-pick] CSE by alias shares values the allocator may then have to keep alive across
   more code. When it fired in this function, run the whole pipeline (bb-order, slot0, DE
   re-arbitration) a second time from a pristine clone with it vetoed, and keep the alias result
   only when it is clearly smaller. Both candidates have been through the same stages: judging the
   alias render before DE re-arbitration threw away renders that the stage would have made the
   smaller (vm_run's pc*2 moves into IY). */
/* Does any instruction of the render name `reg`? */
static int render_uses(FILE *fp, const char *reg)
{
    char ln[1024];
    int used = 0;
    rewind(fp);
    while (!used && fgets(ln, sizeof ln, fp)) {
        if (ln[0] != '\t') continue;
        ln[strcspn(ln, ";")] = 0;
        const char *ops = strchr(ln + 1, '\t');
        used = ops && strstr(ops, reg) != NULL;
    }
    return used;
}

int ir_lower_func(FILE *out, Func *f)
{
    if (!f || f->is_naked
        || (opt_disabled("de-rearb") && opt_disabled("cse-alias-pick")
            && opt_disabled("lftr-pick")))
        return ir_lower_func_body(out, f);
    if (opt_disabled("cse-alias-pick") && opt_disabled("lftr-pick")) {
        FILE *b0 = tmpfile();
        long z;
        if (!b0) return ir_lower_func_body(out, f);
        int rc0 = lower_pipeline(b0, f, 0, &z);
        if (rc0 == 0) record_callee_cost(b0, f);
        rewind(b0);
        char ch[4096]; size_t n;
        while ((n = fread(ch, 1, sizeof ch, b0)) > 0) fwrite(ch, 1, n, out);
        fclose(b0);
        return rc0;
    }
    Func *pb = ir_clone_func(f);
    FILE *ba = tmpfile();
    long sa = -1, sb = -1;
    if (!pb || !ba) {
        if (pb) ir_free_cloned_func(pb);
        if (ba) fclose(ba);
        return ir_lower_func_body(out, f);
    }
    Func *pl = ir_clone_func(pb);
    int rc = lower_pipeline(ba, f, 0, &sa);
    FILE *chosen = ba;
    /* [lftr-pick] An end pointer makes a cheap loop test only if it gets a
       register; in a frame slot, counting down can beat it. When one was built,
       lower a clone without it and keep that when the estimate says so. */
    int lftr_fired = ir_lftr_fired;
    if (rc == 0 && lftr_fired && pl && !opt_disabled("lftr-pick")) {
        int sv_ix = ds_ixaccess, sv_fr = ds_last_framed, sv_cse = ir_cse_alias_fired;
        FILE *bl = tmpfile();
        long z = -1;
        ir_lftr_veto = 1;
        warning_mute_push();
        int rcl = bl ? lower_pipeline(bl, pl, 0, &z) : -1;
        warning_mute_pop();
        ir_lftr_veto = 0;
        long with = rcl == 0 ? slot0_ticks(ba, f) : 0;
        long without = rcl == 0 ? slot0_ticks(bl, pl) : 0;
        /* A render that gives up IY must win by a margin: the estimate does not
           know how often a loop or a case runs, so a near tie does not pay for
           the reloads. */
        int pct = rcl == 0 && render_uses(ba, "iy") && !render_uses(bl, "iy") ? 97 : 100;
        if (rcl == 0 && without > 0 && without * 100 < with * pct) {
            chosen = bl;
            f->frame_size = pl->frame_size;
            if (pl->n_vregs == f->n_vregs && pl->vreg_spill_slot && f->vreg_spill_slot)
                memcpy(f->vreg_spill_slot, pl->vreg_spill_slot,
                       (size_t)f->n_vregs * sizeof(int));
        } else {
            ds_ixaccess = sv_ix; ds_last_framed = sv_fr; ir_cse_alias_fired = sv_cse;
            if (bl) fclose(bl);
        }
    }
    if (pl) ir_free_cloned_func(pl);
    if (rc == 0 && chosen == ba && ir_cse_alias_fired && !opt_disabled("cse-alias-pick")) {
        int sv_ix = ds_ixaccess, sv_fr = ds_last_framed;
        FILE *bp = tmpfile();
        warning_mute_push();
        int rcp = bp ? lower_pipeline(bp, pb, 1, &sb) : -1;
        warning_mute_pop();
        if (rcp == 0 && sb >= 0 && sb <= sa + 2 + sa / 100) {
            chosen = bp;
            f->frame_size = pb->frame_size;
            if (pb->n_vregs == f->n_vregs && pb->vreg_spill_slot && f->vreg_spill_slot)
                memcpy(f->vreg_spill_slot, pb->vreg_spill_slot,
                       (size_t)f->n_vregs * sizeof(int));
        } else {
            ds_ixaccess = sv_ix; ds_last_framed = sv_fr;
            if (bp) fclose(bp);
        }
    }
    ir_free_cloned_func(pb);
    if (rc == 0) record_callee_cost(chosen, f);
    rewind(chosen);
    char ch[4096]; size_t n;
    while ((n = fread(ch, 1, sizeof ch, chosen)) > 0) fwrite(ch, 1, n, out);
    if (chosen != ba) fclose(chosen);
    fclose(ba);
    return rc;
}

/* [#13 costed flip] The flip is byte-beneficial when the saved IX apparatus
   exceeds the sp-vs-ix data-access cost. The zero-cost case is ds_ixaccess==0
   (always flip). The costed budget widens to framed fns with a FEW (ix±d)
   accesses: flip iff 2*N < K (the IR_FLIPCOST model, ~2B/access sp-vs-ix on z80).
   DEFAULT K=6 -> 2*N<6 -> N<=2: the near-clean knee measured across the corpus;
   higher K widens the win but adds byte-growth outliers.
   IR_SPCOST=K overrides (calibration / a per-CPU gate could set it per target). */
static int flip_cost_budget(void)
{
    static int k = -2;
    if (k == -2) { const char *e = getenv("IR_SPCOST"); k = (e && e[0]) ? atoi(e) : 6; }
    return k;
}

/* Real benchmarks cost under 10 bytes for each 1 %, or (md5's Transform) 570. */
#define SPFLIP_BYTES_PER_PCT 64

/* Bytes by which render_size overstates `ld (hl),r` (3 for 1) and `ld (hl),n` (3 for 2).
   An SP form is full of them and an IX form has few, so the flip's growth limit takes them
   off. render_size itself stays: other picks are tuned on it (ADR 0189). */
static long hl_store_overcount(FILE *fp)
{
    char ln[1024]; long n = 0;
    rewind(fp);
    while (fgets(ln, sizeof ln, fp))
        if (!strncmp(ln, "\tld\t(hl),", 9))
            n += (strchr("abcdehl", ln[9]) && (ln[10] == '\n' || ln[10] == '\t')) ? 2 : 1;
    return n;
}

int ir_lower_func_flip(FILE *out, Func *f)
{
    extern int c_framepointer_is_ix;
    /* -debug keeps the IX frame: a flipped function would fall back to
       l_debug_push_frame, and once __debug_framepointer is linked the debugger
       resolves every frame through it. */
    if (opt_disabled("sp-flip") || c_framepointer_is_ix != 1 || !f || c_debug_adb_defc)
        return ir_lower_func(out, f);
    const char *nm = f->fn ? ir_sym_name(f->fn) : "";
    int excluded = (strcmp(nm, "main") == 0 && !c_opt_code_size);
    if (excluded) return ir_lower_func(out, f);
    Func *spc = ir_clone_func(f);
    FILE *fpbuf = tmpfile();
    if (!spc || !fpbuf) {
        if (spc) ir_free_cloned_func(spc);
        if (fpbuf) fclose(fpbuf);
        return ir_lower_func(out, f);
    }
    /* [apf-ticks] A fastcall function whose frame is only its pushed
       arguments drops IX (autopush_frameless), which is smaller but leaves
       every access sp-relative, slow for anything but the top of the stack.
       Unless size is asked for, render it with the IX frame too and keep that
       when it is clearly faster by estimate (the sp-flip's rule, reversed). */
    int apf_try = !c_opt_code_size && !opt_disabled("apf-ticks")
                  && (c_cpu == CPU_Z80 || IS_Z80N() || c_cpu == CPU_Z180 || IS_EZ80() || IS_KC160() || IS_RABBIT() || IS_R800());
    Func *apc = apf_try ? ir_clone_func(f) : NULL;
    int rc = ir_lower_func(fpbuf, f);
    if (apc && rc == 0 && autopush_frameless(f)) {
        int sv_ix = ds_ixaccess, sv_fr = ds_last_framed;
        FILE *ixbuf = tmpfile();
        int rci = -1;
        if (ixbuf) {
            apf_veto = 1;
            warning_mute_push();
            rci = ir_lower_func(ixbuf, apc);
            warning_mute_pop();
            apf_veto = 0;
        }
        int take = 0;
        if (rci == 0) {
            long ta = render_ticks(fpbuf, f), tb = render_ticks(ixbuf, apc);
            long sa = render_size(fpbuf), sb = render_size(ixbuf);
            take = ta > 0 && (tb * 100 <= ta * 98 || (tb <= ta && sb <= sa));
            if (getenv("IR_SPFLIP_LOG"))
                fprintf(stderr, "APF-DECIDE %s frameless=%ld/%ldB ix=%ld/%ldB take=%d\n", nm, ta, sa, tb, sb, take);
        }
        if (take) {
            fclose(fpbuf); fpbuf = ixbuf;
            f->frame_size = apc->frame_size;
            if (apc->n_vregs == f->n_vregs && apc->vreg_spill_slot && f->vreg_spill_slot)
                memcpy(f->vreg_spill_slot, apc->vreg_spill_slot, (size_t)f->n_vregs * sizeof(int));
        } else {
            if (ixbuf) fclose(ixbuf);
            ds_ixaccess = sv_ix; ds_last_framed = sv_fr;
        }
    }
    if (apc) ir_free_cloned_func(apc);
    /* Exclude uses_acc functions. Their helpers can clobber IX, and their save
       is not represented as a vreg home. */
    /* Also exclude the register-arg entry conventions (mirror frameless_ok):
       fastcall (arg in HL/DEHL) and __sdcccall(1) have special prologues that
       juggle the register arg assuming the fp frame — flipping mishandles it. */
    int cheap = (2 * ds_ixaccess < flip_cost_budget());
    /* Metric for the wider flip: size under --opt-code-size, otherwise estimated T-states.
       Among the CPUs that have IX, the T-state model has verified timings for the Z80, Z80N,
       Z180, eZ80, KC160, the Rabbits and the R800, so elsewhere the function stays fp. */
    int metric = 0;
    if (c_opt_code_size) {
        if (!opt_disabled("sp-flip-size")) metric = 1;
    } else if ((c_cpu == CPU_Z80 || IS_Z80N() || c_cpu == CPU_Z180 || IS_EZ80() || IS_KC160() || IS_RABBIT() || IS_R800()) && !opt_disabled("sp-flip-ticks")) {
        metric = 2;
    }
    int by_size = metric != 0;
    int candidate = (rc == 0 && ds_last_framed && (cheap || by_size)
                     && !f->uses_acc
                     && (ir_fastcall_arg_vreg(f) < 0 || !opt_disabled("sp-flip-fastcall"))
                     && !(f->flags & SDCCCALL1));
    if (candidate) {
        extern int ir_idx2_reg(void); extern int ir_idx3_reg(void); extern int ir_exx_reg(void);
        int save = c_framepointer_is_ix;
        c_framepointer_is_ix = -1;
        spc->idx2_reg = ir_idx2_reg();     /* sp idx2=IX/idx3=IY: keep the opt */
        spc->idx3_reg = ir_idx3_reg();
        spc->exx_reg  = ir_exx_reg();
        spc->flipped_from_fp = 1;          /* save IX/IY used by the SP version */
        FILE *spbuf = tmpfile();
        warning_mute_push();
        int rc2 = spbuf ? ir_lower_func(spbuf, spc) : -1;
        warning_mute_pop();
        c_framepointer_is_ix = save;
        ir_free_cloned_func(spc);
        /* If the SP output uses IX/IY without saving them, the flip is unsafe.
           An index home is saved by the normal prologue. */
        int ok = (rc2 == 0);
        if (ok && spbuf) {
            int uix = 0, uiy = 0, six = 0, siy = 0; char ln[1024]; rewind(spbuf);
            while (fgets(ln, sizeof ln, spbuf)) {
                if (strstr(ln, "\tix") || strstr(ln, ",ix") || strstr(ln, "(ix")) uix = 1;
                if (strstr(ln, "\tiy") || strstr(ln, ",iy") || strstr(ln, "(iy")) uiy = 1;
                if (strstr(ln, "push\tix")) six = 1;
                if (strstr(ln, "push\tiy")) siy = 1;
            }
            if ((uix && !six) || (uiy && !siy)) ok = 0;
        }
        /* Beyond the cheap-access budget the sp form wins only when it scores better. */
        if (ok && !cheap) {
            /* On the eZ80 both forms are scored as they will be emitted: the caller folds the
               chosen one with ir_lower_fold_mulchain_de, and that fold removes far more from
               fp than from sp. The other CPUs score the text as rendered. */
            int fold = metric == 2 && IS_EZ80();
            FILE *spf = spbuf, *fpf = fpbuf;
            if (fold) {
                spf = tmpfile(); fpf = tmpfile();
                if (spf && fpf) {
                    rewind(spbuf); ir_lower_fold_mulchain_de(spf, spbuf);
                    rewind(fpbuf); ir_lower_fold_mulchain_de(fpf, fpbuf);
                } else {
                    if (spf) fclose(spf);
                    if (fpf) fclose(fpf);
                    spf = spbuf; fpf = fpbuf; fold = 0;
                }
            }
            long a = metric == 2 ? render_ticks(spf, f) : render_size(spf);
            long b = metric == 2 ? render_ticks(fpf, f) : render_size(fpf);
            long as = render_size(spf), bs = render_size(fpf);
            long grow = (as - hl_store_overcount(spf)) - (bs - hl_store_overcount(fpf));
            if (fold) { fclose(spf); fclose(fpf); }
            if (getenv("IR_SPFLIP_LOG")) fprintf(stderr, "SPFLIP-DECIDE %s sp=%ld/%ldB fp=%ld/%ldB grow=%ld metric=%d\n", nm, a, as, b, bs, grow, metric);
            if (metric == 2) {
                /* The estimate is a static sum (both arms of a conditional count), so a small
                   gain is noise: the sp form must be clearly faster, or no slower and no bigger. */
                if (!(a * 100 <= b * 98 || (a <= b && as <= bs)))
                    ok = 0;
                /* Nor may it cost more than SPFLIP_BYTES_PER_PCT for each 1 % of the
                   function's estimated time it saves, unless speed is asked for. */
                if (ok && !c_opt_code_speed_all && grow > 0
                    && (double)grow * b > 100.0 * SPFLIP_BYTES_PER_PCT * (b - a)
                    && !opt_disabled("sp-flip-growth"))
                    ok = 0;
            } else if (a >= b) ok = 0;
        }
        if (ok && getenv("IR_SPFLIP_LOG"))
            fprintf(stderr, "SPFLIP: %s flipped to sp\n", nm);
        if (ok) { rewind(spbuf); char ch[4096]; size_t n;
                  while ((n = fread(ch, 1, sizeof ch, spbuf)) > 0) fwrite(ch, 1, n, out); }
        else if (rc == 0) { rewind(fpbuf); char ch[4096]; size_t n;
                  while ((n = fread(ch, 1, sizeof ch, fpbuf)) > 0) fwrite(ch, 1, n, out); }
        if (spbuf) fclose(spbuf);
        fclose(fpbuf);
        return ok ? rc2 : rc;
    }
    ir_free_cloned_func(spc);
    if (rc == 0) {
        rewind(fpbuf); char ch[4096]; size_t n;
        while ((n = fread(ch, 1, sizeof ch, fpbuf)) > 0) fwrite(ch, 1, n, out);
    }
    fclose(fpbuf);
    return rc;
}

/* Emission-time tripwire, run at each op's entry (IR_VERIFY):
     - consumed-inline load flags must be reset by their consumer, so they are
       0 at an op boundary; a set one leaked past a load_to_dehl.
     - HL's address-cache and value-cache are mutually exclusive.
   Reports to stderr with the bb/op site; IR_VERIFY_ABORT makes it fatal. */
static void lower_verify_op_entry(int bb_id, int op_idx)
{
    if (!lower_verify_on) return;
    const char *bad = NULL;
    /* Consumed-inline load flags: reset by their consumer, so 0 at a boundary. */
    if (L.la.cur_load_to_dehl_no_bc)
        bad = "cur_load_to_dehl_no_bc set at op entry (leaked past a load_to_dehl)";
    else if (L.la.cur_load_to_dehl_no_hl)
        bad = "cur_load_to_dehl_no_hl set at op entry (leaked past a load_to_dehl)";
    /* NB: cur_dehl_dst_no_bc_stash / cur_store_dehl_bc_dead are recomputed
       (reset) at op-top, not consumed-inline, so they legitimately carry the
       previous op's value into an entry — NOT assertable here. */
    else if (L.la.cur_dehl_push_to_stack)
        bad = "cur_dehl_push_to_stack set at op entry (leaked)";
    else if (L.la.cur_dehl_bc_is_low)
        bad = "cur_dehl_bc_is_low set at op entry (leaked past a sink)";
    /* HL address-cache and value-cache are mutually exclusive. */
    else if (L.cur_hl_addr_off >= 0 && L.rs.hl >= 0)
        bad = "HL address-cache and value-cache both live";
    /* Lazy-spill I1: a deferred spill rides in HL until flushed. */
    else if (L.pending_spill_v >= 0 && L.rs.hl != L.pending_spill_v)
        bad = "pending_spill_v set but rs.hl doesn't hold it (I1 violated)";
    /* Rejected checks (false positives on correct code, kept as a record): `cur_sp_adjust == 0` (sp is
       legitimately nonzero beyond the inline pushes, 832 hits); `cur_de_byte_home_dirty ⇒ vreg>=0` (a no-op
       flush, 8 hits); residency, "a register-homed live vreg is in some rs cache" (the emission cache
       diverges from the homing mid-BB, 400 hits; the register-lost class, 8085 DSUB, is already caught by
       the read-time "no live register and no stack slot" abort). */
    if (bad) {
        fprintf(stderr, "ir_lower_verify: f%d bb%d op%d: %s\n",
                L.func_emit_idx, bb_id, op_idx, bad);
        if (getenv("IR_VERIFY_ABORT")) abort();
    }
}

/* ---- [hl-pin] a loop bound held in HL for the whole loop -----------------
   `while (p < end)` with p in BC and `end` in a slot reads the bound every iteration. When nothing else in
   the loop touches HL it is loaded once in the preheader and the test becomes `ld a,c; sub l; ld a,b; sbc
   a,h`. That is not decided from the IR: vemit watches every line emitted in the loop's blocks, and a line
   that may write HL (or that the model does not know) counts as a violation, so the function is lowered
   again with the pin off (also if the pinned compare was never reached). `--opt-disable=hl-pin` opts out.
   Sp mode and speed mode only: with a frame register the bound is one `(ix+d)` operand, and in size mode
   the preheader load costs bytes the loop does not give back. */
static void hlpin_clear(void)
{
    free(hlpin.in_loop);
    memset(&hlpin, 0, sizeof hlpin);
}

static void hlpin_plan(Func *f)
{
    hlpin_clear();
    if (hlpin_off || opt_disabled("hl-pin") || fp_active(f) || c_opt_code_size) return;
    int n = f->n_bbs;
    if (n < 3 || n > 300) return;
    for (int i = 0; i < n; i++) if (f->bbs[i].id != i) return;
    int cand = 0;
    for (int b = 0; b < n && !cand; b++)
        for (int j = 0; j + 1 < f->bbs[b].n_ops; j++) {
            const Op *o = &f->bbs[b].ops[j], *nx = &f->bbs[b].ops[j + 1];
            if ((o->kind == IR_CMP_ULT || o->kind == IR_CMP_UGE) && cmp_bytewise_shape_ok(f, o)
                && (nx->kind == IR_BR_ZERO || nx->kind == IR_BR_COND)
                && nx->src[0] == o->dst) { cand = 1; break; }
        }
    if (!cand) return;
    unsigned char *dom = malloc((size_t)n * (size_t)n);
    int *work = malloc((size_t)n * sizeof(int));
    char *reach = calloc((size_t)n, 1), *lp = calloc((size_t)n, 1);
    if (!dom || !work || !reach || !lp) goto out;
    /* reachability and dominators: dom[b*n+d] = d dominates b */
    { int sp = 0; reach[0] = 1; work[sp++] = 0;
      while (sp) { int x = work[--sp]; BB *bb = &f->bbs[x]; int ns = ir_bb_n_succ(bb);
          for (int s = 0; s < ns; s++) { int t = ir_bb_succ_at(bb, s);
              if (t >= 0 && t < n && !reach[t]) { reach[t] = 1; work[sp++] = t; } } } }
    memset(dom, 1, (size_t)n * (size_t)n);
    for (int d = 1; d < n; d++) dom[0 * n + d] = 0;
    for (int again = 1, it = 0; again && it < 64; it++) {
        again = 0;
        for (int b = 1; b < n; b++) {
            if (!reach[b]) continue;
            unsigned char *nd = calloc((size_t)n, 1);
            if (!nd) goto out;
            memset(nd, 1, (size_t)n);
            int np = 0;
            for (int p = 0; p < n; p++) {
                if (!reach[p]) continue;
                int ns = ir_bb_n_succ(&f->bbs[p]), edge = 0;
                for (int s = 0; s < ns; s++) if (ir_bb_succ_at(&f->bbs[p], s) == b) edge = 1;
                if (!edge) continue;
                np++;
                for (int d = 0; d < n; d++) nd[d] &= dom[p * n + d];
            }
            if (!np) memset(nd, 0, (size_t)n);
            nd[b] = 1;
            if (memcmp(nd, &dom[b * n], (size_t)n)) { memcpy(&dom[b * n], nd, (size_t)n); again = 1; }
            free(nd);
        }
    }
    for (int cb = 0; cb < n && !hlpin.on; cb++) {
        for (int j = 0; j + 1 < f->bbs[cb].n_ops && !hlpin.on; j++) {
            const Op *o = &f->bbs[cb].ops[j], *nx = &f->bbs[cb].ops[j + 1];
            if ((o->kind != IR_CMP_ULT && o->kind != IR_CMP_UGE) || !cmp_bytewise_shape_ok(f, o)) continue;
            if (nx->kind != IR_BR_ZERO && nx->kind != IR_BR_COND) continue;
            if (nx->src[0] != o->dst || vreg_use_count_fn(f, o->dst) != 1) continue;
            int bound = o->src[1], best = -1, best_sz = n + 1;
            for (int h = 1; h < n; h++) {               /* innermost loop holding cb */
                if (!reach[h] || !dom[cb * n + h]) continue;
                memset(lp, 0, (size_t)n);
                int sp = 0, nback = 0; lp[h] = 1;
                for (int b = 0; b < n; b++) {
                    if (!reach[b] || !dom[b * n + h]) continue;
                    int ns = ir_bb_n_succ(&f->bbs[b]);
                    for (int s = 0; s < ns; s++)
                        if (ir_bb_succ_at(&f->bbs[b], s) == h && !lp[b]) { lp[b] = 1; work[sp++] = b; nback++; }
                }
                if (!nback) continue;
                while (sp) { int x = work[--sp];
                    for (int b = 0; b < n; b++) {
                        if (lp[b] || !reach[b]) continue;
                        int ns = ir_bb_n_succ(&f->bbs[b]);
                        for (int s = 0; s < ns; s++)
                            if (ir_bb_succ_at(&f->bbs[b], s) == x) { lp[b] = 1; work[sp++] = b; break; } } }
                if (!lp[cb]) continue;
                int sz = 0; for (int b = 0; b < n; b++) sz += lp[b];
                if (sz < best_sz) { best_sz = sz; best = h; }
            }
            if (best < 0) continue;
            /* rebuild the chosen loop's set */
            memset(lp, 0, (size_t)n);
            { int sp = 0; lp[best] = 1;
              for (int b = 0; b < n; b++) {
                  if (!reach[b] || !dom[b * n + best]) continue;
                  int ns = ir_bb_n_succ(&f->bbs[b]);
                  for (int s = 0; s < ns; s++)
                      if (ir_bb_succ_at(&f->bbs[b], s) == best && !lp[b]) { lp[b] = 1; work[sp++] = b; } }
              while (sp) { int x = work[--sp];
                  for (int b = 0; b < n; b++) {
                      if (lp[b] || !reach[b]) continue;
                      int ns = ir_bb_n_succ(&f->bbs[b]);
                      for (int s = 0; s < ns; s++)
                          if (ir_bb_succ_at(&f->bbs[b], s) == x) { lp[b] = 1; work[sp++] = b; break; } } } }
            /* the bound is not written in the loop */
            int bad = 0;
            for (int b = 0; b < n && !bad; b++) {
                if (!lp[b]) continue;
                for (int k = 0; k < f->bbs[b].n_ops && !bad; k++) {
                    int ds[8], nd = ir_op_defs(&f->bbs[b].ops[k], ds, 8);
                    for (int q = 0; q < nd; q++) if (ds[q] == bound) bad = 1;
                }
            }
            if (bad) continue;
            /* one block outside the loop enters it, by one edge: its last op, a BR */
            int pre = -1, nent = 0;
            for (int b = 0; b < n; b++) {
                if (lp[b] || !reach[b]) continue;
                BB *bb = &f->bbs[b]; int ns = ir_bb_n_succ(bb);
                for (int s = 0; s < ns; s++) {
                    int t = ir_bb_succ_at(bb, s);
                    if (t == best) { pre = b; nent++; }
                    else if (t >= 0 && t < n && lp[t]) nent += 2;      /* entered below the header */
                }
            }
            if (nent != 1 || pre < 0) continue;
            { BB *pb = &f->bbs[pre]; int nbr = 0;
              for (int k = 0; k < pb->n_ops; k++) {
                  const Op *q = &pb->ops[k];
                  if ((q->kind == IR_BR || q->kind == IR_BR_COND || q->kind == IR_BR_ZERO) && q->label == best) nbr++;
                  if (q->kind == IR_SWITCH) nbr += 2;
              }
              if (nbr != 1 || pb->n_ops < 1 || pb->ops[pb->n_ops - 1].kind != IR_BR
                  || pb->ops[pb->n_ops - 1].label != best) continue; }
            hlpin.on = 1; hlpin.pre = pre; hlpin.hdr = best;
            hlpin.cmp_bb = cb; hlpin.cmp_j = j; hlpin.bound = bound;
            hlpin.in_loop = malloc((size_t)n);
            if (!hlpin.in_loop) { hlpin.on = 0; goto out; }
            memcpy(hlpin.in_loop, lp, (size_t)n);
        }
    }
out:
    free(dom); free(work); free(reach); free(lp);
}

/* Must the D/E home be saved before op `j`, because the op leaves the block for
   a target that reads it? Yes if code still to come could save it too late for
   that edge, or if an earlier exit to the same target did not have the home in
   the register, so that the target has to take it from the slot. The op is the
   branch, or the one whose result the next op branches on: the two may be fused,
   and the store must not come between them. */
static int exit_needs_home_slot(const Func *f, const BB *bb, int j, const int *bb_alias,
                                const SideExit *sides, int n_sides)
{
    int b = j;
    OpKind k = bb->ops[j].kind;
    if (k != IR_BR_ZERO && k != IR_BR_COND && k != IR_BR) {
        b = j + 1;
        if (bb->ops[j].dst < 0 || b >= bb->n_ops || bb->ops[b].src[0] != bb->ops[j].dst
            || (bb->ops[b].kind != IR_BR_ZERO && bb->ops[b].kind != IR_BR_COND))
            return 0;
    }
    int t = bb->ops[b].label;
    if (t < 0 || t >= f->n_bbs) return 1;
    if (bb_alias && bb_alias[t] >= 0) t = bb_alias[t];
    if (t == L.cur_home_region_lo) return 0;      /* the loop keeps it in the register */
    const BitSet *in = (const BitSet *)f->bbs[t].live_in;
    if (in && !ir_bitset_get(in, L.cur_de_byte_home_vreg)) return 0;
    if (bb->ops[b].kind != IR_BR && branch_is_mid_block(bb, b)) return 1;
    if (n_sides == SIDES_MAX) return 1;
    for (int i = 0; i < n_sides; i++) {
        int st = sides[i].tgt;
        if (st >= 0 && st < f->n_bbs && bb_alias && bb_alias[st] >= 0) st = bb_alias[st];
        if (st == t && sides[i].home != L.cur_de_byte_home_vreg) return 1;
    }
    return 0;
}

static int lower_func_render(FILE *out, Func *f, int lazy,
                             const int *bb_hl_out_p1,
                             int *bb_hl_out, int *bb_lowered,
                             int *bb_pending_out,
                             const int *bb_pred_cnt, int *const *bb_preds,
                             const int *bb_alias)
{
    if (clob_verify_on > 0) clob_render_begin(f);
    accdrop_begin(f);
    wpp_n = 0;
    dpp_n = 0; dpp_next = 0;
    /* Per-render BC-tenant map, the mirror of bb_hl_out. Local to one render:
       the carry is only consulted within a pass. NULL (OOM) degrades to "never
       carry", which is the safe direction. */
    int *bb_bc_out = malloc((size_t)(f->n_bbs > 0 ? f->n_bbs : 1) * sizeof(int));
    if (bb_bc_out)
        for (int i = 0; i < f->n_bbs; i++) bb_bc_out[i] = -1;
    /* Per-render DE-tenant map. The carry is consulted only when every
       predecessor agrees on the same recoverable DE value. */
    int *bb_de_out = malloc((size_t)(f->n_bbs > 0 ? f->n_bbs : 1) * sizeof(int));
    if (bb_de_out)
        for (int i = 0; i < f->n_bbs; i++) bb_de_out[i] = -1;
    /* Per-render HL slot-ADDRESS out map, the address analogue of bb_hl_out:
       the canonical slot offset HL points at when this BB ends, -1 = none. */
    int *bb_hl_addr_out = malloc((size_t)(f->n_bbs > 0 ? f->n_bbs : 1) * sizeof(int));
    if (bb_hl_addr_out)
        for (int i = 0; i < f->n_bbs; i++) bb_hl_addr_out[i] = -1;
    /* Per-pass state reset (everything that was at function entry except
       func_emit_idx, which the caller bumps once for both passes). */
    g_unsafe_n = 0;
    L.cmp_label_counter = 0;
    L.lazy_spill_on = lazy;
    L.pending_spill_v = -1;
    cur_lazy_out = out;
    cur_lazy_func = f;
    cur_op_idx = 0;
    rec_begin(f);   /* B4 recoverability verifier — final render only */
    invalidate_hl_bc();
    L.cur_byte_home_vreg = -1;      /* B/C home: no resident at function entry */
    L.cur_de_byte_home_vreg = -1;   /* D/E home: no resident at function entry */
    L.cur_de_byte_home_dirty = 0;
    L.cur_func_ehome = -1;
    g_hc.home_is_word = 0;
    g_hc.func_whome = -1;
    g_hc.de_home = -1;          /* set by the orchestrator's DE-home decision */
    for (int v = 0; v < f->n_vregs; v++)
        if (f->vreg_to_phys
            && byte_home_slotbacked(ir_home_assigned(f, v))) { L.cur_func_ehome = v; break; }
    /* Word DE-home (--word-resident): a width-2 loop accumulator homed in DE.
       Mutually exclusive with a byte E/D-home (allocator gives up the word home
       when DE's low half is taken), so it reuses the same residency machinery
       — cur_func_ehome names "the home" either way; cur_home_is_word selects the
       width-specific leaf ops (flush/rehome/accumulate/DE→HL read). */
    if (L.cur_func_ehome < 0 && f->word_home_vreg >= 0
        && vreg_in_pr_de(f, f->word_home_vreg)) {
        g_hc.func_whome = f->word_home_vreg;
        L.cur_func_ehome = g_hc.func_whome;
        g_hc.home_is_word = 1;
        /* General (non-accumulate) DE-home: arm the (ix+d) compare/ALU folds so
           the region stays DE-clean. -1 for a reduction accumulator (the
           try_word_accumulate path already keeps DE = home). */
        if (f->de_home_general) g_hc.de_home = f->word_home_vreg;
    }
    /* Home-resident loop: where the slot-backed home stays in E/D (or DE)
       across a loop, suppress per-iter spills + assert residency at the
       header. */
    /* Store the proof OUTPUT in the table (f), then take the lowerer's mutable
       working copy from it (ADR 0017 step 3b): the render may disable the region
       mid-pass via the residency backstop below, so L.* diverges from the durable
       f-> fields, which stay the pristine proof result for the IR_VERIFY net. */
    f->home_region_lo = f->home_region_hi = -1;
    if (L.cur_func_ehome >= 0)
        compute_home_region(f, L.cur_func_ehome, bb_alias,
                            &f->home_region_lo, &f->home_region_hi);
    L.cur_home_region_lo = f->home_region_lo;
    L.cur_home_region_hi = f->home_region_hi;
    /* Home exit-flush hoist: if the region leaves to exactly ONE target block
       reached ONLY from the region, flush the home once at that block's entry
       instead of every iteration at the header. The home register = the final
       value there by the region proof (no leaving-edge redef). Applies to both
       the word DE-home (fp, flush E+D via ix) and the byte E/D-home (fp via ix
       or sp via HL, flush the one byte). */
    L.cur_home_exit_flush_bb = -1;
    L.cur_home_exit_lazy = 0;
    L.cur_home_exit_dead = 0;
    if (L.cur_func_ehome >= 0
        && L.cur_home_region_lo >= 0) {
        int tgt = -1, ok = 1;
        for (int b = L.cur_home_region_lo; b <= L.cur_home_region_hi && ok; b++) {
            const BB *sb = &f->bbs[b];
            int ns = ir_bb_n_succ(sb);
            for (int s = 0; s < ns; s++) {
                int sid = ir_bb_succ_at(sb, s);
                if (sid < 0 || sid >= f->n_bbs) continue;
                if (bb_alias && bb_alias[sid] >= 0) sid = bb_alias[sid];
                if (sid >= L.cur_home_region_lo && sid <= L.cur_home_region_hi)
                    continue;                       /* in-region edge */
                if (tgt < 0) tgt = sid;
                else if (tgt != sid) { ok = 0; break; }  /* >1 distinct target */
            }
        }
        if (ok && tgt >= 0) {
            /* tgt reached ONLY from the region: every real (non-trampoline)
               block with an alias-resolved edge to tgt lies in [lo,hi]. */
            int all_in = 1;
            for (int b = 0; b < f->n_bbs && all_in; b++) {
                if (bb_alias && bb_alias[b] >= 0) continue;   /* trampoline label */
                const BB *sb = &f->bbs[b];
                int ns = ir_bb_n_succ(sb);
                for (int s = 0; s < ns; s++) {
                    int sid = ir_bb_succ_at(sb, s);
                    if (sid < 0 || sid >= f->n_bbs) continue;
                    if (bb_alias && bb_alias[sid] >= 0) sid = bb_alias[sid];
                    if (sid != tgt) continue;
                    if (b < L.cur_home_region_lo || b > L.cur_home_region_hi) {
                        all_in = 0; break;
                    }
                }
            }
            /* fp: the flush store is ix-relative, so its offset(s) must fit
               (word home writes 2 bytes: off and off+1; byte home just off).
               sp: the flush addresses via HL, which reaches any slot. */
            int slot_ok;
            if (fp_active(f)) {
                int off = slot_ix_off(f, L.cur_func_ehome);
                slot_ok = fp_offset_fits(off)
                    && (!g_hc.home_is_word || fp_offset_fits(off + 1));
            } else {
                slot_ok = 1;
            }
            if (all_in && slot_ok) {
                L.cur_home_exit_flush_bb = tgt;
                L.cur_home_exit_lazy = g_hc.home_is_word && ir_bb_n_succ(&f->bbs[tgt]) == 0
                    && !opt_disabled("home-exit-de");
            }
        }
    }
    /* A pointer home no edge out of the region reads again: its slot stays unwritten. */
    if (L.cur_func_ehome >= 0 && L.cur_home_region_lo >= 0
        && ((g_hc.home_is_word && f->de_home_is_ptr)
            || (!g_hc.home_is_word && !opt_disabled("ehome-exit-dead")))) {
        int dead = 1;
        for (int b = L.cur_home_region_lo; b <= L.cur_home_region_hi && dead; b++) {
            const BB *sb = &f->bbs[b];
            int ns = ir_bb_n_succ(sb);
            for (int s = 0; s < ns; s++) {
                int sid = ir_bb_succ_at(sb, s);
                if (sid < 0 || sid >= f->n_bbs) continue;
                if (bb_alias && bb_alias[sid] >= 0) sid = bb_alias[sid];
                if (sid >= L.cur_home_region_lo && sid <= L.cur_home_region_hi) continue;
                if (!f->bbs[sid].live_in
                    || ir_bitset_get((const BitSet *)f->bbs[sid].live_in, L.cur_func_ehome)) {
                    dead = 0; break;
                }
            }
        }
        L.cur_home_exit_dead = dead;
    }
    L.cur_func_uses_params = func_uses_params(f);   /* frame-pointer elision */
    if (L.bb_byte_out)
        for (int i = 0; i < f->n_bbs; i++) L.bb_byte_out[i] = -1;
    if (L.bb_a_out)
        for (int i = 0; i < f->n_bbs; i++) L.bb_a_out[i] = -1;
    if (L.bb_byte_out_dirty)
        for (int i = 0; i < f->n_bbs; i++) L.bb_byte_out_dirty[i] = 0;
    L.cur_sp_adjust = 0;
    L.n_park = 0;
    L.pv_depth = 0; L.pv_n = 0;
    L.af_park_depth = 0;
    bc_args_save_depth = 0;
    L.la.cur_stack_long_top = -1;
    L.la.cur_dehl_inline_push = -1;
    L.la.cur_dehl_inline_push_base_sp = 0;
    f32_stack_n = 0;
    L.la.cur_dehl_push_to_stack = 0;
    L.la.cur_dehl_bc_is_low = 0;
    cur_emitted_file = NULL;
    cur_emitted_line = 0;
    L.la.shl_skip_n = 0; L.la.cur_hibyte_byte = L.la.cur_hibyte_shl = 0;
    cur_bb = NULL;
    cur_bank_fn = NULL;   /* __addressmod: bank unknown at function entry */
    L.ss_cur_g = -1;   /* no current op during prologue */
    for (int i = 0; i < f->n_bbs; i++) {
        bb_hl_out[i] = -1;
        bb_pending_out[i] = -1;
        bb_lowered[i] = 0;
    }
    (void)bb_hl_out_p1;   /* consulted by the pass-2 defer decision */

    emit_prologue(out, f);
    /* HL residency the prologue established (an autopush param left in HL): the
       entry BB has no predecessors, so its HL-carry below would reset it — seed
       it in so the first use reads HL instead of reloading the pushed slot. */
    int entry_hl = L.rs.hl;
    int entry_de = L.rs.de;
    /* [IR_FCLONG_CARRY] Same for a width-4 autopush param: the prologue left the
       long in DE:BC (+ HL when the alloc spared it), so seed the DEHL cache past
       the entry BB's unconditional invalidate_de_cache. */
    int entry_dehl = L.rs.dehl;
    /* Last block that emitted. Its exit depth is the adjust a balanced
       block leaves behind. The next block reloads its own entry depth
       and does not inherit this one. */
    int prev_crit_bb = -1;

    for (int i = 0; i < f->n_bbs; i++) {
        BB *bb = &f->bbs[i];
        L.hlpin_watch = hlpin.on && hlpin.in_loop && hlpin.in_loop[i];
        if (hlpin.on && i == hlpin.pre && bb_alias && bb_alias[i] >= 0)
            L.hlpin_viol = 1;          /* the preheader emits nothing to load in */
        if (bb_alias && bb_alias[i] >= 0) {
            fprintf(out, "defc L_f%d_bb_%d = L_f%d_bb_%d\n",
                    L.func_emit_idx, bb->id, L.func_emit_idx, bb_alias[i]);
            /* The trampoline executes nothing, so it passes the HL
               carry straight through: its hl_out is its own carry-in
               (the agreement of its lowered preds). Leaving -1 here
               costs real reloads at loop headers reached via the
               alias. */
            int acarry = -2;
            for (int p = 0; p < bb_pred_cnt[bb->id]; p++) {
                int pid = bb_preds[bb->id][p];
                if (!bb_lowered[pid]) { acarry = -1; break; }
                int v = edge_unsafe(pid, bb->id) ? -1 : bb_hl_out[pid];
                if (v < 0) { acarry = -1; break; }
                if (acarry == -2) acarry = v;
                else if (acarry != v) { acarry = -1; break; }
            }
            if (acarry >= 0 && bb->live_in
                && ir_bitset_get((const BitSet *)bb->live_in, acarry))
                bb_hl_out[bb->id] = acarry;
            else
                bb_hl_out[bb->id] = -1;
            /* The same for A: the trampoline runs nothing, so what its
               predecessors agree is in A is still in A at its successor. */
            if (L.bb_a_out && !opt_disabled("late-join")) {
                int a2 = -2;
                for (int p = 0; p < bb_pred_cnt[bb->id]; p++) {
                    int pid = bb_preds[bb->id][p];
                    if (!bb_lowered[pid]) { a2 = -1; break; }
                    int v = edge_unsafe(pid, bb->id) ? -1 : L.bb_a_out[pid];
                    if (v < 0) { a2 = -1; break; }
                    if (a2 == -2) a2 = v;
                    else if (a2 != v) { a2 = -1; break; }
                }
                L.bb_a_out[bb->id] =
                    (a2 >= 0 && bb->live_in
                     && ir_bitset_get((const BitSet *)bb->live_in, a2))
                    ? a2 : -1;
            }
            if (bb_de_out) {
                int dcarry = -2;
                for (int p = 0; p < bb_pred_cnt[bb->id]; p++) {
                    int pid = bb_preds[bb->id][p];
                    if (!bb_lowered[pid]) { dcarry = -1; break; }
                    int v = edge_unsafe(pid, bb->id) ? -1 : bb_de_out[pid];
                    if (v < 0) { dcarry = -1; break; }
                    if (dcarry == -2) dcarry = v;
                    else if (dcarry != v) { dcarry = -1; break; }
                }
                bb_de_out[bb->id] =
                    (dcarry >= 0 && bb->live_in
                     && ir_bitset_get((const BitSet *)bb->live_in, dcarry))
                    ? dcarry : -1;
            }
            /* DE-home: pass the home-residency carry through the trampoline
               too (mirror of bb_hl_out) — else a region body reached via an
               alias (index_walk's bb2→bb3) loses the carry and needlessly
               rehomes. A byte home also passes its dirtiness on: the block
               behind a trampoline must still know the slot is stale. */
            if (L.cur_func_ehome >= 0 && L.bb_byte_out) {
                int bcarry = -2, bdirty = 0;
                for (int p = 0; p < bb_pred_cnt[bb->id]; p++) {
                    int pid = bb_preds[bb->id][p];
                    if (!bb_lowered[pid]) { bcarry = -1; break; }
                    int v = edge_marked(pid, bb->id, EDGE_HOME) ? -1 : L.bb_byte_out[pid];
                    if (v < 0) { bcarry = -1; break; }
                    if (bcarry == -2) bcarry = v;
                    else if (bcarry != v) { bcarry = -1; break; }
                    if (L.bb_byte_out_dirty && L.bb_byte_out_dirty[pid]) bdirty = 1;
                }
                L.bb_byte_out[bb->id] =
                    (bcarry >= 0 && bb->live_in
                     && ir_bitset_get((const BitSet *)bb->live_in, bcarry))
                    ? bcarry : -1;
                if (!g_hc.home_is_word && L.bb_byte_out_dirty)
                    L.bb_byte_out_dirty[bb->id] = (L.bb_byte_out[bb->id] >= 0 && bdirty) ? 1 : 0;
            }
            bb_lowered[bb->id] = 1;
            continue;
        }
        /* [IR_PARK_VERIFY] a park or push still outstanding at a block end
           is an ORPHAN: its pop was folded away and SP no longer matches
           cur_sp_adjust (fp hid it until frame addresses went through SP).
           A statement __critical word is not an orphan. The block may
           exit while that word is still pushed; the next block's entry
           depth accounts for it. */
        {
            int crit_expect = (prev_crit_bb >= 0)
                            ? crit_bb_end_bytes(&f->bbs[prev_crit_bb]) : 0;
            if (park_verify_on > 0 && rec_counting
                && (L.cur_sp_adjust != crit_expect || L.n_park > 0))
                pv_orphan++;
        }
        prev_crit_bb = bb->id;
        emit_bb_label(out, bb->id);
        /* Flags left by the block above say nothing about another way in. */
        if (bb_pred_cnt[bb->id] > 1) L.rs.z_from_a = L.rs.z_from_v = 0;
        /* The long data-stack is per-BB. Any push/pop imbalance at
           a BB boundary would shift sp for unrelated code. The critical
           word is the one push that does cross: it is the entry depth. */
        L.cur_sp_adjust = crit_stack_bytes(bb->crit_in);
        L.n_park = 0;                /* stack-transient never crosses a BB */
        wpp_n = 0;                   /* nor does a wide push at its def */
        dpp_n = 0; dpp_next = 0;
        L.pv_depth = 0; L.pv_n = 0;
        /* BC carry across the BB boundary, the mirror of the HL carry below. A
           belief must not survive a boundary unchecked: BC may be taken by a
           transient deref base or another tenant on some path
           in, and a ranged home (IR_VREG_CALL_SPLIT) is BC-resident only inside its span (histbench: `bins[]++`
           grabbed BC after the multiply span and every later iteration read a STALE multiplicand). Carry only
           when every predecessor is lowered, all agree on bc_out, and the value is live-in; otherwise go cold
           so the span-entry `emit_bc_reload` fires. */
        {
            int bcarry = -2;
            for (int p = 0; p < bb_pred_cnt[bb->id]; p++) {
                int pid = bb_preds[bb->id][p];
                if (!bb_lowered[pid]) { bcarry = -1; break; }
                int v = (bb_bc_out && !edge_unsafe(pid, bb->id)) ? bb_bc_out[pid] : -1;
                if (v < 0) { bcarry = -1; break; }
                if (bcarry == -2) bcarry = v;
                else if (bcarry != v) { bcarry = -1; break; }
            }
            /* Only a RANGED home needs the proof. A whole-function BC home is
               RESERVED by the allocator for the entire function, so its belief
               legitimately survives any boundary — validating it there forces
               pointless reloads (+224 B corpus when tried). A ranged home owns
               BC only inside its span, so its carry must be proven. */
            /* A rematerialised home is the exception: its definition emits nothing, the register is loaded
               at the first use, so a path that skipped that use never set BC. */
            int need_proof = (L.rs.bc >= 0 && L.rs.bc < f->n_vregs
                              && ((f->vregs[L.rs.bc].flags & IR_VREG_CALL_SPLIT)
                                  || vreg_is_remat(f, L.rs.bc)));
            if (need_proof
                && !(bcarry == L.rs.bc && bb->live_in
                     && ir_bitset_get((const BitSet *)bb->live_in, bcarry)))
                invalidate_bc_cache();
        }
        L.af_park_depth = 0;         /* AF byte-park never crosses a BB */
        bc_args_save_depth = 0;
        L.la.cur_stack_long_top = -1;
        L.la.cur_dehl_inline_push = -1;
        L.la.cur_dehl_inline_push_base_sp = 0;
        f32_stack_n = 0;
        L.la.cur_dehl_push_to_stack = 0;
        cur_bank_fn = NULL;   /* __addressmod: bank unknown at a BB merge */
        /* No pending spill crosses into a BB yet — the cross-BB inherit
           lands with the defer step. Clear it so nothing leaks. */
        L.pending_spill_v = -1;
        int hl_clobbered_at_entry = 0;
        int exit_de_belief = -1;   /* word home DE still holds after its exit flush */
        int exit_keep_dirty_hv = -1;   /* lazy exit: DE holds the only copy of the home */
        /* Word DE-home exit-flush hoist: this block is the region's sole,
           dedicated exit — physical DE still holds the final accumulator (the
           region proof; nothing has emitted since the exit branch). Flush it to
           the slot ONCE here, then drop the belief. The per-iter header flush is
           suppressed below. Emitted before the cache-carry logic so no ex de,hl
           can clobber DE first (pending spill already cleared). */
        if (L.cur_home_exit_flush_bb >= 0
            && bb->id == L.cur_home_exit_flush_bb) {
            /* Skip the flush when the home is DEAD at the (sole, region-only)
               exit block: its slot is never read again, so writing it back is
               pure waste. Hot for a loop-regalloc pointer home dead after its
               loop (strcpy's `s`/`d`) and any dead-after-loop accumulator. The
               exit block is the unique region-leaving target, so its live_in
               captures all post-region liveness of the home. */
            int hv = g_hc.home_is_word ? g_hc.func_whome : L.cur_func_ehome;
            int home_live = hv >= 0 && bb->live_in
                && ir_bitset_get((const BitSet *)bb->live_in, hv);
            /* A word home whose exit block ends in the return has no later
               reader of its slot (the frame is released): keep it dirty in DE
               and leave the flush to the first op that clobbers DE. */
            int keep_dirty = home_live && L.cur_home_exit_lazy;
            if (keep_dirty) {
                exit_de_belief = hv;
                if (g_hc.home_is_word && f->de_home_is_ptr
                    && !opt_disabled("de-ptr-exit-dirty"))
                    exit_keep_dirty_hv = hv;
            } else if (home_live) {
                if (g_hc.home_is_word && !opt_disabled("home-exit-de")) exit_de_belief = hv;
                if (g_hc.home_is_word) word_home_exit_flush(out, f);
                else                    byte_home_exit_flush(out, f);
                /* Both flushes address the home's slot through HL, so HL no
                   longer holds whatever the predecessors left in it — the
                   address carry below must not re-assert their belief. */
                hl_clobbered_at_entry = 1;
            }
            if (!keep_dirty) {
                L.cur_de_byte_home_dirty = 0;
                L.cur_de_byte_home_vreg = -1;
            }
        }
        /* Carry the HL cache across the BB boundary when ALL
           predecessors have already been lowered AND agree on
           hl_out, AND that vreg is live-in here. This handles both
           single-pred fall-through and if-else merge points where
           both arms end with the same vreg in HL (typical for
           assigning the same local in both arms of a ternary). */
        int carry = -2; /* -2 = unset, -1 = disagree, >=0 = candidate */
        for (int p = 0; p < bb_pred_cnt[bb->id]; p++) {
            int pid = bb_preds[bb->id][p];
            if (!bb_lowered[pid]) { carry = -1; break; }
            int v = edge_unsafe(pid, bb->id) ? -1 : bb_hl_out[pid];
            if (v < 0) { carry = -1; break; }
            if (carry == -2) carry = v;
            else if (carry != v) { carry = -1; break; }
        }
        if (carry >= 0
            && bb->live_in
            && ir_bitset_get((const BitSet *)bb->live_in, carry)) {
            hl_about_to_change(carry);
            /* DEHL still does not carry through this boundary map. Reset
               the pair here even when HL carries; ordinary DE is reasserted
               by the carry check below. */
            invalidate_de_cache();
        } else if (bb_pred_cnt[bb->id] == 0 && entry_hl >= 0
                   && bb->live_in
                   && ir_bitset_get((const BitSet *)bb->live_in, entry_hl)) {
            /* Entry BB: inherit the prologue's HL residency (the autopush param
               the push left in HL, alloc preserved) — falls through from the
               prologue, so HL still holds it. */
            hl_about_to_change(entry_hl);
            invalidate_de_cache();
        } else {
            invalidate_hl_cache();
        }
        /* [hl-mem-carry] Inherit "HL holds _sym+off" when every predecessor
           (all lowered, none a switch edge) left it. Set after the HL
           invalidation above, which does not touch the fact. */
        L.hlm_on = 0;
        L.hla_on = 0;
        if (L.bb_hlm_sym && bb_pred_cnt[bb->id] > 0 && hlm_enabled()
            && !(L.bb_sw_target && L.bb_sw_target[bb->id])) {
            SYMBOL *ms = NULL; int mo = 0, ok = 1;
            for (int p = 0; p < bb_pred_cnt[bb->id] && ok; p++) {
                int pid = bb_preds[bb->id][p];
                if (!bb_lowered[pid] || !L.bb_hlm_sym[pid]
                    || edge_marked(pid, bb->id, EDGE_HLM)) ok = 0;
                else if (!ms) { ms = L.bb_hlm_sym[pid]; mo = L.bb_hlm_off[pid]; }
                else if (ms != L.bb_hlm_sym[pid] || mo != L.bb_hlm_off[pid]) ok = 0;
            }
            if (ok && ms) { L.hlm_on = 1; L.hlm_sym = ms; L.hlm_off = mo; }
        }
        /* DE cache carry: exact predecessor agreement is the only proof used
           here. A predecessor records -1 after any operation that invalidates
           DE, including calls and inline assembly. */
        int dcarry = -2;
        if (bb_de_out) {
            for (int p = 0; p < bb_pred_cnt[bb->id]; p++) {
                int pid = bb_preds[bb->id][p];
                if (!bb_lowered[pid]) { dcarry = -1; break; }
                int v = edge_unsafe(pid, bb->id) ? -1 : bb_de_out[pid];
                if (v < 0) { dcarry = -1; break; }
                if (dcarry == -2) dcarry = v;
                else if (dcarry != v) { dcarry = -1; break; }
            }
        } else {
            dcarry = -1;
        }
        if (dcarry >= 0 && bb->live_in
            && ir_bitset_get((const BitSet *)bb->live_in, dcarry)
            && bb_de_carry_compare_first(bb, dcarry))
            cache_de(dcarry);
        else if (bb_pred_cnt[bb->id] == 0 && entry_de >= 0 && bb->live_in
                 && ir_bitset_get((const BitSet *)bb->live_in, entry_de))
            cache_de(entry_de);
        /* The exit flush stores DE and leaves it intact, so a read of the home
           in this block takes it from DE instead of the slot just written. */
        if (exit_de_belief >= 0) cache_de(exit_de_belief);
        /* [IR_FCLONG_CARRY] Re-assert the entry DEHL residency the branches above
           just cleared (every one of them ends in invalidate_de_cache /
           invalidate_hl_cache, both of which drop rs.dehl). Entry BB only, and
           only while the value is still live there. */
        if (bb_pred_cnt[bb->id] == 0 && entry_dehl >= 0 && bb->live_in
            && ir_bitset_get((const BitSet *)bb->live_in, entry_dehl))
            cache_dehl(entry_dehl);
        /* [acc-phi] The wide value every predecessor left in the accumulator. */
        {
            int jv = wide_join_value(f, (int)(bb - f->bbs));
            if (jv >= 0) *wide_acc_cell(f, jv) = jv;
        }
        entry_hl = -1;   /* consumed at the first BB; never re-seed */
        entry_de = -1;   /* consumed at the first BB; never re-seed */
        entry_dehl = -1;
        /* Cross-BB HL slot-ADDRESS carry, the address analogue of the value carry above. An address belief says HL
           points at slot K, and a slot's absolute address is fixed for the function (mid-function pushes allocate
           BELOW the frame), so there is no live_in test: only the register can be clobbered. The conditions are
           physical: every predecessor lowered, all agreeing on the same slot. Runs AFTER the chain above because
           invalidate_hl_cache() there clears cur_hl_addr_off. Skipped when the value carry took HL (cache_hl_slot_addr
           clears rs.hl and hl_about_to_change clears the address) and when a home exit-flush already clobbered HL. */
        if (carry < 0 && !hl_clobbered_at_entry && bb_hl_addr_out) {
            int addr_carry = -2;
            for (int p = 0; p < bb_pred_cnt[bb->id]; p++) {
                int pid = bb_preds[bb->id][p];
                if (!bb_lowered[pid]) { addr_carry = -1; break; }
                int o = edge_unsafe(pid, bb->id) ? -1 : bb_hl_addr_out[pid];
                if (o < 0) { addr_carry = -1; break; }
                if (addr_carry == -2) addr_carry = o;
                else if (addr_carry != o) { addr_carry = -1; break; }
            }
            if (addr_carry >= 0) {
                L.rs.hl = -1;
                L.cur_hl_addr_off = addr_carry;
            }
        }
        /* A-cache carry: a byte tested in an if/switch chain is loaded to A for
           the first compare and stays there (cp/or a don't touch A, branches
           preserve it) — so the per-arm reload is dead. Carry A across the
           boundary iff every lowered pred exits with the SAME vreg in A
           (bb_a_out, set only where a byte compare left it) and it's live-in.
           invalidate_hl_cache above cleared rs.a, so (re)establish it here. */
        {
            int acarry = -2;
            for (int p = 0; p < bb_pred_cnt[bb->id]; p++) {
                int pid = bb_preds[bb->id][p];
                if (!bb_lowered[pid]) { acarry = -1; break; }
                int v = (L.bb_a_out && !edge_unsafe(pid, bb->id)) ? L.bb_a_out[pid] : -1;
                if (v < 0) { acarry = -1; break; }
                if (acarry == -2) acarry = v;
                else if (acarry != v) { acarry = -1; break; }
            }
            if (acarry >= 0 && bb->live_in
                && ir_bitset_get((const BitSet *)bb->live_in, acarry))
                cache_a(acarry);
            else
                invalidate_a_cache();
        }
        /* Byte-home carry (slot-backed E/D only): keep the home resident across the boundary iff every lowered pred
           exits with it there (bb_byte_out) and it is live-in; else drop the belief and the first read reloads. A
           slotless C/B home persists (never clobbered in its envelope). INHERIT the pred dirtiness: a pred that fell
           through carrying E without flushing leaves the slot STALE, so this BB must know the home is dirty or its
           own exit flush is wrongly suppressed. Dirty if ANY carrying pred was (an extra flush at worst). */
        int in_home_region = (L.cur_home_region_lo >= 0
                              && bb->id >= L.cur_home_region_lo
                              && bb->id <= L.cur_home_region_hi);
        /* Step 3c (SSoT): inside the stored home region the byte-home carry is
           SUBSUMED by the region — the region assertion below re-establishes the
           home from the proof, and the in-region dirty force (~line 3397) covers
           the dirty flag, so the loop-portion of the bb_byte_out carry would only
           re-derive what the region already knows. Skip it in-region and let the
           assertion establish the belief (byte-identical over the corpus × sp/fp).
           OUTSIDE the region the carry still
           handles non-loop/diamond residency + dirty inheritance. */
        if (L.cur_func_ehome >= 0 && !in_home_region) {
            int bcarry = -2, bdirty = 0;
            for (int p = 0; p < bb_pred_cnt[bb->id]; p++) {
                int pid = bb_preds[bb->id][p];
                if (!bb_lowered[pid]) { bcarry = -1; break; }
                int v = edge_marked(pid, bb->id, EDGE_HOME) ? -1 : L.bb_byte_out[pid];
                if (v < 0) { bcarry = -1; break; }
                if (bcarry == -2) bcarry = v;
                else if (bcarry != v) { bcarry = -1; break; }
                if (L.bb_byte_out_dirty[pid]) bdirty = 1;
            }
            if (bcarry >= 0 && bb->live_in
                && ir_bitset_get((const BitSet *)bb->live_in, bcarry)) {
                L.cur_de_byte_home_vreg = bcarry;
                L.cur_de_byte_home_dirty = bdirty;
            } else {
                L.cur_de_byte_home_vreg = -1;
            }
        } else if (L.cur_func_ehome >= 0) {
            /* In-region: the region assertion (below) re-establishes the belief. */
            L.cur_de_byte_home_vreg = -1;
        }
        /* The predecessor carry cannot see through an aliased exit edge: the
           region proof says DE holds the home, and only DE does. */
        if (exit_keep_dirty_hv >= 0) {
            L.cur_de_byte_home_vreg = exit_keep_dirty_hv;
            L.cur_de_byte_home_dirty = 1;
        }
        /* A preheader of the resident region: outside it, but with an edge
           (alias-resolved) into the header. Its exit re-homes the slot-backed
           home into E so the header can assert residency. */
        int is_region_preheader = 0;
        if (L.cur_home_region_lo >= 0 && !in_home_region) {
            int ns = ir_bb_n_succ(bb);
            for (int s = 0; s < ns; s++) {
                int sid = ir_bb_succ_at(bb, s);
                if (sid < 0 || sid >= f->n_bbs) continue;
                if (bb_alias && bb_alias[sid] >= 0) sid = bb_alias[sid];
                if (sid == L.cur_home_region_lo) { is_region_preheader = 1; break; }
            }
        }
        /* A dead-at-exit pointer home needs no slot write at the preheader when
           no other edge out of it can read the slot. */
        int pre_skip_flush = 0;
        if (is_region_preheader && L.cur_home_exit_dead && !opt_disabled("de-ptr-lazy")) {
            pre_skip_flush = 1;
            int ns = ir_bb_n_succ(bb);
            for (int s = 0; s < ns; s++) {
                int sid = ir_bb_succ_at(bb, s);
                if (sid < 0 || sid >= f->n_bbs) continue;
                if (bb_alias && bb_alias[sid] >= 0) sid = bb_alias[sid];
                if (sid == L.cur_home_region_lo) continue;
                if (!f->bbs[sid].live_in
                    || ir_bitset_get((const BitSet *)f->bbs[sid].live_in, L.cur_func_ehome))
                    pre_skip_flush = 0;
            }
        }
        /* Resident-loop header: the forward pass can't carry E in over the
           (unlowered) back-edge, but compute_home_region proved the loop
           keeps the home in E. Assert residency when every already-lowered
           pred (the preheader entries) carries it — the unlowered back-edge
           preds are covered by the proof. */
        /* Assert at ANY in-region BB whose belief was dropped by an unlowered
           back-edge pred (a diamond/multi-latch body is itself a back-edge
           target, not just the header — e.g. an if/else-in-loop byte
           accumulator whose merge block is lowered before its higher-id else
           arm). The region proof covers the whole span, so trusting the
           unlowered preds is sound wherever a lowered pred carries the home.
           Applies to both the word DE-home and the byte E/D-home. */
        if (L.cur_func_ehome >= 0 && L.cur_home_region_lo >= 0
            && bb->id >= L.cur_home_region_lo
            && bb->id <= L.cur_home_region_hi
            && L.cur_de_byte_home_vreg < 0
            && bb->live_in
            && ir_bitset_get((const BitSet *)bb->live_in, L.cur_func_ehome)) {
            int ok = 1, saw_lowered = 0, all_in_region = 1;
            for (int p = 0; p < bb_pred_cnt[bb->id]; p++) {
                int pid = bb_preds[bb->id][p];
                if (pid < L.cur_home_region_lo || pid > L.cur_home_region_hi) all_in_region = 0;
                if (!bb_lowered[pid]) continue;        /* back-edge: trust proof */
                saw_lowered = 1;
                if (L.bb_byte_out[pid] != L.cur_func_ehome
                    || edge_marked(pid, bb->id, EDGE_HOME)) { ok = 0; break; }
            }
            /* A block of the region that is not its header and whose
               predecessors all lie in the region and are all numbered higher (an inner
               loop's latch behind its body blocks): none is lowered yet, so there is no
               lowered pred to carry the home. The region proof covers it, as it covers the
               header's back edge: no edge enters the span anywhere but at the header, so
               the home rides E. Without the belief the exit store-back (region_exit_here)
               is skipped and the slot keeps a stale value (z80-bench crc8, SM83 and eZ80). */
            if (ok && !saw_lowered && all_in_region && bb->id != L.cur_home_region_lo
                && bb_pred_cnt[bb->id] > 0)
                saw_lowered = 1;
            if (ok && saw_lowered)
                L.cur_de_byte_home_vreg = L.cur_func_ehome;
        }
        /* Correctness backstop: the resident region suppresses in-loop spills
           ONLY because the home is proven to ride E throughout. If residency
           is NOT actually established at the header (e.g. a preheader re-home
           that could not be emitted), disable the region for the rest of this
           render so the body uses the normal flush rules — else the body
           would update only E while in-loop reloads read a stale slot. */
        if (bb->id == L.cur_home_region_lo && L.cur_home_region_lo >= 0
            && L.cur_de_byte_home_vreg != L.cur_func_ehome) {
            L.cur_home_region_lo = L.cur_home_region_hi = -1;
            in_home_region = 0;
        }
        /* Inside the resident region the home rides E with no per-iteration
           spill, so the slot is stale: mark dirty so the one flush on the
           region-exit edge fires (a leaving consumer may reload it). */
        if (in_home_region && L.cur_de_byte_home_vreg == L.cur_func_ehome)
            L.cur_de_byte_home_dirty = 1;
        /* Does this BB need to spill a dirty home before exiting? Inside the
           resident region: only when an edge LEAVES the region (the out-of-
           region target may reload from the slot); all in-region edges keep
           the home in E. Outside: the conservative rule — flush if any
           successor is a back-edge (id ≤ ours) or a merge (>1 pred). */
        int bb_exit_flush_needed = 0;
        {
            int ns = ir_bb_n_succ(bb);
            for (int s = 0; s < ns; s++) {
                int sid = ir_bb_succ_at(bb, s);
                if (sid < 0) continue;
                /* Inside the resident region the home rides E across every
                   edge with no per-iteration spill — so no branch flush.
                   Coherence for a leaving edge is restored by an entry-flush
                   (region_exit_here below), which is placed BEFORE the test
                   (the fused byte-wise compare emits its exit jump inline, so
                   a post-test flush would miss the exit path). */
                if (in_home_region) break;
                /* Resolve an empty forwarding successor to its target: an
                   aliased block emits nothing (`defc bb_k = bb_j`), so a
                   back-edge hidden behind it (bb7→bb1, bb7 numbered high but
                   aliasing the low header) would otherwise escape the id-based
                   back-edge test and the flush would never fire. */
                int via = sid;
                if (bb_alias && sid < f->n_bbs && bb_alias[sid] >= 0)
                    sid = bb_alias[sid];
                /* A trampoline several blocks jump to is itself a merge. */
                if (sid <= bb->id || bb_pred_cnt[sid] > 1
                    || (via != sid && bb_pred_cnt[via] > 1)) {
                    bb_exit_flush_needed = 1; break;
                }
            }
        }
        /* An in-region BB with an edge LEAVING the region (alias-resolved):
           flush the home to its slot at entry so an out-of-region consumer
           that reloads sees a coherent value. compute_home_region guarantees
           such a BB does not redefine the home, so the entry value is the
           exit value. If every leaving target proves the home dead, the
           store is unnecessary and would only recreate a loop-header spill. */
        int region_exit_here = 0, region_exit_needs_flush = 0;
        if (in_home_region) {
            int ns = ir_bb_n_succ(bb);
            for (int s = 0; s < ns; s++) {
                int sid = ir_bb_succ_at(bb, s);
                if (sid < 0 || sid >= f->n_bbs) continue;
                if (bb_alias && bb_alias[sid] >= 0) sid = bb_alias[sid];
                if (sid < L.cur_home_region_lo || sid > L.cur_home_region_hi) {
                    region_exit_here = 1;
                    const BB *tb = &f->bbs[sid];
                    if (!tb->live_in
                        || ir_bitset_get((const BitSet *)tb->live_in,
                                         L.cur_func_ehome))
                        region_exit_needs_flush = 1;
                }
            }
        }
        /* The exit-flush is hoisted to the dedicated exit block's entry (once),
           so suppress the per-iteration header flush when that hoist is active. */
        if (region_exit_here
            && (opt_disabled("home-exit-dead") || region_exit_needs_flush)
            && L.cur_de_byte_home_vreg == L.cur_func_ehome
            && L.cur_de_byte_home_dirty
            && home_is_slotbacked(f, L.cur_func_ehome)
            && L.cur_home_exit_flush_bb < 0)
            home_flush(out, f);   /* keep belief; slot now coherent */
        if (frameprobe_on()) frameprobe_region_break();   /* BB boundary */
        /* Register beliefs at each conditional side exit, compared with the
           end-of-block state once the block is done. */
        SideExit sides[SIDES_MAX];
        int n_sides = 0, sides_over = 0, side_over_blk = 0;
        for (int j = 0; j < bb->n_ops; j++) {
            const Op *op = &bb->ops[j];
            int rc;
            lower_verify_op_entry(bb->id, j);
            if (frameprobe_on()
                && (op->kind == IR_CALL || op->kind == IR_HCALL
                    || op->kind == IR_ASM))
                frameprobe_region_break();

            /* Commutative-swap: if the next op is a commutative long binop
               with dst in the non-first-loaded src slot, rotate dst into the
               first slot so the dead-safe lookahead + DEHL cache can fire.
               (IR_ADD var-RHS loads src[1] first → dst-in-src[0] swap;
               IR_AND/OR/XOR load src[0] first → dst-in-src[1] swap.)
               Gated on width-4 dst, distinct srcs, and dst dead here. */
            if (op->dst >= 0
                && f->vregs[op->dst].width == 4
                && j + 1 < bb->n_ops) {
                Op *nxt_m = &bb->ops[j + 1];
                if (op_is_commutative(nxt_m->kind)
                    && nxt_m->src[1] >= 0
                    && nxt_m->src[0] != nxt_m->src[1]) {
                    int first = nxt_first_dehl_src(nxt_m);
                    int other = 1 - first;
                    if (nxt_m->src[other] == op->dst
                        && nxt_m->src[first] != op->dst) {
                        /* Verify no later use of dst would still need
                           the slot (i.e. dst dies at this op). A
                           redefinition counts: when nxt's dst IS
                           op->dst (`a = ROT(a); a += b;`), every
                           later use reads nxt's value — the swap is
                           equally safe and lets the redef-dead
                           writeback elision below fire. */
                        int dies_here = (nxt_m->dst == op->dst);
                        if (!dies_here) {
                            dies_here = 1;
                            if (bb->live_out
                                && ir_bitset_get((const BitSet *)bb->live_out, op->dst))
                                dies_here = 0;
                            for (int k = j + 2; k < bb->n_ops && dies_here; k++) {
                                int uses[16];
                                int nu = ir_op_uses(&bb->ops[k], uses,
                                                    (int)(sizeof uses / sizeof uses[0]));
                                for (int u = 0; u < nu; u++)
                                    if (uses[u] == op->dst) { dies_here = 0; break; }
                            }
                        }
                        if (dies_here) {
                            int t = nxt_m->src[0];
                            nxt_m->src[0] = nxt_m->src[1];
                            nxt_m->src[1] = t;
                        }
                    }
                }
            }

            /* Compute dst-dead: skip op->dst's slot spill because its value won't be re-read from memory. Needs dst >= 0,
               not in bb->live_out, and every later in-BB use served by the HL/DEHL cache: dst is the first cache-loaded
               src of the very next op, which does not also read dst in the other src. The first cache-loaded src is
               src[0] for most ops (HL for ints, DEHL for longs); nxt_first_dehl_src() returns the actual one. */
            /* dst-dead: skip op->dst's slot spill because its value won't be
               re-read from memory (all later in-BB uses are cache-served). The
               predicate is shared with the slot allocator's no-slot pruning. */
            L.la.cur_dst_dead = def_dst_dead(f, bb, j);
            L.la.cur_remat_def_dead = remat_def_materialization_dead(f, bb, j);
            L.la.cur_br_value_dead = br_value_dead_after(f, bb, j);

            /* Branch-test lookahead: if op[i+1] is BR_ZERO/COND
               reading op->dst (and dst is dead — guaranteed when
               cur_dst_dead is set, since that requires the next op's
               src[0]==dst pattern), publish the branch info for the
               op's fastpath to consume. */
            g_hc.branch_test_kind = 0;
            L.la.cur_branch_test_label = -1;
            L.la.cur_skip_next_op = 0;
            if (L.la.cur_dst_dead && j + 1 < bb->n_ops) {
                const Op *nxt = &bb->ops[j + 1];
                if ((nxt->kind == IR_BR_ZERO || nxt->kind == IR_BR_COND)
                    && nxt->src[0] == op->dst) {
                    g_hc.branch_test_kind = nxt->kind;
                    L.la.cur_branch_test_label = nxt->label;
                }
            }

            /* DEHL-cache dead-safety lookahead: for width-4 dsts, decide
               whether store_dehl can be skipped entirely. Safe iff the next
               op consumes dst via load_to_dehl(dst) as its first DEHL-touching
               action — i.e. dst sits in the position nxt_first_dehl_src()
               reports, so the next op hits the 2-instruction cache path
               (`ld l,c; ld h,b`), no slot read, no register clobber. */
            L.la.cur_dehl_dst_dead_safe = 0;
            L.la.cur_dehl_dst_no_bc_stash = 0;
            L.la.cur_dehl_push_nostash = 0;
            /* [wide-mem] A result whose later readers read the global that the
               very next op stores it to: that store takes it from the registers
               and no slot copy is made. */
            if (op->dst >= 0 && f->vregs[op->dst].width == 4 && j + 1 < bb->n_ops) {
                const Op *wm = wide_mem_of(f, op->dst);
                int nx = j + 1;
                while (nx < bb->n_ops && bb->ops[nx].kind == IR_NOP) nx++;
                if (wm && wm->kind == IR_ST_MEM && nx < bb->n_ops
                    && &bb->ops[nx] == wm)
                    L.la.cur_dehl_dst_dead_safe = 1;
            }
            /* [IR_SHRNARROW] A width-4 constant shift whose ONLY use is the
               CONV_TRUNC on its heels needs to compute just the bytes the
               truncation keeps: result byte i is source bits [8i+K, 8i+K+8),
               so for a W-byte result only source bytes [K/8, (K+8W-1)/8]
               matter. The whole-function single-use test is what makes it safe
               to leave the high bytes wrong — a second reader could take them
               from the DEHL cache, not just from the slot. */
            L.la.cur_shr_trunc_bytes = 0;
            if (op->kind == IR_SHR && op->dst >= 0
                && f->vregs[op->dst].width == 4
                && op->src[1] < 0                     /* constant count */
                && j + 1 < bb->n_ops) {
                const Op *nx = &bb->ops[j + 1];
                if (nx->kind == IR_CONV_TRUNC && nx->src[0] == op->dst
                    && nx->dst >= 0
                    && vreg_use_count_fn(f, op->dst) == 1)
                    L.la.cur_shr_trunc_bytes = f->vregs[nx->dst].width;
            }
            /* FP-mode: the trailing `ld bc,hl` DEHL-cache maintenance in a
               width-4 store is dead when, scanning forward, the value's BC=low
               invariant is clobbered before any read — first event is a
               call/hcall/asm or another width-4 result, not a read. Always
               correct to elide: store_dehl_cached drops the cache claim, so a
               later read reloads via (ix+d). */
            /* Same question for a long PUSHED as a call argument. gen_push_dehl_long loads DEHL and pushes it, then the
               call clobbers BC, so the BC=low stash is dead unless something reads the value in between. The
               helper-call path already reasons this way (hcall_vreg_used_after); an ordinary call's arguments go
               through IR_PUSH_DEHL_LONG, which never asked (binary-trees pays the `ld bc,hl` on every call of
               NewTreeNode / BottomUpTree). Keyed on src[0]: a push has no dst. */
            L.la.cur_push_dehl_bc_dead = 0;
            if (fp_active(f)
                && (op->kind == IR_PUSH_DEHL_LONG || op->kind == IR_PUSH_ARG)
                && op->src[0] >= 0 && op->src[0] < f->n_vregs
                && f->vregs[op->src[0]].width == 4) {
                int V = op->src[0];
                for (int k = j + 1; k < bb->n_ops; k++) {
                    const Op *ko = &bb->ops[k];
                    int uses[16];
                    int nu = ir_op_uses(ko, uses,
                                (int)(sizeof uses / sizeof uses[0]));
                    int reads_v = 0;
                    for (int u = 0; u < nu; u++)
                        if (uses[u] == V) { reads_v = 1; break; }
                    if (reads_v) break;           /* read first → stash may hit */
                    if (ko->kind == IR_CALL || ko->kind == IR_HCALL
                        || ko->kind == IR_ASM
                        || (ko->dst >= 0 && ko->dst < f->n_vregs
                            && f->vregs[ko->dst].width == 4
                            && !(ko->kind == IR_LD_IMM
                                 && vreg_is_remat(f, ko->dst)))) {
                        L.la.cur_push_dehl_bc_dead = 1;
                        break;
                    }
                }
            }
            L.la.cur_store_dehl_bc_dead = 0;
            L.la.cur_store_dehl_stash_dead = 0;
            if (fp_active(f) && op->dst >= 0
                && f->vregs[op->dst].width == 4) {
                int V = op->dst;
                /* The value's next reader is a helper call that loads it first,
                   with nothing emitted in between: HL:DE still hold it there, and
                   the call clobbers BC, so the `ld bc,hl` stash is never read. */
                for (int k = j + 1; k < bb->n_ops; k++) {
                    const Op *ko = &bb->ops[k];
                    if (ko->kind == IR_NOP
                        || (ko->kind == IR_LD_IMM && ko->dst >= 0
                            && f->vregs[ko->dst].width == 4
                            && vreg_is_remat(f, ko->dst)))
                        continue;
                    if (ko->kind == IR_HCALL && ko->hcall && ko->hcall->n_args > 0
                        && ko->hcall->args[0] == V
                        && (ko->hcall->n_stacked >= 1 || ko->hcall->n_args == 1)
                        && !opt_disabled("dehl-stash-dead"))
                        L.la.cur_store_dehl_stash_dead = 1;
                    if (ko->kind == IR_CALL && ko->call && ko->call->target
                        && !(ko->call->preserved & IR_R_BC)
                        && !opt_disabled("dehl-stash-dead")) {
                        for (int a = 0; a < ko->call->n_args; a++) {
                            int av = ko->call->args[a];
                            if (av == V && av >= 0 && av < f->n_vregs
                                && f->vregs[av].width == 4) {
                                L.la.cur_store_dehl_stash_dead = 1;
                                break;
                            }
                        }
                    }
                    break;
                }
                for (int k = j + 1; k < bb->n_ops; k++) {
                    const Op *ko = &bb->ops[k];
                    int uses[16];
                    int nu = ir_op_uses(ko, uses,
                                (int)(sizeof uses / sizeof uses[0]));
                    int reads_v = 0;
                    for (int u = 0; u < nu; u++)
                        if (uses[u] == V) { reads_v = 1; break; }
                    if (reads_v) break;           /* read first → maint may hit */
                    if (ko->kind == IR_CALL || ko->kind == IR_HCALL
                        || ko->kind == IR_ASM
                        || (ko->dst >= 0 && ko->dst < f->n_vregs
                            && f->vregs[ko->dst].width == 4
                            && !(ko->kind == IR_LD_IMM
                                 && vreg_is_remat(f, ko->dst)))) {
                        L.la.cur_store_dehl_bc_dead = 1;   /* clobbered before read */
                        break;
                    }
                }
            }
            /* FP byte-direct chain narrow: when the next op is a long binop
               with dst as either src, the chain reads from H/L via the rs.hl
               advertise — the producer's `ld bc,hl` is wasted. Set the
               no-bc-stash flag. Broader than dst_dead_safe (which needs a pos
               match); the chain reads both srcs so pos is irrelevant. */
            if (fp_active(f) && op->dst >= 0
                && f->vregs[op->dst].width == 4
                && j + 1 < bb->n_ops) {
                const Op *nxt2 = &bb->ops[j + 1];
                if ((nxt2->kind == IR_ADD || nxt2->kind == IR_SUB
                     || nxt2->kind == IR_AND || nxt2->kind == IR_OR
                     || nxt2->kind == IR_XOR)
                    && nxt2->src[0] >= 0 && nxt2->src[1] >= 0
                    && f->vregs[nxt2->src[0]].width == 4
                    && f->vregs[nxt2->src[1]].width == 4
                    && nxt2->src[0] != nxt2->src[1]     /* v + v reads the stash */
                    && (nxt2->src[0] == op->dst
                        || nxt2->src[1] == op->dst))
                    L.la.cur_dehl_dst_no_bc_stash = 1;
                /* A long copy that is the value's last use: the copy reads
                   it straight from HL:DE, so the stash is never read. */
                if (nxt2->kind == IR_MOV && nxt2->src[0] == op->dst
                    && nxt2->dst >= 0 && f->vregs[nxt2->dst].width == 4
                    && !opt_disabled("dehl-stash-dead")) {
                    const BitSet *after = (j + 2 < bb->n_ops)
                        ? ir_op_live_in(bb, j + 2) : bb->live_out;
                    if (after && !ir_bitset_get(after, op->dst))
                        L.la.cur_dehl_dst_no_bc_stash = 1;
                }
                /* Same conclusion for a dead-dst long immediately PUSHED as a call argument. cache_dehl_no_spill skips the
                   slot write and stashes BC=low for a later `ld hl,bc`, but gen_push_arg's consumer takes `push de` /
                   `push hl` and never reads BC, so the stash is dead if BC is clobbered before the value is read again.
                   This is the producer-side half: the push's own load_to_dehl is a cache hit, so no_bc there has nothing
                   left to suppress. */
            if (op->dst >= 0
                && f->vregs[op->dst].width == 4
                && j + 1 < bb->n_ops
                && (bb->ops[j + 1].kind == IR_PUSH_ARG
                        || bb->ops[j + 1].kind == IR_PUSH_DEHL_LONG)
                    && bb->ops[j + 1].src[0] == op->dst) {
                    int V = op->dst;
                    for (int k = j + 2; k < bb->n_ops; k++) {
                        const Op *ko = &bb->ops[k];
                        int uses[16];
                        int nu = ir_op_uses(ko, uses,
                                    (int)(sizeof uses / sizeof uses[0]));
                        int reads_v = 0;
                        for (int u = 0; u < nu; u++)
                            if (uses[u] == V) { reads_v = 1; break; }
                        if (reads_v) break;       /* read first → stash may hit */
                        if (ko->kind == IR_CALL || ko->kind == IR_HCALL
                            || ko->kind == IR_ASM
                            || (ko->dst >= 0 && ko->dst < f->n_vregs
                                && f->vregs[ko->dst].width == 4)) {
                            L.la.cur_dehl_dst_no_bc_stash = 1;
                            break;
                        }
                    }
                }
            }
            /* A direct call can consume a freshly-produced width-4 value in
               DEHL just like the helper path above.  If the call does not
               preserve BC and this is the value's only use, the producer's
               BC=low stash cannot be recovered after the call. */
            if (op->dst >= 0 && f->vregs[op->dst].width == 4
                && j + 1 < bb->n_ops
                && !opt_disabled("dehl-stash-dead")) {
                const Op *cx = &bb->ops[j + 1];
                const CallInfo *cc = cx->call;
                if (cx->kind == IR_CALL && cc && cc->target
                    && cc->abi == IR_ABI_FASTCALL && cc->n_args == 1
                    && !cc->pre_pushed && !cc->ret_longlong
                    && !(cc->flags & (SHORTCALL | SHORTCALL_HL | HL_CALL
                                      | BANKED | SDCCCALL1))
                    && !(cc->preserved & IR_R_BC)
                    && !(bb->live_out
                         && ir_bitset_get((const BitSet *)bb->live_out,
                                          op->dst))) {
                    int narg = 0, later = 0;
                    for (int a = 0; a < cc->n_args; a++)
                        if (cc->args[a] == op->dst) narg++;
                    for (int k = j + 2; k < bb->n_ops && !later; k++) {
                        int uses[16];
                        int nu = ir_op_uses(&bb->ops[k], uses, 16);
                        for (int u = 0; u < nu; u++)
                            if (uses[u] == op->dst) { later = 1; break; }
                    }
                    if (narg == 1 && !later) {
                        L.la.cur_dehl_dst_dead_safe = 1;
                        L.la.cur_dehl_dst_no_bc_stash = 1;
                    }
                }
            }
            /* A 4-byte result read only as the register operand of the helper
               call that follows: the helper clobbers BC, and the load that
               feeds it takes the low half from HL when HL is advertised, so the
               BC=low stash is dead. */
            if (op->dst >= 0 && f->vregs[op->dst].width == 4
                && j + 1 < bb->n_ops && !opt_disabled("hcall-arg-nostash")) {
                const Op *hx = &bb->ops[j + 1];
                const HelperInfo *hh = hx->hcall;
                if (hx->kind == IR_HCALL && hh && hh->n_args - hh->n_stacked == 1
                    && hh->args[hh->n_stacked] == op->dst
                    && find_unique_use(f, op->dst) == hx
                    && !(bb->live_out && ir_bitset_get((const BitSet *)bb->live_out, op->dst))) {
                    int other = 0;
                    for (int a = 0; a < hh->n_stacked; a++)
                        if (hh->args[a] == op->dst) other = 1;
                    if (!other) L.la.cur_dehl_dst_no_bc_stash = 1;
                }
            }
            /* A wide result used only as the register operand of a binary
               helper can stay in DEHL when the helper's stacked operand is
               already staged.  The generic def_dst_dead() test only sees
               ordinary operands in op->src[]; HCALL operands live in
               hcall->args[], so it otherwise misses this cache-served use
               and store_dehl_finalize writes a frame slot unnecessarily.
               The stacked operand must be the value currently at TOS. */
            if (!L.la.cur_dehl_dst_dead_safe
                && op->dst >= 0 && f->vregs[op->dst].width == 4
                && j + 1 < bb->n_ops
                && !opt_disabled("f32-prepush")
                && !opt_disabled("f32-hcall-reg")) {
                const Op *hx = &bb->ops[j + 1];
                const HelperInfo *hh = hx->hcall;
                if (hx->kind == IR_HCALL && hh
                    && hh->n_stacked == 1
                    && hh->n_args - hh->n_stacked == 1
                    && hh->args[1] == op->dst
                    && find_unique_use(f, op->dst) == hx
                    && !(bb->live_out
                         && ir_bitset_get((const BitSet *)bb->live_out, op->dst))) {
                    int stacked = hh->args[0];
                    int staged =
                        (f32_stack_n > 0
                         && stacked == f32_stack_v[f32_stack_n - 1]
                         && L.cur_sp_adjust == f32_stack_sp[f32_stack_n - 1]);
                    if (!staged && dpp_n > 0)
                        staged = (stacked == dpp_v[dpp_n - 1]
                                  && L.cur_sp_adjust == dpp_sp[dpp_n - 1]);
                    if (staged)
                        L.la.cur_dehl_dst_dead_safe = 1;
                }
            }
            if (L.la.cur_dst_dead && op->dst >= 0
                && f->vregs[op->dst].width == 4
                && j + 1 < bb->n_ops) {
                const Op *nxt = &bb->ops[j + 1];
                /* Unary HCALL consumer (e.g. l_f32_invf reciprocal): its one
                   width-4 operand is loaded via load_to_dehl → a cache hit off
                   this dying producer, so the slot store is dead. Kills the
                   sint2f→invf double-store in `1.0/x`. HCALL operands live in
                   hi->args, not nxt->src[]. */
                if (nxt->kind == IR_HCALL && nxt->hcall
                    && nxt->hcall->n_args == 1 && nxt->hcall->args
                    && nxt->hcall->args[0] == op->dst) {
                    L.la.cur_dehl_dst_dead_safe = 1;
                }
                int pos = nxt_first_dehl_src(nxt);
                if (!L.la.cur_dehl_dst_dead_safe && pos >= 0 && nxt->src[pos] == op->dst) {
                    switch (nxt->kind) {
                    case IR_ST_MEM:
                    case IR_NEG: case IR_NOT:
                    case IR_PUSH_DEHL_LONG:
                        L.la.cur_dehl_dst_dead_safe = 1;
                        break;
                    case IR_MOV:
                        /* Copy of a dying width-4 producer: skip the
                           producer's slot store; the MOV reads it from the
                           DEHL cache and does the one store (kills the
                           `acc += x` compound-assign double-store). */
                        L.la.cur_dehl_dst_dead_safe = 1;
                        break;
                    case IR_ADD:
                    case IR_SUB:
                    case IR_AND: case IR_OR:  case IR_XOR:
                        /* Both const-RHS (pos=0, no DEHL load of src[1])
                           and variable-RHS (pos matches first load)
                           are safe — load_to_dehl(dst) hits the cache. */
                        L.la.cur_dehl_dst_dead_safe = 1;
                        break;
                    case IR_SHL: case IR_SHR:
                        /* Both const-count and var-count fire (var-count via
                           l_lsl/lsr_dehl, DEHL = value); load_to_dehl(dst) hits
                           the cache when dst is already there. */
                        L.la.cur_dehl_dst_dead_safe = 1;
                        break;
                    case IR_ROTL:
                        /* gen_rotl consumes src[0] via load_to_dehl
                           first — cache hit, no slot read. */
                        L.la.cur_dehl_dst_dead_safe = 1;
                        break;
                    default: break;
                    }
                }
            }
            /* Redefinition-dead slot writeback: dst is LIVE (so cur_dst_dead
               is false), but the next op BOTH consumes dst via its first
               load_to_dehl (cache hit) AND redefines dst (nxt->dst==op->dst).
               Every later read sees nxt's value, whose finalize owns the slot
               — this def's writeback can never be observed (`a=ROTATE(a); a+=b;`).
               Excluded: ADDR_TAKEN/PARAM (slot readable behind the IR's back)
               and dst doubling as the other src (its 2nd read may take the slot). */
            if (!L.la.cur_dehl_dst_dead_safe
                && op->dst >= 0
                && f->vregs[op->dst].width == 4
                && !(f->vregs[op->dst].flags
                     & (IR_VREG_ADDR_TAKEN | IR_VREG_PARAM))
                && j + 1 < bb->n_ops) {
                const Op *nxt = &bb->ops[j + 1];
                int pos = nxt_first_dehl_src(nxt);
                if (pos >= 0
                    && nxt->src[pos] == op->dst
                    && nxt->dst == op->dst
                    && nxt->src[1 - pos] != op->dst) {
                    switch (nxt->kind) {
                    case IR_NEG: case IR_NOT:
                    case IR_ADD: case IR_SUB:
                    case IR_AND: case IR_OR: case IR_XOR:
                    case IR_SHL: case IR_SHR: case IR_ROTL:
                        L.la.cur_dehl_dst_dead_safe = 1;
                        break;
                    default: break;
                    }
                }
            }
            /* HCALL producer → unary HCALL consumer: an HCALL's width-4
               result whose sole remaining use is the immediately-following
               unary HCALL (e.g. sint2f→invf in `1.0/x`) stays in the DEHL
               cache for that consumer, so the result's slot store is dead.
               The producer's dst lives in hcall->ret_vreg (not op->dst), so
               the cur_dst_dead paths above never reach it. */
            if (!L.la.cur_dehl_dst_dead_safe
                && op->kind == IR_HCALL && op->hcall
                && op->hcall->ret_vreg >= 0
                && f->vregs[op->hcall->ret_vreg].width == 4
                && !(f->vregs[op->hcall->ret_vreg].flags
                     & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE))
                && j + 1 < bb->n_ops) {
                int rv = op->hcall->ret_vreg;
                const Op *nxt = &bb->ops[j + 1];
                if (nxt->kind == IR_HCALL && nxt->hcall
                    && nxt->hcall->n_args == 1 && nxt->hcall->args
                    && nxt->hcall->args[0] == rv
                    && !(bb->live_out
                         && ir_bitset_get((const BitSet *)bb->live_out, rv))) {
                    /* rv must have no other use past the consumer in this BB. */
                    int used_later = 0;
                    for (int k = j + 2; k < bb->n_ops && !used_later; k++) {
                        int uses[16];
                        int nu = ir_op_uses(&bb->ops[k], uses,
                                            (int)(sizeof uses / sizeof uses[0]));
                        for (int u = 0; u < nu; u++)
                            if (uses[u] == rv) { used_later = 1; break; }
                    }
                    if (!used_later) L.la.cur_dehl_dst_dead_safe = 1;
                }
            }

            /* Chain-OR accumulate lookahead: if op->dst is a SPILL long with a
               single in-BB use at consumer k>j+1 that is a long OR/AND/XOR
               where op->dst lands in src[1] after commutative swap, flag it for
               inline push instead of slot spill (~15 instr/element saved).
               Guard: src[0] pre-swap == op->dst; the other operand (src[1]
               pre-swap) must be produced at k-1 and die at k (swap fires). */
            L.la.cur_dehl_push_to_stack = 0;
            if (!fp_active(f)
                && !L.la.cur_dehl_dst_dead_safe
                && !L.la.cur_dst_dead
                && op->dst >= 0
                && f->vregs[op->dst].width == 4
                && !vreg_is_pr_dehl(f, op->dst)
                && L.la.cur_stack_long_top < 0) {
                /* Note: cur_dehl_inline_push may be non-(-1) here (a
                   chained push is still pending); the runtime check in
                   store_dehl_finalize handles that case — the cleanup in
                   gen_bitop clears it before store_dehl_finalize fires. */
                int consumer = -1;
                int ok = 1;
                if (bb->live_out
                    && ir_bitset_get((const BitSet *)bb->live_out, op->dst))
                    ok = 0;
                for (int k = j + 1; k < bb->n_ops && ok; k++) {
                    const Op *ko = &bb->ops[k];
                    int uses[16];
                    int nu = ir_op_uses(ko, uses,
                                (int)(sizeof uses / sizeof uses[0]));
                    for (int u = 0; u < nu && ok; u++) {
                        if (uses[u] != op->dst) continue;
                        if (consumer >= 0) { ok = 0; break; }
                        consumer = k;
                    }
                    if (ko->kind == IR_CALL
                        || ko->kind == IR_PUSH_DEHL_LONG)
                        ok = 0;
                }
                if (ok && consumer > j + 1) {
                    const Op *ko = &bb->ops[consumer];
                    int is_bitop = (ko->kind == IR_OR
                                    || ko->kind == IR_AND
                                    || ko->kind == IR_XOR);
                    int w4 = (ko->src[0] >= 0 && ko->src[1] >= 0
                              && f->vregs[ko->src[0]].width == 4
                              && f->vregs[ko->src[1]].width == 4);
                    /* op->dst must be ko->src[0] pre-swap. */
                    int dst_in_src0 = (ko->src[0] == op->dst);
                    /* The other operand (ko->src[1] pre-swap) must be
                       produced at consumer-1 and die at consumer (so
                       the commutative swap at consumer-1 fires). */
                    int other_at_km1 = (consumer > 0
                        && bb->ops[consumer - 1].dst >= 0
                        && ko->src[1] == bb->ops[consumer - 1].dst);
                    int other_dies = 0;
                    if (other_at_km1) {
                        int ov = bb->ops[consumer - 1].dst;
                        int od = !(bb->live_out
                            && ir_bitset_get((const BitSet *)bb->live_out, ov));
                        for (int k = consumer + 1; k < bb->n_ops && od; k++) {
                            int uses[16];
                            int nu = ir_op_uses(&bb->ops[k], uses,
                                        (int)(sizeof uses / sizeof uses[0]));
                            for (int u = 0; u < nu; u++)
                                if (uses[u] == ov) { od = 0; break; }
                        }
                        other_dies = od;
                    }
                    if (is_bitop && w4 && dst_in_src0
                        && other_at_km1 && other_dies
                        && !long_mem_of(f, bb->ops[consumer - 1].dst))
                        L.la.cur_dehl_push_to_stack = 1;
                }
            }

            /* Lever A (f32 stacked-arg residency): a width-4 result whose SOLE
               in-BB use is the stacked operand of a later HCALL (l_f32_mul
               etc.) is pushed to the data stack at production (2 instr) instead
               of a frame-slot spill+reload (~19); gen_hcall skips its push.
               Targets the `t=call(); ...; hcall(t, x)` straddle. Gated on no
               PR_BC (else gen_hcall's bc-save lands atop the staged arg) and no
               call/hcall/push between (keeps it topmost at a fixed sp). */
            /* A pending inline push normally blocks a second (one data-stack
               slot at a time), but CHAINED pushes are fine when THIS op
               consumes the pending one as its own stacked arg before
               producing its result — e.g. `p = mul(a,b); s = add(p,c)`:
               the mul consumes a's push, then its result p is pushed for
               the add. Allow it when op is that consuming HCALL. */
            int pending_ok = (L.la.cur_dehl_inline_push < 0);
            if (!pending_ok && op->kind == IR_HCALL && op->hcall
                && op->hcall->args)
                for (int a = 0; a < op->hcall->n_stacked; a++)
                    if (op->hcall->args[a] == L.la.cur_dehl_inline_push) {
                        pending_ok = 1; break;
                    }
            if (!L.la.cur_dehl_push_to_stack
                && !fp_active(f)
                && !func_has_pr_bc(f)
                && !L.la.cur_dehl_dst_dead_safe
                && op->dst >= 0
                && f->vregs[op->dst].width == 4
                && !vreg_is_pr_dehl(f, op->dst)
                && L.la.cur_stack_long_top < 0
                && pending_ok
                && !(bb->live_out
                     && ir_bitset_get((const BitSet *)bb->live_out, op->dst))) {
                int consumer = -1, ok = 1;
                for (int k = j + 1; k < bb->n_ops && ok; k++) {
                    const Op *ko = &bb->ops[k];
                    int uses[16];
                    int nu = ir_op_uses(ko, uses,
                                (int)(sizeof uses / sizeof uses[0]));
                    for (int u = 0; u < nu && ok; u++) {
                        if (uses[u] != op->dst) continue;
                        if (consumer >= 0) { ok = 0; break; }
                        consumer = k;
                    }
                    /* Any data-stack push before the consumer would leave
                       the staged arg no longer topmost. */
                    if (consumer < 0
                        && (ko->kind == IR_CALL || ko->kind == IR_HCALL
                            || ko->kind == IR_PUSH_DEHL_LONG))
                        ok = 0;
                }
                if (ok && consumer >= 0) {
                    const Op *ko = &bb->ops[consumer];
                    if (ko->kind == IR_HCALL && ko->hcall
                        && ko->hcall->n_stacked == 1
                        && ko->hcall->n_args >= 1
                        && ko->hcall->args
                        && ko->hcall->args[0] == op->dst) {
                        int also_reg = 0;
                        for (int a = ko->hcall->n_stacked;
                             a < ko->hcall->n_args; a++)
                            if (ko->hcall->args[a] == op->dst) also_reg = 1;
                        if (!also_reg) {
                            L.la.cur_dehl_push_to_stack = 1;
                            /* its only reader is that helper, which pops the image */
                            L.la.cur_dehl_push_nostash = 1;
                        }
                    }
                }
            }

            /* [f32-prepush] Lever A generalised: fp mode too, and a window that
               may hold balanced calls and helper calls (pushes nest LIFO). The
               conditions mirror acc-prepush (wide_prepush_target). */
            dpp_next = 0;
            if (!L.la.cur_dehl_push_to_stack && !opt_disabled("f32-prepush")
                && dpp_n < (int)(sizeof dpp_v / sizeof dpp_v[0])
                && !func_has_pr_bc(f)
                && !L.la.cur_dehl_dst_dead_safe
                && (L.la.cur_dehl_inline_push < 0
                    || op_pops_inline_push(op))
                && L.la.cur_stack_long_top < 0
                && op->dst >= 0 && f->vregs[op->dst].width == 4
                && !vreg_is_pr_dehl(f, op->dst)
                && !(f->vregs[op->dst].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE))
                && !(bb->live_out && ir_bitset_get((const BitSet *)bb->live_out, op->dst))) {
                dpp_next = f32_prepush_ok(f, bb, j, op->dst);
                if (!dpp_next && !opt_disabled("f32-hcall-reg"))
                    dpp_next = f32_hcall_chain_prepush_ok(f, bb, j, op->dst);
            }

            /* [dehl-region] enter / leave the loop with the long in DE:HL */
            if (dh.home >= 0) {
                dh.active = dh.in[bb->id];
                if (op->kind == IR_BR && j == bb->n_ops - 1) {
                    if (dh.pre[bb->id])
                        dh_load(out, f);
                    else if (dh.active && op->label >= 0 && op->label < f->n_bbs
                             && !dh.in[op->label])
                        dh_flush(out, f, op->label);
                }
            }
            /* [bc-hl-region] enter / leave the loop with the word in HL */
            if (hw.home >= 0) {
                hw.active = hw.in[bb->id];
                if (op->kind == IR_BR && j == bb->n_ops - 1) {
                    if (hw.pre[bb->id])
                        hw_enter(out, f);
                    else if (hw.active && op->label >= 0 && op->label < f->n_bbs
                             && !hw.in[op->label])
                        hw_leave(out, f, op->label);
                }
            }
            /* [hl-pin] The one edge into the loop: put its bound in HL first. */
            if (hlpin.on && i == hlpin.pre && op->kind == IR_BR
                && j == bb->n_ops - 1 && op->label == hlpin.hdr
                && !(bb_alias && bb_alias[hlpin.hdr] >= 0)) {
                load_to_hl(out, f, hlpin.bound);
            }
            /* `jp` to the immediately-following BB is dead — the
               label is the next instruction. Elide when this is an
               unconditional IR_BR at end of BB targeting the next
               BB in lowering order. */
            if (op->kind == IR_BR && j == bb->n_ops - 1) {
                int tgt = op->label;
                if (bb_alias && tgt >= 0 && tgt < f->n_bbs
                    && bb_alias[tgt] >= 0)
                    tgt = bb_alias[tgt];
                /* Skip against the next BB that actually EMITS code —
                   alias-elided trampolines produce no bytes, and an empty
                   byte-shift-fuse "skip" arm (its SHL hoisted before the
                   branch) also produces none, so falling through lands on the
                   BB after them. */
                int next_emitted = -1;
                for (int k = i + 1; k < f->n_bbs; k++) {
                    if (bb_alias && bb_alias[k] >= 0)
                        continue;
                    if (f->bbs[k].id != tgt
                        && bb_is_empty_shl_arm_to(f, &f->bbs[k], tgt))
                        continue;
                    next_emitted = k;
                    break;
                }
                if (next_emitted >= 0 && tgt == next_emitted) {
                    /* Preheader fall-through into a resident loop: re-home
                       the slot-backed home into E here too (this elided BR is
                       the entry edge). */
                    if (is_region_preheader && L.cur_func_ehome >= 0)
                        home_rehome(out, f);
                    /* HL state unchanged — bb_hl_out captures
                       rs.hl. But an elided fall-through still crosses
                       a BB boundary: spill a dirty slot-backed home (keeping
                       the belief) so the merge/back-edge successor can reload
                       a coherent slot if it doesn't carry. */
                    if (L.cur_func_ehome >= 0 && bb_exit_flush_needed
                        && L.cur_de_byte_home_dirty && L.cur_de_byte_home_vreg >= 0
                        && home_is_slotbacked(f, L.cur_de_byte_home_vreg)
                        && !((is_region_preheader && (L.cur_home_exit_lazy || pre_skip_flush))
                             && L.cur_de_byte_home_vreg == L.cur_func_ehome))
                        home_flush(out, f);
                    else if (L.cur_de_byte_home_vreg >= 0 && L.cur_de_byte_home_dirty
                             && !in_home_region
                             && home_is_slotbacked(f, L.cur_de_byte_home_vreg)
                             && exit_needs_home_slot(f, bb, j, bb_alias, sides, n_sides))
                        home_flush(out, f);
                    continue;
                }
            }

            emit_op_cline(out, op);
            /* Shift-and-test skip list (set by the AND-mask + BR + SHL fused
               fastpath): the leading SHL in the target BB already had its
               `add hl,hl` done by the fused emit, so set cur_skip_shl_add_hl —
               the SHL lowerer drops the redundant `add hl,hl` but still runs
               its spill / cache tail to publish HL to the dst vreg. */
            L.ss_cur_g = L.ss_op_base ? L.ss_op_base[bb->id] + j : -1;
            for (int s = 0; s < L.la.shl_skip_n; s++) {
                if (shl_skip[s].bb_id == bb->id
                    && shl_skip[s].op_idx == j) {
                    if (shl_skip[s].is_bc) {
                        /* Word BC home: `sla c; rl b` in the test BB already
                           shifted it in place, so the SHL emits nothing. */
                        L.la.cur_skip_shl_bc = 1;
                        break;
                    }
                    if (shl_skip[s].is_byte) {
                        /* Byte fuse: `sla <home>` in the test BB already did
                           the shift; gen_shl's byte path emits nothing (in-
                           place) or just republishes the home reg to A. */
                        L.la.cur_skip_shl_byte = 1;
                        break;
                    }
                    hl_about_to_change(shl_skip[s].cache_vreg);
                    /* The skipped SHL consumes its source from HL (the
                       fused add hl,hl already produced it) — a genuine
                       cache hit with no loader call, so record it so the
                       dead-store analysis doesn't treat it as a reload. */
                    ss_note_cache_read(f, shl_skip[s].cache_vreg);
                    L.la.cur_skip_shl_add_hl = 1;
                    break;
                }
            }
            cur_bb = bb;
            cur_op_idx = j;
            park_drop_dead(out, j);
            /* Byte-home lazy-spill. Two cases for the slot-backed home (E/D):
               - A non-DE-clean op may clobber E → spill + drop the belief.
               - A terminating branch to a back-edge / merge target → spill
                 (KEEP the belief) so the slot is coherent for a successor
                 that reloads instead of carrying. A clean op feeding a
                 single-pred forward edge leaves the home resident. */
            /* Preheader of a resident loop: re-home the slot-backed home into
               E before the entry branch, so the header's residency assertion
               holds on the first iteration (the home may only be in its slot
               here — clobbered by post-init DE work like `end = base+len`). */
            if (is_region_preheader && L.cur_func_ehome >= 0
                && (op->kind == IR_BR || op->kind == IR_BR_COND
                    || op->kind == IR_BR_ZERO))
                home_rehome(out, f);
            if (L.cur_de_byte_home_vreg >= 0
                && home_is_slotbacked(f, L.cur_de_byte_home_vreg)) {
                /* A remat address def nobody in this block reads emits nothing. */
                int remat_skipped = op->kind == IR_LD_SYM && L.la.cur_remat_def_dead
                                 && vreg_is_remat(f, op->dst)
                                 && !opt_disabled("de-remat-clean");
                if (!op_de_clean(f, op) && !remat_skipped) {
                    home_clobber(out, f);
                } else if (L.cur_de_byte_home_dirty && bb_exit_flush_needed
                           && (op->kind == IR_BR || op->kind == IR_BR_COND
                               || op->kind == IR_BR_ZERO
                               || (op->kind >= IR_CMP_EQ && op->kind <= IR_CMP_UGE
                                   && (j + 2 == bb->n_ops
                                       || (j + 3 == bb->n_ops
                                           && bb->ops[j + 2].kind == IR_BR))
                                   && (bb->ops[j + 1].kind == IR_BR_ZERO
                                       || bb->ops[j + 1].kind == IR_BR_COND)
                                   && bb->ops[j + 1].src[0] == op->dst))
                           && !((is_region_preheader && (L.cur_home_exit_lazy || pre_skip_flush))
                                && L.cur_de_byte_home_vreg == L.cur_func_ehome)) {
                    home_flush(out, f);   /* keep belief */
                } else if (L.cur_de_byte_home_dirty && !in_home_region
                           && exit_needs_home_slot(f, bb, j, bb_alias, sides, n_sides)) {
                    home_flush(out, f);   /* keep belief */
                }
            }
            /* Static lazy-spill: tag the store/reload hooks with this op's
               global index so pass 1 records against it and pass 2's
               verdict (ss_store_dead) is read for it. */
            L.ss_cur_g = L.ss_op_base ? L.ss_op_base[bb->id] + j : -1;
            if (verify_on > 0 || clob_verify_on > 0 || home_slot_verify_enabled()) {
                verify_len = 0;   /* capture this op's emitted asm */
                verify_nlines = 0;
                belief_line[0] = belief_line[1] = belief_line[2] = belief_line[3] = 0;
                clob_snap_hl = L.rs.hl; clob_snap_de = L.rs.de;   /* rs.* at op entry */
                clob_snap_bc = L.rs.bc; clob_snap_a  = L.rs.a;
            }
            home_slot_verify_mark_defs(f, op);
            g_def_vreg = -1;
            unsigned de_epoch0 = g_de_epoch;
            /* A constant or an address goes to dst without reading it, perhaps into
               another register than the one that holds the old value: no register
               holds dst any more. */
            if ((op->kind == IR_LD_IMM || op->kind == IR_LD_SYM || op->kind == IR_LD_STR
                 || op->kind == IR_LEA)
                && op->dst >= 0 && !vreg_is_remat(f, op->dst)) {
                if (L.rs.hl == op->dst) L.rs.hl = -1;
                if (L.rs.de == op->dst) L.rs.de = -1;
                if (L.rs.bc == op->dst) L.rs.bc = -1;
                if (L.rs.a == op->dst) L.rs.a = -1;
                if (L.rs.dehl == op->dst) L.rs.dehl = -1;
            }
            if (op->kind == IR_RET && op->imm == IR_RET_UNREACH) {
                rc = 0;     /* never reached: no epilogue, no ret */
            } else if (op->kind == IR_RET) {
                rc = lower_ret(out, f, op);
            } else {
                op_in_flight = op;
                rc = lower_op(out, f, op);
                op_in_flight = NULL;
            }
            /* The op committed a new value for dst in HL, DE still names dst
               and nothing has set DE since: DE holds the OLD value (the op, or
               an earlier one, read dst as an operand through DE). */
            if (rc == 0 && op->dst >= 0 && op->dst < f->n_vregs
                && g_def_vreg == op->dst && L.rs.de == op->dst
                && g_de_epoch == g_def_epoch
                && !vreg_is_pr_de(f, op->dst))
                invalidate_de_cache();
            /* The op put a new value for the word home in DE: the home is resident
               and its slot is stale, whichever path wrote it. Without this a loop
               entry reloads DE from the old slot (`i &= 7; while (i--)`). */
            if (rc == 0 && g_hc.home_is_word && op->dst >= 0
                && op->dst == g_hc.func_whome && L.rs.de == op->dst
                && g_de_epoch != de_epoch0) {
                byte_home_note(op->dst);
                L.cur_de_byte_home_dirty = 1;
            }
            if (verify_on > 0 || clob_verify_on > 0 || home_slot_verify_enabled()) {
                verify_buf[verify_len] = 0;
                ir_verify_op(f, op, verify_buf);
            }
            /* [call-split] A def of a call-split value OUTSIDE its BC span
               writes the slot (its canonical home) but does NOT update BC, so a
               BC belief left over from the span now LIES (holds the pre-def
               value). Drop it so a later out-of-span read reloads from the
               coherent slot. (In-span defs don't occur — selection requires the
               span read-only — but the ir_home_at guard makes this a no-op there,
               where BC legitimately holds the value.) */
            {
                int dd[8]; int nd = ir_op_defs(op, dd, 8);
                for (int k = 0; k < nd; k++) {
                    int dv = dd[k];
                    if (dv >= 0 && dv < f->n_vregs
                        && (f->vregs[dv].flags & IR_VREG_CALL_SPLIT)
                        && L.rs.bc == dv && ir_home_at(f, dv) != IR_PR_BC)
                        invalidate_bc_cache();
                }
            }
            L.ss_cur_g = -1;
            if (rc != 0) goto cleanup_err;
            {
                const Op *bo = (L.la.cur_skip_next_op && j + L.la.cur_skip_next_op < bb->n_ops)
                             ? &bb->ops[j + L.la.cur_skip_next_op] : op;
                if (bo->kind == IR_BR_ZERO || bo->kind == IR_BR_COND) {
                    if (n_sides < SIDES_MAX) {
                        sides[n_sides].tgt = bo->label;
                        sides[n_sides].addr = L.cur_hl_addr_off;
                        sides[n_sides].hl = L.rs.hl;
                        sides[n_sides].a = L.rs.a;
                        sides[n_sides].bc = L.rs.bc;
                        sides[n_sides].de = L.rs.de;
                        sides[n_sides].home = L.cur_de_byte_home_vreg;
                        sides[n_sides].hlm_sym = L.hlm_on ? L.hlm_sym : NULL;
                        sides[n_sides].hlm_off = L.hlm_off;
                        n_sides++;
                    } else sides_over = 1;
                }
            }
            if (L.la.cur_skip_next_op) {
                j += L.la.cur_skip_next_op == 2 ? 2 : 1;  /* the fastpath consumed op[i+1] (the branch), or two ops (tos-pair) */
            }
        }
        /* Fall-through exit (BB ends without a branch — control falls into
           the next BB): if a back-edge/merge successor needs a coherent slot
           and the home is dirty, spill it now (after the last op, before the
           implicit edge). Branch-ending BBs already flushed before the
           branch in the dispatch above. */
        if (L.cur_func_ehome >= 0 && bb_exit_flush_needed && L.cur_de_byte_home_dirty
            && L.cur_de_byte_home_vreg >= 0
            && home_is_slotbacked(f, L.cur_de_byte_home_vreg)
            && !((is_region_preheader && (L.cur_home_exit_lazy || pre_skip_flush))
                 && L.cur_de_byte_home_vreg == L.cur_func_ehome)) {
            int lastk = bb->n_ops ? bb->ops[bb->n_ops - 1].kind : IR_NOP;
            if (lastk != IR_BR && lastk != IR_BR_COND
                && lastk != IR_BR_ZERO && lastk != IR_RET
                && lastk != IR_SWITCH)
                home_flush(out, f);
        }
        /* Record the home's exit residency for successors' carry decision:
           the slot-backed home is in E/D here iff the belief still holds it,
           plus whether its slot is stale (dirty) so successors inherit it. */
        L.bb_byte_out[bb->id] =
            (L.cur_func_ehome >= 0 && L.cur_de_byte_home_vreg == L.cur_func_ehome
             && (!sides_over || in_home_region))
            ? L.cur_de_byte_home_vreg : -1;
        if (L.bb_byte_out_dirty)
            L.bb_byte_out_dirty[bb->id] =
                (L.bb_byte_out[bb->id] >= 0 && L.cur_de_byte_home_dirty) ? 1 : 0;
        bb_hl_out[bb->id] = L.rs.hl;
        int sides_checked = !opt_disabled("side-exit-carry");
        for (int k = 0; k < n_sides; k++) {
            int what = 0;
            if (sides_checked
                && (sides[k].addr != L.cur_hl_addr_off || sides[k].hl != L.rs.hl
                    || sides[k].a != L.rs.a || sides[k].bc != L.rs.bc
                    || sides[k].de != L.rs.de))
                what |= EDGE_REGS;
            if (L.hlm_on && (sides[k].hlm_sym != L.hlm_sym
                             || sides[k].hlm_off != L.hlm_off))
                what |= EDGE_HLM;
            if (L.bb_byte_out[bb->id] >= 0 && sides[k].home != L.bb_byte_out[bb->id])
                what |= EDGE_HOME;
            if (!what) continue;
            unsafe_edge_add(bb->id, sides[k].tgt, what);
            if (bb_alias && sides[k].tgt >= 0 && sides[k].tgt < f->n_bbs
                && bb_alias[sides[k].tgt] >= 0)
                unsafe_edge_add(bb->id, bb_alias[sides[k].tgt], what);
        }
        if (sides_over && sides_checked) {  /* too many exits to track: carry nothing */
            bb_hl_out[bb->id] = -1;
            side_over_blk = 1;
        }
        if (L.bb_hlm_sym) {
            L.bb_hlm_sym[bb->id] = (L.hlm_on && !sides_over) ? L.hlm_sym : NULL;
            L.bb_hlm_off[bb->id] = L.hlm_off;
        }
        if (bb_bc_out) bb_bc_out[bb->id] = side_over_blk ? -1 : L.rs.bc;
        if (bb_de_out) bb_de_out[bb->id] = (!side_over_blk) ? L.rs.de : -1;
        if (bb_hl_addr_out) bb_hl_addr_out[bb->id] = side_over_blk ? -1 : L.cur_hl_addr_off;
        /* A holds a known byte here only if a byte compare (cp/or a) left it —
           word compares and calls clear rs.a. So rs.a captures A-preservation
           to the (branch) terminator; successors inherit it. */
        if (L.bb_a_out) L.bb_a_out[bb->id] = side_over_blk ? -1 : L.rs.a;
        bb_pending_out[bb->id] = L.pending_spill_v;
        bb_lowered[bb->id] = 1;
    }

    rec_end(f);
    free(bb_bc_out);
    free(bb_de_out);
    free(bb_hl_addr_out);
    return 0;

cleanup_err:
    /* Caller (ir_lower_func) owns the bb_* arrays and ir_free_liveness. */
    free(bb_bc_out);
    free(bb_de_out);
    free(bb_hl_addr_out);
    rec_reset();
    return -1;
}

/* Can byte operand `v` be applied to A without touching HL? An immediate, a byte
   register home, or (frame-pointer mode) a frame slot read through IX/IY. */
static int rmw_operand_hl_free(const Func *f, int v)
{
    if (v < 0 || v >= f->n_vregs) return 0;
    if (g_hc.remat_def && g_hc.remat_def[v] && g_hc.remat_def[v]->kind == IR_LD_IMM)
        return 1;
    if (byte_remat_of(f, v)) return 0;
    if (byte_home_phys(f, v) != IR_PR_NONE) return 1;
    if (f->vregs[v].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE)) return 0;
    return fp_active(f) && fp_offset_fits(slot_ix_off(f, v));
}

/* Is the byte loaded into `vreg` (global `sym`+`off`) combined by a short chain
   of byte ALU ops that touch no HL and then stored straight back to the same
   byte? `start` is the first op of the chain. Then the whole read-modify-write
   goes through HL: `ld hl,g` / `ld a,(hl)` ... `ld (hl),a`. */
static int rmw_chain_to_store(const Func *f, const BB *bb, int start, int vreg,
                              SYMBOL *sym, int off)
{
    if (!bb || start < 0 || opt_disabled("rmw-hl")) return 0;
    int cur = vreg;
    for (int k = start; k < bb->n_ops && k < start + 4; k++) {
        const Op *o = &bb->ops[k];
        if (o->kind == IR_ST_MEM && o->mem.kind == IR_MEM_SYM && o->mem.sym == sym
            && o->mem.offset == off && o->src[0] == cur && !o->mem.volatile_
            && !o->mem.bank_fn && k > start)
            return find_unique_use(f, vreg) != NULL;
        int step = (o->kind == IR_INC || o->kind == IR_DEC)
                   && !opt_disabled("rmw-hl-step");
        int alu = step || (o->kind == IR_AND || o->kind == IR_OR || o->kind == IR_XOR
                   || o->kind == IR_ADD || o->kind == IR_SUB);
        if (!alu || o->dst < 0 || f->vregs[o->dst].width != 1) return 0;
        int comm = (o->kind != IR_SUB);
        int other;
        if (step) {
            if (o->src[0] != cur) return 0;
            if (!find_unique_use(f, o->dst)) return 0;   /* the result is also tested */
            other = -1;
        } else if (o->src[0] == cur) other = o->src[1];
        else if (comm && o->src[1] == cur) other = o->src[0];
        else return 0;
        if (other >= 0 && !rmw_operand_hl_free(f, other)) return 0;
        if (find_unique_use(f, cur) != o) return 0;
        cur = o->dst;
    }
    return 0;
}

static void emit_byte_remat_to_a(FILE *out, const Op *o)
{
    if (o->kind == IR_LD_IMM) {
        emit(out, "ld\ta,%d", (int)(o->imm & 0xff));
    } else {
        char s[SYMREF_BUFSZ];
        byte_remat_symstr(s, sizeof s, o);
        /* A read-modify-write of this global: go through HL, which the store
           back then reuses. */
        if (o->kind == IR_LD_MEM && o->mem.kind == IR_MEM_SYM && cur_lazy_func
            && cur_bb && cur_op_idx >= 0
            && rmw_chain_to_store(cur_lazy_func, cur_bb, cur_op_idx, o->dst,
                                  o->mem.sym, o->mem.offset)) {
            hl_about_to_change(-1);
            emit(out, "ld\thl,%s", s);
            emit(out, "ld\ta,(hl)");
            L.hla_on = 1; L.hla_sym = o->mem.sym; L.hla_off = o->mem.offset;
            return;
        }
        emit(out, "ld\ta,(%s)", s);
    }
}
/* Return true only when every observed use of v is as a width-1 argument to a
   stacked-argument call. The byte rematerialisation below has no slot to fall
   back to, so even one non-call consumer must keep the normal definition. */
static int byte_call_only_sdccdecl(const Func *f, int v)
{
    int seen = 0;
    for (int b = 0; b < f->n_bbs; b++)
        for (int j = 0; j < f->bbs[b].n_ops; j++) {
            const Op *op = &f->bbs[b].ops[j];
            int uses[128];
            int nu = ir_op_uses(op, uses, 128), has_v = 0;
            for (int k = 0; k < nu; k++)
                if (uses[k] == v) { has_v = 1; break; }
            if (!has_v) continue;
            if (op->kind != IR_CALL || !op->call) return 0;
            if (!(op->call->flags & SDCCDECL)
                && (opt_disabled("byte-const-smallc")
                    || (op->call->flags & (FASTCALL | SDCCCALL1))
                    || op->call->abi == IR_ABI_FASTCALL))
                return 0;
            int is_byte_arg = 0;
            for (int i = 0; i < op->call->n_args; i++)
                if (op->call->args[i] == v && f->vregs[v].width == 1) {
                    is_byte_arg = 1;
                    break;
                }
            if (!is_byte_arg) return 0;
            seen = 1;
        }
    return seen;
}

/* Find a constant immediate whose low byte is unchanged by this vreg's
   single-def conversion/copy chain. Only pure width conversions and MOVs are
   transparent; any computed or multiply-defined value stays slot-backed. */
static const Op *byte_imm_origin(const Func *f, int v, int depth)
{
    if (v < 0 || v >= f->n_vregs || depth >= 8) return NULL;
    /* Every link must be an ordinary value. In particular, do not bypass an
       address-taken local whose slot may have been changed through an alias,
       or a volatile value whose read must remain observable. Checking only
       the final call-argument vreg misses these flags on copy/conversion
       intermediates. */
    if (f->vregs[v].flags & (IR_VREG_ADDR_TAKEN | IR_VREG_VOLATILE))
        return NULL;
    const Op *def = NULL;
    int ndef = 0;
    for (int b = 0; b < f->n_bbs; b++)
        for (int j = 0; j < f->bbs[b].n_ops; j++) {
            const Op *op = &f->bbs[b].ops[j];
            int defs[8];
            int nd = ir_op_defs(op, defs, 8);
            for (int k = 0; k < nd; k++)
                if (defs[k] == v) { def = op; ndef++; }
        }
    if (ndef != 1 || !def || def->dst != v) return NULL;
    if (def->kind == IR_LD_IMM) return def;
    if (def->kind == IR_MOV || def->kind == IR_CONV_TRUNC
        || def->kind == IR_CONV_ZX || def->kind == IR_CONV_SX)
        return byte_imm_origin(f, def->src[0], depth + 1);
    return NULL;
}

/* Does f call itself? Its own calls were built for the convention it was
   declared with, so that convention cannot change under them. */
static int func_calls_itself(const Func *f)
{
    for (int b = 0; b < f->n_bbs; b++)
        for (int j = 0; j < f->bbs[b].n_ops; j++) {
            const Op *o = &f->bbs[b].ops[j];
            if (o->kind == IR_CALL && o->call && o->call->target == f->fn) return 1;
        }
    return 0;
}

/* Does the render open (after any IX frame setup) by pushing both register
   arguments, DE and HL? */
static int fc1_entry_pushes_both(FILE *fp)
{
    char ln[256];
    int de = 0, hl = 0, n = 0;
    rewind(fp);
    while (n < 2 && fgets(ln, sizeof ln, fp)) {
        if (ln[0] != '\t' || !strncmp(ln, "\tC_LINE", 7)) continue;
        if (!strcmp(ln, "\tpush\tix\n") || !strcmp(ln, "\tld\tix,0\n")
            || !strcmp(ln, "\tadd\tix,sp\n")) continue;    /* an IX frame first */
        if (!strcmp(ln, "\tpush\tde\n")) de = 1;
        else if (!strcmp(ln, "\tpush\thl\n")) hl = 1;
        else break;
        n++;
    }
    return de && hl;
}

/* [fastcall1-backout] __z88dk_fastcall(1) applied automatically (ADR 0155) pays only when the callee keeps
   at least one argument where it arrives; when both end up in frame slots the two pushes merely move from
   caller to callee. Every caller comes after the definition (auto_fastcall requires no earlier use), so
   render the body both ways and keep the stack form, clearing the symbol's flags for the callers to come,
   unless the register form is no slower than the stack form plus one push and pop per call (by estimate;
   under --opt-code-size, no bigger plus their bytes at each call site). A function that calls itself, or is
   compiled with -debug (its parameter records use the declared layout), keeps the convention it was given. */
int ir_lower_func_fc1(FILE *out, Func *f)
{
    fold_fn_has_asm = 0;
    for (int b = 0; f && b < f->n_bbs; b++)
        for (int o = 0; o < f->bbs[b].n_ops; o++)
            if (f->bbs[b].ops[o].kind == IR_ASM) fold_fn_has_asm = 1;
    SYMBOL *fn = f ? f->fn : NULL;
    if (!fn || !fn->auto_fc1 || !(f->flags & FASTCALL1) || c_debug_adb_defc
        || opt_disabled("fastcall1-backout") || func_calls_itself(f))
        return ir_lower_func_flip(out, f);
    Func *st = ir_clone_func(f);
    FILE *a = tmpfile(), *b = st ? tmpfile() : NULL;
    if (!st || !a || !b) {
        if (st) ir_free_cloned_func(st);
        if (a) fclose(a);
        if (b) fclose(b);
        return ir_lower_func_flip(out, f);
    }
    st->flags &= ~(FASTCALL | FASTCALL1);
    int rcb = ir_lower_func_flip(b, st);
    warning_mute_push();
    int rca = ir_lower_func_flip(a, f);
    warning_mute_pop();
    int keep_stack = 0;
    if (rca == 0 && rcb == 0) {
        int k = ticks_kind(), fb = 0;
        if (c_opt_code_size) {
            long calls = use_calls(fn->name);
            keep_stack = render_size(a) > render_size(b) + 2 * (calls > 0 ? calls : 1);
        } else {
            /* What a call saves at worst: the second push and the caller's
               cleanup of four bytes (`add sp,4` on the Rabbits and gbz80, two
               `pop bc` elsewhere), less the `pop de` that stages the first
               argument and, for a byte second parameter, the `ld h,0` the
               register form needs and a push does not. */
            long cleanup = (IS_RABBIT() || IS_GBZ80())
                ? ticks_for_src(k, "add\tsp,4", 0, &fb)
                : 2 * ticks_for_src(k, "pop\tbc", 0, &fb);
            long allow = ticks_for_src(k, "push\thl", 0, &fb) + cleanup
                       - ticks_for_src(k, "pop\tde", 0, &fb);
            int hv = ir_fastcall_arg_vreg(f);
            if (hv >= 0 && f->vregs[hv].width == 1)
                allow -= ticks_for_src(k, "ld\th,0", 0, &fb);
            /* The register form mostly saves once per call, at entry, while
               what it costs inside a loop is paid every trip: score a loop of
               unknown length at 256 trips, as callee_cost_put does, not 32
               (intbench r6k crc16_ccitt: 35 cycles saved per call, 1 lost per
               byte, 1024 bytes). */
            long sv_trips = rt_unknown_trips;
            rt_unknown_trips = 256;
            long ta = render_ticks(a, f), tb = render_ticks(b, st);
            rt_unknown_trips = sv_trips;
            /* The estimate counts every exit path in full, so it undercounts a
               shared teardown against the stack form's pops at each `ret`.
               When the entry pushes both arguments anyway, the register form
               must be clearly faster to stay. */
            keep_stack = ta > 0 && tb > 0
                && (ta > tb + allow || (fc1_entry_pushes_both(a) && ta + allow >= tb));
        }
        if (getenv("IR_FC1_LOG"))
            fprintf(stderr, "FC1-BACKOUT %s fc1=%ld/%ldB stack=%ld/%ldB keep_stack=%d\n",
                    ir_sym_name(fn), render_ticks(a, f), render_size(a),
                    render_ticks(b, st), render_size(b), keep_stack);
    } else if (rca != 0 && rcb == 0) {
        keep_stack = 1;
    }
    FILE *src = keep_stack ? b : a;
    if (keep_stack) {
        fn->flags &= ~(FASTCALL | FASTCALL1);
        if (fn->ctype) fn->ctype->flags &= ~(FASTCALL | FASTCALL1);
        f->flags = st->flags;
        f->frame_size = st->frame_size;
        if (st->n_vregs == f->n_vregs && st->vreg_spill_slot && f->vreg_spill_slot)
            memcpy(f->vreg_spill_slot, st->vreg_spill_slot, (size_t)f->n_vregs * sizeof(int));
        fprintf(out, "; __z88dk_fastcall(1) backed out: both arguments stay on the stack\n");
    }
    record_callee_cost(src, f);
    rewind(src);
    char ch[4096]; size_t n;
    while ((n = fread(ch, 1, sizeof ch, src)) > 0) fwrite(ch, 1, n, out);
    fclose(a); fclose(b);
    ir_free_cloned_func(st);
    return keep_stack ? rcb : rca;
}
