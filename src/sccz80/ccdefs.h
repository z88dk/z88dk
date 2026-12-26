/*
 *      Small C+ Compiler
 *
 *      The master header file
 *      Includes everything else!!!
 *
 *      $Id: ccdefs.h,v 1.5 2016-08-26 05:44:47 aralbrec Exp $
 */


#ifndef CCDEFS_H
#define CCDEFS_H

#include <sys/types.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <math.h>

#if defined(Z88DK_TEST_ZDOUBLE_FLOAT)
typedef float zdouble;
#elif defined(Z88DK_TEST_ZDOUBLE_DOUBLE)
typedef double zdouble;
#else
typedef long double zdouble;
#endif

#include "define.h"

/*
 * 	Now the fix for HP-UX
 *	Darn short filename filesystems!
 */

#ifdef hpux
#define FILENAME_LEN 1024
#else
#define FILENAME_LEN FILENAME_MAX
#endif


/*
 *      Now some system files for good luck
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/*
 *      Prototypes
 */

extern void     callfunction(SYMBOL *ptr, Type *func_ptr_call_type);
extern int      in_discarded_call_argument(void);


/* cdbfile.c */
extern void     debug_write_module(void);
extern void     debug_write_symbol(SYMBOL *sym);
extern int      debug_size_pending(Type *type);
extern void     debug_write_type(Type *type);
extern void     debug_write_enum(Type *type);
extern char    *debug_enum_key(const char *tag);

#include "codegen.h"

extern void gen_comment(const char *comment);
extern void gen_file_header(void);
extern void gen_file_footer(void);
extern void gen_switch_section(const char *section_name);


extern void gen_store_to_tos(Kind typeobj);
extern void gen_conv_uint2char(void);
extern void gen_conv_sint2char(void);
extern void gen_conv_to_bool_int(void);
extern void gen_conv_to_bool_long(void);
extern void gen_conv_to_bool_cptr(void);
extern void gen_conv_to_bool_llong(void);
extern void gen_conv_to_bool_decimal(Kind from);
/* A char conversion may replace a trailing complement or negation.
   Clear this when the operand was discarded and is no longer the tail. */
extern int narrow_byte_unop;
extern void gen_conv_uint2long(void);
extern void gen_conv_sint2long(void);
extern void gen_conv_carry2int(void);
extern void gen_call(int nargs_count, const char *name, SYMBOL *sym);

extern void gen_intrinsic_in(SYMBOL *sym);
extern void gen_intrinsic_out(SYMBOL *sym);

extern void gen_swap_float(Kind float_type);
extern void gen_pop_frame(void);
extern void gen_push_frame(void);
extern void gen_push_float(Kind typeToPush);
extern void gen_push_primary(LVALUE *lval);

extern int zinterruptoffset(void);
extern void gen_interrupt_enter(SYMBOL *func);
extern void gen_interrupt_leave(SYMBOL *func);

extern void gen_critical_enter(void);
extern void gen_critical_leave(void);
extern void gen_shortcall(Type *functype, int rst, int value);
extern void gen_bankedcall(SYMBOL *sym);
extern void gen_hl_call(Type *functype, int module, int address);
extern void gen_emit_line(int);

extern void gen_load_indirect(LVALUE *lval);
extern void gen_load_static(SYMBOL *sym);
extern void gen_store_static(SYMBOL *sym);
extern void gen_load_constant_as_float(double value, Kind to, unsigned char isunsigned);
extern void gen_leave_function(Kind save,char type);
extern int gen_push_function_argument(Kind expr, Type *type, int push_sdccchar);
extern void gen_switch_preamble(Kind kind);
extern void gen_switch_case(Kind kind, int64_t value, int label);
extern void gen_switch_postamble(Kind kind);
extern void gen_switch_byte_guard(int label);
extern void gen_jp_label(int label, int end_of_scope);
extern void gen_save_pointer(LVALUE *lval);

extern int gen_restore_frame_after_call(int offset, Kind save, int saveaf, int usebc);

