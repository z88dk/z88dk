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
#include "tokeniser.h"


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

extern Node    *callfunction(SYMBOL *ptr, Type *func_ptr_call_type);
extern int      fabs_inline_ok(Kind kind, int half);
extern int64_t  fp32_sign_mask(void);


/* cdbfile.c */
extern int      c_fn_local_statics;
extern int      c_debug_adb_defc;   /* -debug: emit sdcc-compatible cdb */
extern void     debug_write_module(void);
extern void     debug_write_symbol(SYMBOL *sym);
extern int      debug_size_pending(Type *type);
extern void     debug_write_type(Type *type);
extern void     debug_write_enum(Type *type);
extern char    *debug_enum_key(const char *tag);
/* Emit a stack local/param cdb record with an explicit frame-base offset.
   Used post-lowering (ir_lower_to_output) so the ,B,1,d offset reflects the
   backend's real slot placement, not the front-end nominal offset. */
extern void     debug_write_local_at(const char *fn_name, SYMBOL *sym, int offset);

#include "codegen.h"

extern void gen_comment(const char *comment);
extern void gen_file_header(void);
extern void gen_file_footer(void);
extern void gen_switch_section(const char *section_name);





extern int zinterruptoffset(SYMBOL *sym);

extern void gen_emit_line(int);






extern void copy_to_extern(const char *src, const char *dest, int size);



/* const.c */
extern int        constant(LVALUE *lval);


extern int        storeq(int length, unsigned char *queue,int32_t *val);
extern int        lit_label(int offs);
extern int        lit_base(int label);
extern void       write_literals(void);
extern char      *intern_section(const char *name);
extern int        qstr(double *val, int *esize);
extern void       stowlit(int value, int size);
extern void       size_of(LVALUE *lval);
extern Type       *expression_type(LVALUE *lv, int is_lvalue);
extern void       count_of(LVALUE *lval);
extern int        generic_selection(LVALUE *lval);
extern void       generic_selection_span(int *after_end);
extern int        ext_check(const char *name, const char *group, const char *what);
extern int        ext_rejected(const char *group);
extern void       offset_of(LVALUE *lval);
extern void       types_compatible_p(LVALUE *lval);
extern void       write_constant_queue(void);
extern void       indicate_constant_written(int litlab);
extern int        ir_pool_litlab_llong(zdouble dval);
extern int        ir_pool_litlab_llong_exact(uint64_t value);
extern int        ir_pool_litlab_double(zdouble value);

extern void       dofloat(enum maths_mode mode, double raw, unsigned char fa[]);
#include "data.h"

/* declinit.c */
extern int        initials(const char *dropname, Type *type, Node **out_init);
extern int        str_init(Type *tag, array **out_list);
extern void       check_struct_compat(Type *to, Type *from, const char *what);

