/*
 * ir_alloc.h — register allocator over {HL, DE, BC} for the IR pipeline.
 *
 * Per IR_DESIGN.md. Assigns each vreg a PhysReg rather than always
 * spilling:
 *   - IR_PR_HL / IR_PR_DE / IR_PR_BC: int-class vreg in this pair.
 *   - IR_PR_DEHL: long vreg occupying both DE and HL.
 *   - IR_PR_A:    byte vreg in the accumulator.
 *   - IR_PR_SPILL: vreg gets a frame slot.
 */

#ifndef IR_ALLOC_H
#define IR_ALLOC_H

#include "ir.h"

/* Populate f->vreg_to_phys for every vreg. Requires that liveness has
   already been computed (ir_compute_liveness). Idempotent — safe to
   call multiple times on the same Func. */
void ir_alloc(Func *f);

/* The word DE-home pick can only be judged by the render: if no resident
   region forms, the lowerer REJECTS it and the allocator reverts its own plan
   from a snapshot it never hands out. Call _done either way to release it. */
int  ir_alloc_word_home_picked(void);
void ir_alloc_word_home_reject(Func *f);
void ir_alloc_word_home_done(void);
/* Restored tenants that share a pair with a home placed after the pick. */
int  ir_alloc_word_home_clashes(int *out, int max);

/* [home-demote] Drop v to a frame slot after the render proved its register
   home unrealizable, clearing the flags that would suppress the slot. Returns
   0 if v is out of range. The lowerer reports the vreg; the plan is edited
   here. Pair it with ir_alloc_veto_add so a re-arbitration offers the freed
   register to the next candidate. */
int ir_alloc_demote_home(Func *f, int v);
int ir_byte_park_pick(Func *f, const int *use, const int *wr, char *parked, int fp);
int ir_remat_imm_word(const Func *f, int v);
int ir_hl_arg_const(const Func *f, const Op *use, int v);

/* [home-rearb] The lowerer proved a register home unrealizable: veto the value
   so a re-run of ir_alloc offers its register to the next candidate instead of
   leaving it unused. Reset per function. */
void ir_alloc_veto_reset(void);
/* A narrowed countdown counter that won no register takes E where DE is free
   (call after the word-home pick is confirmed or rejected). Returns the vreg
   it gave E, or -1. */
int  ir_alloc_counter_e_home(Func *f);
void ir_alloc_de_veto(int on);
void ir_alloc_veto_add(int vreg);
void ir_alloc_de_param_veto(const Func *f, int vreg);
void ir_alloc_de_acc_veto(const Func *f, int vreg);
void ir_alloc_de_acc_veto_clear(const Func *f);
void ir_alloc_de_localptr_veto_all(const Func *f);
void ir_alloc_de_veto_state_reset(void);

/* Does v need a frame slot backing its home? THE allocation answer, and the
   only one — ir_slots asks this instead of re-deriving the rules, and the
   lowerer's lazy-spill asks ir_home_reg_is_slotbacked for the register half of
   it. A register home does not by itself mean "no slot": a clobberable home is
   spilled and reloaded around the ops that clobber it, and a call-split value
   keeps its slot as its canonical home outside the split span. */
int ir_home_requires_slot(const Func *f, int v);
/* A byte may be homed in B or C across blocks, two at once, on the Z80 family.
   `--opt-disable=byte-bc-home` restores the one single-block C home. */
int ir_bcbyte_homes_enabled(void);
int ir_bcbyte_homes_enabled_f(const Func *f);
int ir_cd_b_shape(const Func *f, int v);
void ir_alloc_counter_e_skip(int v);   /* this vreg is not offered E (-1 = none) */
int ir_bc_split_c_free(const Func *f);

/* Where is v homed at flat op index g? Pass g < 0 for no ambient point. This
   is the POINT query and the only one that honours the home interval. */
PhysReg ir_home_at_op(const Func *f, int v, int g);

/* Is v EVER homed in a register? The whole-function question; ignores the
   interval on purpose. Use it for scans, never for a decision at a point. */
PhysReg ir_home_assigned(const Func *f, int v);

/* Is v's home window narrower than the whole function? */
int  ir_home_is_ranged(const Func *f, int v);
int  ir_home_covers_live_range(const Func *f, int v);
/* Clamp [*lo,*hi] to the part of it v's home window covers. */
void ir_home_window(const Func *f, int v, int *lo, int *hi);
/* The raw window bounds, for a diagnostic that prints them. -1 when absent. */
int  ir_home_lo_of(const Func *f, int v);
int  ir_home_hi_of(const Func *f, int v);

/* Is a byte/word home in this register clobberable, so that it needs a backing
   slot the lowerer can lazy-spill to? E and D are (DE is scratch); C and B are
   not (the no-clobber envelope keeps them resident for the whole function). */
int ir_home_reg_is_slotbacked(PhysReg pr);

/* True when IY can home a value in this function (CPU has it, not reserved). */
int ir_iy_home_available(const Func *f);

/* Byte store through the address the previous op made, kept in HL (no park, no slot). */
int ir_st_byte_keeps_hl(const Func *f, const BB *bb, int j);

#endif /* IR_ALLOC_H */