extern void opjump(char *cc, int label, int end_of_scope);
extern void testjump(LVALUE *,int label);
extern void zerojump(void (*oper)(LVALUE *,int), int label, LVALUE *lval);

extern void zadd_const(LVALUE *lval, int64_t value);
extern void zadd(LVALUE *);
extern void zsub(LVALUE *);
extern void mult(LVALUE *);
extern void mult_const(LVALUE *lval, int64_t value);
extern int mult_dconst(LVALUE *lval, double value, int isrhs);
extern void zdiv(LVALUE *);
extern void zdiv_const(LVALUE *lval, int64_t value);
extern int zdiv_dconst(LVALUE *lval, double value, int isrhs);
extern void zmod(LVALUE *);
extern void zmod_const(LVALUE *lval, int64_t value);
extern void zor(LVALUE *);
extern void zor_const(LVALUE *lval, int64_t value);
extern void zxor(LVALUE *);
extern void zxor_const(LVALUE *lval, int64_t value);
/* 8-bit byte shift when the high byte is dead. A count of 1 may
   still be the GF xor. A closed shift of 1..7 is plain adds. */
extern void clear_uchar_shift1(void);
extern int  uchar_shift_const(int64_t *v);
extern int  fold_heir8_const(int64_t *v);
/* Frontier of bigconst_queue across a discarded parse.
   flags is allocated when n > 0. Exactly one of restore or keep frees it. */
struct bigconst_mark {
    int n;
    void *tail;
    unsigned char *flags;
};
extern void bigconst_mark_save(struct bigconst_mark *m);
extern void bigconst_mark_restore(struct bigconst_mark *m);
extern void bigconst_mark_keep(struct bigconst_mark *m);
/* Reduction-order events for one shift-xor operand. Grouping emits none. */
#define SXOP_ADD  1
#define SXOP_SUB  2
#define SXOP_MUL  3
#define SXOP_DIV  4
#define SXOP_MOD  5
#define SXOP_SHL  6
#define SXOP_SHR  7
#define SXOP_AND  8
#define SXOP_OR   9
#define SXOP_XOR  10
#define SXOP_EQ   11
#define SXOP_NE   12
#define SXOP_LT   13
#define SXOP_GT   14
#define SXOP_LE   15
#define SXOP_GE   16
#define SXOP_LAND 17
#define SXOP_LOR  18
extern int  sx_rec_enter(void);
extern void sx_rec_leave(void);
extern int  sx_ev_mark(void);
extern void sx_ev_ident(const char *name);
extern void sx_ev_const(int64_t val, const char *spell, int nspell, int at);
/* 1: the line was stored, or it would not fit and must not be
   printed yet. The caller does not print it. is_err counts toward
   errcnt when the line is printed. */
extern int  sx_diag_hold(const char *text, int col, int is_err);
/* 1: the caller must not print. A same-line miss replays. */
extern int  sx_diag_overflow(void);
extern void sx_diag_check(void);
extern void sx_diag_flush(void);
extern void sx_ev_unary(int op);
extern void sx_ev_bin(int op);
extern void sx_ev_index(void);
extern void sx_ev_member(int arrow, const char *name);
extern void sx_ev_poison(void);
extern void note_uchar_shift1(const LVALUE *src, char *stage_load, int zsp_load,
                              char *stage_after, int zsp_after, int op_lo, int op_hi,
                              int ev_base, int ev_end);
extern int  take_uchar_shift_plain(const LVALUE *src, char *stage_load, int zsp_load,
                                   int n, int op_lo, int op_hi, LVALUE *lval);
extern void zand(LVALUE *);
extern void zand_const(LVALUE *lval, int64_t value);
extern void asr(LVALUE *);
extern void asr_const(LVALUE *lval, int64_t value);
extern void asl(LVALUE *);
extern void asl_const(LVALUE *lval, int64_t value);
extern void lneg(LVALUE *);
extern void neg(LVALUE *);
extern void com(LVALUE *);
extern void inc(LVALUE *);
extern void dec(LVALUE *);
extern void zeq(LVALUE *);
extern void zeq_const(LVALUE *m, int64_t value);
extern void eq0(LVALUE *,int label);
extern void zne(LVALUE *);
extern void zne_const(LVALUE *, int64_t value);
extern void zlt(LVALUE *);
extern void zlt_const(LVALUE *, int64_t value);
extern void zle(LVALUE *);
extern void zle_const(LVALUE *, int64_t value);
extern void zgt(LVALUE *);
extern void zgt_const(LVALUE *, int64_t value);
extern void zge(LVALUE *);
extern void zge_const(LVALUE *, int64_t value);
extern void dummy(LVALUE *);