extern array     *array_init(void (*destructor)(void *));
extern void       array_free(array *arr);
extern size_t     array_len(array *arr);
extern void       array_add(array *arr, void *elem);
extern void array_del_byindex(array *arr, int index);
extern void array_insert(array *arr, int index, void *elem);
extern void      *array_get_byindex(array *arr, int index);
extern void       array_set_byindex(array *arr, int index, void *elem);
extern Type      *find_tag(const char *name);
extern Type      *find_tag_field(Type *tag, const char *fieldname);
extern Type      *parse_expr_type(void);
extern int compound_literal_ahead(void);
extern void       diagnose_incomplete_array_cast(Type *type);
extern int        scan_trailing_storage(void);
extern int        decl_strip_storage;
extern int        param_scope_depth;
extern Node      *dostaticassert(void);
extern int        attr_present(void);
extern Node      *declare_auto_local(void);
extern int        ast_needs_runtime(Node *n);
extern int        ast_has_side_effects(Node *n);
extern int        ast_reads_sym(Node *n, SYMBOL *sym);
extern Node      *ast_clone(Node *n);
extern int        init_nonconst;
extern array     *hoist_take(void);
extern void       hoist_set(array *a);
extern SYMBOL    *declare_compound_literal(Type *type, int is_static);
extern SYMBOL    *declare_temp_local(Type *type);
extern int        primary_complit(LVALUE *lval, SYMBOL *sym);
extern void       attr_skip_parens(void);
extern void       attr_parse_pending(void);
extern void       attr_clear_pending(void);
extern void       attr_set_noreturn(void);
extern void attr_set_inline(void);
extern void defer_begin(void);
extern void defer_end(SYMBOL *sym);
extern void defer_flush(void);
extern void use_prescan(FILE *fp);
extern int  use_scan_done(void);
extern int  use_total(const char *name);
extern int  use_calls(const char *name);
extern int  use_asm(const char *name);
extern Type      *default_function(const char *name);
extern Type      *default_function_with_type(const char *name, Type *return_type);
extern Type     *asm_function(const char *name);
extern Type      *make_pointer(Type *base_type);
extern Type      *make_array(Type *base_type, int32_t len);
extern Type      *dodeclare(enum storage_type storage);
extern void       check_tentative_definitions(void);
extern Node      *declare_local(int local_static, int leading);
extern int        decl_implicit_int;
extern int        implicit_int_declarator(void);
extern int        decl_header_mode, decl_header_simple;
extern SYMBOL    *decl_header_sym;
extern void       declare_func_kr(void);
extern int        ispointer(Type *type);
extern void       type_describe(Type *type, UT_string *output);
extern void       flags_describe(Type *type, int32_t flags, UT_string *output);
extern int        type_matches(Type *t1, Type *t2);
extern int        type_matches_pointer(Type *t1, Type *t2);
extern int        generic_same_type(Type *a, Type *b);
extern void       parse_addressmod(void);
extern namespace *get_namespace(const char *name);
extern void       check_pointer_namespace(Type *lhs, Type *rhs);
extern void       check_pointer_conversion(const char *what, Type *to, Type *from);
extern void       check_pointer_initialiser(Type *to, Type *from, Node *value);
extern int        isutype(Type *type);

/* error.c */
extern int        endst(void);
extern void       illname(char *sname);
extern void       multidef(const char *sname);
extern void       needtoken(char *str);
extern void       needchar(char c);
extern void       needlval(void);
extern void       warningfmt(const char *category,const char *fmt, ...);
extern void       warningfmt_at(const char *category, const char *file, int line, const char *fmt, ...);
extern void       warning_mute_push(void);
extern void       warning_mute_pop(void);
extern void       debug(int num,char *str,...);
extern void       errorfmt(const char *fmt, int fatal, ...);
extern void       errorfmt_at(const char *file, int line, int fatal, const char *fmt, ...);
extern void       parse_warning_option(const char *value);

/* cpp_invoke.c */
extern void       cpp_add_arg(const char *arg);
extern FILE      *cpp_open(const char *cpp_exe, const char *input_file);
extern int        cpp_close(FILE *fp);

/* expr.c */
extern struct nodepair *expression(int *con, zdouble *val, Type **type);
extern struct nodepair *comma_expression(int *con, zdouble *val, Type **type);
extern int        heir1(LVALUE *lval);
extern int        heira(LVALUE *lval);


/* goto.c */
extern GOTO_TAB *gotoq; /* Pointer for gotoq */
extern Node     *dolabel(void);
extern Node     *dogoto(void);
extern void      goto_cleanup(void);

#include "io.h"

/* lex.c */
extern int      streq(char str1[], char str2[]);
extern int      astreq(char *str1, char *str2);
extern int      match(char *lit);
extern int      cmatch(char lit);
extern int      acmatch(char lit);
extern int      rmatch2(char* lit);
extern int      rcmatch(char lit);
extern int      amatch(char *lit);
extern int      swallow(int kw_id);
extern const char *get_current_section(void);
extern void     emit_static_data(char *text, size_t len);
extern void     set_current_section(const char *section_name);
extern int      checkws(void);



/* main.c */
extern void     ccabort(void);
extern void     dumplits(int size, const char *section, int queueptr, int queuelab, unsigned char *queue);
extern int      dumpzero(int size, int count);
extern void     openin(void);
extern void     newfile(void);
extern void     closeout(void);
extern void     WriteDefined(char *sname, int value);

