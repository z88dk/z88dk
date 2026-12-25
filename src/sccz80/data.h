/* data.c */
extern char amivers[];
extern char titlec[];
extern char Banner[];
extern char Version[];
extern SYMBOL *symtab;
extern SYMBOL *loctab;
extern SYMBOL *locptr;
extern int glbcnt;
extern WHILE_TAB *wqueue;
extern WHILE_TAB *wqptr;
extern unsigned char *litq;
extern unsigned char *glbq;
extern unsigned char *tempq;
extern int gltptr;
extern int litptr;
extern char macq[];
extern int macptr;
extern char *stage;
extern char *stagenext;
extern char *stagelast;
extern SW_TAB *swnext;
extern SW_TAB *swend;
extern char line[];
extern char mline[];
extern int lptr;
extern int mptr;
extern char Filename[];
extern char include_name[];
extern int need_floatpack;
extern int ncomp;
extern int stackargs;
extern int  c_default_unsigned;
extern int nxtlab;
extern int glblab;
extern int litlab;
extern int Zsp;
extern int ncmp;
extern int paren_nest;    /* parentheses currently open */
extern int call_nest;     /* calls currently open */
/* Non-zero while an unsigned-char cast operand is parsed, so an add
   inside it can see the cast before docast. Another cast clears it
   for its operand. Saved, cleared and restored around an operand
   that reads the full int. */
extern int c_uchar_cast;
/* paren_nest saved when that cast was entered. The close scan
   compares the current parenthesis depth with this. */
extern int c_uchar_cast_paren;
/* call_nest saved when that cast was entered. The close scan
   requires the current call depth to match. */
extern int c_uchar_cast_call;
/* Non-zero only around the right-hand load of a cast-add candidate.
   That load omits ld h,0. */
extern int c_skip_uchar_extend;
/* Set by that load when ld h,0 was omitted. plnge2b copies it to
   choose the 8-bit add, then clears it. */
extern int c_skipped_uchar_extend;
/* Non-zero while an expression is parsed that is returned as unsigned
   char, or stored with plain = into unsigned char. The high byte is
   dead. A cast uses c_uchar_cast instead. Compound assignment clears
   this: the promoted value is read before the store truncates. A test,
   a compare, a shift count, a divisor, a decimal operand, or another
   cast also clears it: those reads need the full int. */
extern int c_trunc_uchar;
/* paren_nest saved when that return or store was entered. */
extern int c_trunc_uchar_paren;
/* call_nest saved when that return or store was entered. */
extern int c_trunc_uchar_call;
/* Non-zero while a call argument is parsed. Taking the short shift-xor
   rewinds the source pointer and drops text the argument copy echoes.
   The argument keeps the 16-bit form. */
extern int c_shiftxor_hold;
/* Non-zero while a shift count is folded and the code is discarded.
   Diagnostics, the next source line, and a new symbol stay out. */
extern int c_fold_hold;
/* Non-zero while a cast or sizeof looks ahead at a type-name.
   A rejected look-ahead must not diagnose or abort. spec_errs
   counts those suppressed errors so the type is not kept. */
extern int spec_quiet;
extern int spec_errs;
/* Loads of a volatile object. A subscript index is its own expression,
   so the element lvalue records a change in this count. */
extern int c_vol_loads;
/* Non-zero while one static-address +/- operand is parsed.
   A + or - at that level belongs to the address. Parentheses and
   the arms of ?: clear it, so a + inside them stays in the operand. */
extern int c_addroff_term;
extern int stmt_nest;     /* statement recursion */
extern int unary_nest;    /* cast and unary recursion */
extern int errcnt;
extern int c_errstop;
extern int eof;
extern int c_intermix_ccode;
extern int cmode;
extern int declared;
extern int lastst;
extern int lineno;
extern int infunc;

extern int c_verbose;
extern int c_c1mode;      /* skip popen-ucpp; treat input as preprocessed */
extern char *c_cpp_exe;   /* preprocessor binary to spawn (when !c_c1mode) */
extern int input_is_pipe; /* input came from popen; reap with cpp_close */
extern FILE *input;
extern FILE *output;
extern FILE *inpt2;
extern FILE *saveout;
extern SYMBOL *currfn;

extern int debuglevel;
extern int c_assembler_type;
extern int c_double_strings;
extern int c_standard_escapecodes;
extern uint32_t scanf_format_option;
extern uint64_t printf_format_option;
#define BUFFER_FPS_MAX 200
extern FILE * buffer_fps[];
extern int buffer_fps_num;
extern struct parser_stack *pstack;
extern int c_use_r2l_calling_convention;
extern char *c_home_section;
extern char *c_init_section;
extern char *c_code_section;
extern char *c_bss_section;
extern char *c_data_section;
extern char *c_rodata_section;
extern void free_section_names(void);
extern int c_disable_builtins;
extern uint32_t c_speed_optimisation;
extern int c_fp_size;
extern int c_fp_fudge_offset;
extern enum maths_mode c_maths_mode;
extern int c_banked_style;