extern void copy_to_stack(char *label, int stack_offset,  int size);
/* Known-size automatic aggregate. Scalar leaves may be run-time expressions. */
extern int nc_auto_fixed(Type *type);
extern void nc_auto_begin(SYMBOL *sym);
extern void nc_auto_end(void);
extern void copy_to_extern(const char *src, const char *dest, int size);
extern void gen_builtin_strcpy(void); 
extern void gen_builtin_strchr(int32_t c); 
extern void gen_builtin_memset(int32_t c, int32_t s);
extern void gen_builtin_memcpy(int32_t src, int32_t n);
extern void gen_address(SYMBOL *ptr);

extern void zconvert_to_long(Kind from, unsigned char fromunsigned);
extern void zconvert_to_llong(Kind from, unsigned char fromunsigned);


/* const.c */
extern int        constant(LVALUE *lval);


extern int        storeq(int length, unsigned char *queue,int32_t *val);
extern int        qstr(double *val);
/* 1 after a narrow string, 2 after a wide string. */
extern int        literal_elem_size(void);
/* Set while an expression parses L"...". Cleared by the caller.
   wide_ptr_cast_expr_set records whether the expression value is a
   wide string converted by a pointer or array cast. */
extern void       wide_lit_expr_reset(void);
extern int        wide_lit_expr_seen(void);
extern void       wide_ptr_cast_expr_set(int seen);
extern int        wide_ptr_cast_expr_seen(void);
extern void       stowlit(int value, int size);
extern unsigned char litchar(void);
extern void       size_of(LVALUE *lval);
extern int        generic_selection(LVALUE *lval);
extern void       offset_of(LVALUE *lval);
extern void       load_fixed(LVALUE *lval);
extern void       load_double_into_fa(LVALUE *lval);
extern void       load_llong_into_acc(zdouble val);
extern void       load_llong_bits_into_acc_exact(uint64_t val);
extern void       write_constant_queue(void);
extern void       indicate_constant_written(int litlab);

extern void       dofloat(enum maths_mode mode, double raw, unsigned char fa[]);
extern void       note_hex_constant(const LVALUE *lval);
extern int        take_hex_constant(int *sign, int *exp, uint64_t *sig);
extern void       apply_hex_constant(LVALUE *lval);
extern void       hex_pack(enum maths_mode mode, int sign, uint64_t sig, int exp, unsigned char fa[]);
#include "data.h"

/* declinit.c */
extern int        initials(const char *dropname, Type *type);
extern int        str_init(Type *tag);
extern void       emit_implicit_func(SYMBOL *sym);

extern void       array_free(array *arr);
extern size_t     array_len(array *arr);
extern void       array_add(array *arr, void *elem);
extern void      *array_get_byindex(array *arr, int index);
extern Type      *find_tag(const char *name);
extern void       tag_leave_block(int block);
extern void       adopt_param_tag_scope(int body_block);
extern Type      *find_tag_field(Type *tag, const char *fieldname, int *bias);
extern Type      *parse_expr_type(void);
extern Type      *parse_abstract_type(int closer);
extern int        cast_spec_is_object(void);
extern void       diagnose_incomplete_array_cast(Type *type);
extern Type      *default_function(const char *name);
extern Type      *default_function_with_type(const char *name, Type *return_type);
extern Type     *asm_function(const char *name);
extern Type      *make_pointer(Type *base_type);
extern Type      *dodeclare(enum storage_type storage);
extern int        declare_local(int local_static, int permit_storage);
extern void       implicit_func(void);
extern void       declare_func_kr(void);
extern int        ispointer(Type *type);
extern void       type_describe(Type *type, UT_string *output);
extern int        type_matches(Type *t1, Type *t2);
extern int        type_matches_pointer(Type *t1, Type *t2);
extern void       parse_addressmod(void);
extern namespace *get_namespace(const char *name);
extern void       check_pointer_namespace(Type *lhs, Type *rhs);
extern int        isutype(Type *type);