extern int      c_notaltreg;
extern int      c_cline_directive;
extern int      c_cpu;
extern int      c_params_offset;
extern int      c_fp_mantissa_bytes;
extern int      c_fp_exponent_bias;
extern int      c_old_diagnostic_fmt;
extern int      c_ast_print;
extern int      c_ast_print_types;


#include "misc.h"

/* ast_code.c */
extern void     ast_normalize_types(Node *node);

/* ast_opt.c */
extern Node    *ast_fold_constants(Node *node);
extern Node    *ast_simplify_algebraic(Node *node);
extern Node    *ast_strength_reduce(Node *node);
extern Node    *ast_compoundify_assign(Node *node);
extern Node    *ast_const_propagate(Node *node);
extern Node    *ast_dead_code(Node *node);
extern int      ast_stmt_exits(Node *node);
extern Node    *ast_thread_jumps(Node *node);
extern Node    *ast_cse(Node *node);
extern Node    *ast_cse_synthesize(Node *node);
extern Node    *ast_licm(Node *node);
extern Node    *ast_dse(Node *node);
extern Node    *ast_demote_unused_poststep(Node *node);
extern Node    *ast_loop_reverse(Node *node);
extern Node    *ast_trunc_push(Node *node);
extern Node    *ast_typecheck(Node *node);
extern Node    *ast_opt_run(Node *node);
extern int      extract_pow2(int64_t v, int *shift);
extern int      is_side_effect_free(Node *node);

/* node.c */
extern Node    *ast_decl(SYMBOL *sym, Node *declvar);
extern Node    *ast_undecl(SYMBOL *sym);
extern Node    *ast_function_call(int ast_type, SYMBOL *sym, Type *func_type, array *args);
extern Node    *ast_local_var(SYMBOL *sym, const char *name);
extern Node    *ast_global_var(SYMBOL *sym, const char *name);
extern Node    *ast_conditional(Node *cond, Node *then, Node *nelse);
extern Node    *ast_binop(int ast_type, Node *left, Node *right);
extern Node    *ast_uop(int ast_type, Node *op);
extern Node    *ast_return(Node *retval, Type *desired_return_type);
extern Node    *ast_compound(array *nodes);
extern Node    *ast_label(int label, const char *slabel);
extern Node    *ast_jump(int label, const char *slabel);
extern Node    *ast_literal(Type *type, zdouble value);
extern Node    *ast_literal_int(Type *type, uint64_t value);
extern Node    *ast_str_lit(int offs);
extern Node    *ast_critical(Node *node);
extern Node    *ast_loop_countdown(Node *init, Node *body, int exit_label, int step_label, int width8);
extern Node    *ast_preserve_bc(Node *child);
extern Node    *ast_init_static(const char *labelname, int size);
extern Node    *ast_init_list(array *elems);
extern Node    *ast_asm(const char *text);
extern Node    *ast_switch(Type *sw_type, Node *sw_Expr, Node *case_code, array *cases, int default_label, int exit_label);
extern Node    *ast_switch_case(Type *sw_type, Node *sw_value, int label);
extern Node    *ast_cast(Type *to, Node *node);
extern Node    *ast_to_bool(Node *node);
extern void     print_ast(UT_string *output, Node *node);

/* plunge.c */
extern int      skim(TokenKind tk_op, int (*heir)(LVALUE* lval), LVALUE *lval);
extern void     dropout(int k, int is_or, int exit1, LVALUE *lval);
extern int      plnge1(int (*heir)(LVALUE* lval), LVALUE *lval);
extern void     plnge2a(int (*heir)(LVALUE* lval), LVALUE *lval, LVALUE *lval2, int ast_type);
extern void     plnge2b(int (*heir)(LVALUE* lval), LVALUE *lval, LVALUE *lval2, int ast_type);

/* preproc.c */
extern void     junk(void);
extern char     ch(void);
extern char     nch(void);
extern char     gch(void);
extern void     clear(void);
extern char     inbyte(void);
extern void     vinline(void);
extern void     preprocess(void);
extern void     cache_source_line(int n, const char *text);
extern const char *get_source_line(const char *filename, int n);

/* primary.c */
extern int      primary(LVALUE *lval);
extern int      intcheck(LVALUE *lval, LVALUE *lval2);
extern int      widen_if_float(LVALUE *lval, LVALUE *lval2);
extern void     widenintegers(LVALUE *lval, LVALUE *lval2);
extern int      dbltest(LVALUE *lval, LVALUE *lval2);
extern void     result(LVALUE *lval, LVALUE *lval2);
extern int      is_far_address(Node *addr);
extern int      needs_split_update(LVALUE *lval);
extern Type    *make_pointer_at(Type *type, Node *addr);
extern Node    *near_to_far(Type *to, Type *from, Node *value);
extern Node    *split_address(Node **addr, Node **again);
extern Node    *run_first(Node *first, Node *e);
extern void     prestep(LVALUE *lval, int ast_type);
extern void     poststep(int k, LVALUE *lval, int ast_type);
extern void     store(LVALUE *lval);
extern void     diagnose_const_modify(LVALUE *lval);
extern int      const_object_lvalue(LVALUE *lval);
extern void     rvalue(LVALUE *lval);
extern void     rvalue_updated(LVALUE *lval);
extern struct nodepair *test(int label, int parens);
/* What a constant expression is worth: see constexpr_value() */
enum { CONST_NONE, CONST_NUMBER, CONST_ADDRESS };
typedef struct {
    SYMBOL     *sym;            /* an address: the symbol, or NULL for a string literal */
    int32_t     off;            /* and the offset, or the place in the string pool */
    int         litlab;         /* the label of that part of the pool */
    zdouble     val;            /* a number */
    uint64_t    ival;
    long double exact;
    Kind        kind;
    char        decimal_only;   /* a number that only `exact` holds in full */
    Node       *tree;           /* as parsed, and its type */
    Type       *type;
} ConstValue;
extern int      constexpr_value(ConstValue *out);
extern int      wide_string_mismatch(Type *type, Node *value);
extern int      constexpr(double *val, Kind *valtype, int flag);
extern int      constexpr_z(zdouble *val, Kind *valtype, int flag);
extern int      constexpr_z_exact(zdouble *val, uint64_t *ival, Kind *valtype,
                                  int flag, long double *exactval);
extern int      ast_eval_decimal_exact(Node *node, long double *value);
extern void     cscale(Type *type, int *val);
extern int      docast(LVALUE *lval,LVALUE *dest_lval);
extern int      ulvalue(LVALUE *lval);
extern void     check_assign_range(Type *type, double const_value);

/* stmt.c */
extern struct nodepair *statement(void);
extern Node    *doasm(int file_scope);
extern void     dopragma(void);
extern Node    *doasmfunc(char wantbr);


/* sym.c */
extern SYMBOL  *findstc(char *sname);
extern void     stc_declare(const char *sname, SYMBOL *sym);
extern void     stc_reset(void);
extern int      stc_mark(void);
extern struct scope_names *stc_take(int mark, struct scope_names *into);
extern void     stc_give(const struct scope_names *names);
extern int      stc_shadows(const char *sname, int level);
extern int      stc_named(const char *sname);
extern SYMBOL  *stc_new_symbol(const char *sname, Type *type, enum ident_type id, Kind kind, int is_tag);
extern SYMBOL  *stc_find_tag(const char *sname, int here);
extern SYMBOL  *stc_find_here(const char *sname);
extern SYMBOL  *find_visible(const char *sname);
extern SYMBOL  *find_const_object(const char *name);
extern int      primary_keep_object;
extern SYMBOL  *findglb(const char *sname);
extern SYMBOL  *findloc(char *sname);
extern SYMBOL  *addglb(char *sname, Type *type, enum ident_type id, Kind kind, int value, enum storage_type storage);
extern SYMBOL  *addloc(char *sname, Type *type, enum ident_type id, Kind kind, int where);
extern void     sym_undecl_frame(array *arr, SYMBOL *target, int need_undecl);
extern void     sym_leave_scope(SYMBOL *from);



/* while.c */
extern void     addwhile(WHILE_TAB *ptr);
extern void     delwhile(void);
extern WHILE_TAB *readwhile(WHILE_TAB *ptr);
#endif