/* error.c */
extern int        endst(void);
extern void       illname(char *sname);
extern void       multidef(const char *sname);
extern void       needtoken(char *str);
extern void       needchar(char c);
extern void       needlval(void);
extern void       warningfmt(const char *category,const char *fmt, ...);
extern void       debug(int num,char *str,...);
extern void       errorfmt(const char *fmt, int fatal, ...);
extern void       parse_warning_option(const char *value);

/* expr.c */
extern Kind       expression(int *con, zdouble *val, Type **type);
extern Kind       expression_exact(int *con, zdouble *val, uint64_t *ival,
                                   int *ival_valid, Type **type);
extern int        heir1(LVALUE *lval);
extern int        heira(LVALUE *lval);


/* goto.c */
extern GOTO_TAB *gotoq; /* Pointer for gotoq */
extern SYMBOL  *dolabel(void);
extern SYMBOL  *findgoto(char *sname);
extern void     dogoto(void);
extern void     goto_cleanup(void);

#include "io.h"
extern void     discardbuffer(t_buffer *buf);

/* lex.c */
extern int      streq(char str1[], char str2[]);
extern int      astreq(char *str1, char *str2);
extern int      match(char *lit);
extern int      cmatch(char lit);
extern int      acmatch(char lit);
extern int      rmatch2(char* lit);
extern int      rcmatch(char lit);
extern int      amatch(char *lit);
extern int      swallow(char *lit);
extern int      checkws(void);



/* main.c */
extern void     ccabort(void);
extern void     dumplits(int size, int pr_label, int queueptr, int queuelab, unsigned char *queue);
extern int      dumpzero(int size, int count);
extern void     openin(void);
extern void     newfile(void);
extern void     doinclude(void);
extern void     refuse_include_output(const char *name);
extern void     endinclude(void);
extern void     closeout(void);
extern void     WriteDefined(char *sname, int value);

extern int      c_notaltreg;
extern int      c_cline_directive;
extern int      c_cpu;
extern int      c_params_offset;
extern int      c_fp_mantissa_bytes;
extern int      c_fp_exponent_bias;
extern int      c_old_diagnostic_fmt;


#include "misc.h"

/* plunge.c */
extern int      skim(char *opstr, void (*testfuncz)(LVALUE* lval, int label), void (*testfuncq)(int label), int dropval, int endval, int (*heir)(LVALUE* lval), LVALUE *lval);
extern void     dropout(int k, void (*testfuncz)(LVALUE* lval, int label), void (*testfuncq)(int label), int exit1, LVALUE *lval);
extern int      plnge1(int (*heir)(LVALUE* lval), LVALUE *lval);
extern void     plnge2a(int (*heir)(LVALUE* lval), LVALUE *lval, LVALUE *lval2, void (*oper)(LVALUE *lval), void (*doper)(LVALUE *lval), void (*constoper)(LVALUE *lval, int64_t constval), int (*dconstoper)(LVALUE *lval, double const_val, int isrhs));
extern void     plnge2b(int (*heir)(LVALUE* lval), LVALUE *lval, LVALUE *lval2, void (*oper)(LVALUE *lval));
extern void     load_constant(LVALUE *lval);
extern zdouble  fold_bool_const(zdouble value, uint64_t *bits, int update_bits, int *valid);

/* cpp_invoke.c */
extern void     cpp_add_arg(const char *arg);
extern FILE    *cpp_open(const char *cpp_exe, const char *input_file);
extern int      cpp_close(FILE *fp);

/* preproc.c */
extern void     junk(void);
extern char     ch(void);
extern char     nch(void);
extern char     gch(void);
extern void     clear(void);
extern char     inbyte(void);
extern void     vinline(void);
extern void     preprocess(void);
extern void     check_if_nest(void);
extern void     addmac(void);
extern void     delmac(void);
extern void     defmac(char *text);
extern void     set_temporary_input(FILE *temp);
extern void     restore_input(void);
extern void     push_buffer_fp(FILE *fp);
extern void     pop_buffer_fp(void);
extern void     line_spec_begin(void);
extern void     line_spec_accept(void);
extern void     line_spec_reject(void);
extern void     line_spec_copy(void);

/* primary.c */
extern int      primary(LVALUE *lval);
extern uint64_t signed_div_mod(int is_mod, int64_t left, int64_t right);
extern zdouble  calc(Kind left_kind, zdouble left, void (*oper)(LVALUE *), Kind right_kind, zdouble right, int is16bit);
extern zdouble  calcun(Kind left_kind, zdouble left, void (*oper)(LVALUE *), Kind right_kind, zdouble right);
extern int      intcheck(LVALUE *lval, LVALUE *lval2);
extern void     force(Kind to, Kind from, char to_sign, char from_sign, int lconst, int dest_isbool);
extern int      widen_if_float(LVALUE *lval, LVALUE *lval2, int operator_is_commutative);
extern void     widenintegers(LVALUE *lval, LVALUE *lval2);
extern void     set_common_integer(LVALUE *dest, const Type *a, const Type *b);
extern void     common_integer(const Type *a, const Type *b, int *width, int *is_unsigned);
extern int      dbltest(LVALUE *lval, LVALUE *lval2);
extern void     result(LVALUE *lval, LVALUE *lval2);
extern void     prestep(LVALUE *lval, int n, void (*step)(LVALUE *lval));
extern void     poststep(int k, LVALUE *lval, int n, void (*step)(LVALUE *lval), void (*unstep)(LVALUE *lval));
extern void     smartpush(LVALUE *lval, char *before);
extern void     smartstore(LVALUE *lval);
extern void     rvaluest(LVALUE *lval);
extern void     rvalue(LVALUE *lval);
extern int      test(int label, int parens);
extern int      constexpr(double *val, Kind *valtype, int flag);
extern int      constexpr_term(double *val, Kind *valtype);
extern int      constexpr_exact(double *val, uint64_t *ival, int *ival_valid,
                                Kind *valtype, int flag, int *isunsigned);
extern void     set_unary_minus(int on);
/* Warnings for one integer token at lptr. extra_minus is how many
   unary minuses heira would already have counted. Does not emit code
   and does not keep the source position. */
extern void     diagnose_integer_token(int extra_minus);
extern void     cscale(Type *type, int *val);
extern int      docast(LVALUE *lval,LVALUE *dest_lval);
extern void     NormaliseIntegerConstant(LVALUE *lval);
extern void     convert_int_to_double(char type, char zunsign);
extern int      ulvalue(LVALUE *lval);
extern int      check_lastop_was_testjump(LVALUE *lval);
extern int      check_range(LVALUE *lval, int32_t min_value, int32_t max_value) ;
extern void     check_assign_range(Type *type, double const_value);

/* stmt.c */
extern int      statement(void);
extern void     gen_leave_function(Kind save,char type);
extern void     doasm(void);
extern void     dopragma(void);
extern void     doasmfunc(char wantbr);


/* sym.c */
extern SYMBOL  *findstc(char *sname);
extern SYMBOL  *findglb(const char *sname);
extern SYMBOL  *findloc(char *sname);
extern SYMBOL  *addglb(char *sname, Type *type, enum ident_type id, Kind kind, int value, enum storage_type storage);
extern SYMBOL  *addloc(char *sname, Type *type, enum ident_type id, Kind kind, int where);

/* while.c */
extern void     add_loop_name(SYMBOL *sym);
extern void     clear_loop_names(void);
extern void     addwhile(WHILE_TAB *ptr);
extern void     delwhile(void);
extern WHILE_TAB *readwhile(WHILE_TAB *ptr);
extern WHILE_TAB *find_loop_name(SYMBOL *sym);
#endif
