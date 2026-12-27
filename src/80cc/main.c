/*
 *      Small C+ Compiler -
 *
 *      Main() part
 *
 */

#include "../config.h"
#include "ccdefs.h"
#include "tokeniser.h"
#include "ir_match.h"   /* ir_match_disable for --opt-disable=pattern: */
void txt_prescan(FILE *fp);

#if defined(__MSDOS__) && defined(__TURBOC__)
extern unsigned _stklen = 8192U; /* Default stack size 4096 bytes is too small. */
#endif

static char   *c_output_extension = "asm";
static char   *c_output_file = NULL;
       int     c_debug_adb_defc = 0;
       char    c_debug_entry_points = 0;
int     c_banked_style = BANKED_STYLE_REGULAR;


static int      gargc; /* global copies of command line args */
static char   **gargv;
static int      filenum; /* next argument to be used */

UT_string       *debug2_utstr;

static Type *type_double4 = &(Type){ KIND_DOUBLE, 4, 0, .len=1 }; 
static Type *type_double8 = &(Type){ KIND_DOUBLE, 8, 0, .len=1 }; 

char Filenorig[FILENAME_LEN + 1];


int c_notaltreg; /* No alternate registers */
/* Inert — tokeniser handles escapes per the C standard
   unconditionally. Retained as an accepted option for backwards
   command-line compatibility. */
int c_standard_escapecodes = 0;
int c_disable_builtins = 0;
int c_cline_directive = 0;
int c_cpu = CPU_Z80;
int c_params_offset = 2;
int c_old_diagnostic_fmt = 0;
/* Function codegen runs through the IR pipeline (ir_build → ir_lower);
   the legacy emit-while-parsing path and the AST walker are both gone. */
int c_ast_print = 0;         /* 1 = print the AST per function and skip codegen */
int c_ast_print_types = 0;   /* 1 = decorate print_ast output with type info */
char *c_zcc_opt = "zcc_opt.def";

/* Settings for genmath + math48 */
int c_fp_mantissa_bytes = 5;
int c_fp_exponent_bias = 128;
int c_fp_fudge_offset = 0;    // Fudge offset for z88math - it starts pickup from FA+1
int c_fp_size = 6;

enum maths_mode c_maths_mode = MATHS_Z80;

uint32_t c_opt_disable = 0;

char *c_rodata_section = "rodata_compiler";
char *c_data_section = "data_compiler";
char *c_bss_section = "bss_compiler";
char *c_code_section = "code_compiler";
char *c_init_section = "code_crt_init";
char *c_home_section = "code_home";

#include "option.h"



static void dumpsymdebug(void);
static void dumpfns(void);

/* inline, _Noreturn and _Alignas are specifiers that may come before or after
   the storage class. They are read here, ahead of the declaration, because
   parsing the parameters would clear them. */
static void top_level_specifiers(void)
{
    for (;;) {
        if (swallow(KW_NORETURN))
            attr_set_noreturn();
        else if (swallow(KW_ALIGNAS))
            attr_skip_parens();
        else if (swallow(KW_INLINE))
            attr_set_inline();
        else
            break;
        attr_parse_pending();
    }
}
static void write_fp_format(void);
static void dumpvars(void);
static void parse(void);
static void errsummary(void);
static char *nextarg(int n, char *s, int size);
static void setup_sym(void);
static void info(void);
static void openout(void);
static void cpp_pass_std_version(void);

static void SetWarning(option *arg, char* val);
static void SetDefine(option *arg, char *val);
static void SetUndefine(option *arg, char *val);
static void SetIncludePath(option *arg, char *val);
static void DispInfo(option *arg, char *val);
static void opt_disable(option *arg, char *val);
static void opt_reserve_ix(option *arg, char *val);
static void opt_std(option *arg, char *val);
static void opt_reject(option *arg, char *val);
static void opt_code_speed_inert(option *arg, char *val);
static void atexit_deallocate(void);


static option  sccz80_opts[] = {
    { 'v', "verbose", OPT_BOOL, "Be verbose", &c_verbose, NULL, 0 },
    { 'h', "help", OPT_FUNCTION|OPT_BOOL, "Show this help page", NULL, DispInfo, 0 },
    { 'o', "output", OPT_STRING, "Set the output filename", &c_output_file, NULL, 0 },
    { 0, "", OPT_HEADER, "CPU Targetting:", NULL, NULL, 0 },
    { 0, "m8080", OPT_ASSIGN|OPT_INT, "Generate output for the i8080", &c_cpu, NULL, CPU_8080 },
    { 0, "m8085", OPT_ASSIGN|OPT_INT, "Generate output for the i8085", &c_cpu, NULL, CPU_8085 },
    { 0, "mez80_z80", OPT_ASSIGN|OPT_INT, "Generate output for the ez80 in z80 mode", &c_cpu, NULL, CPU_EZ80_Z80 },
    { 0, "mz80", OPT_ASSIGN|OPT_INT, "Generate output for the z80", &c_cpu, NULL, CPU_Z80 },
    { 0, "mz80n", OPT_ASSIGN|OPT_INT, "Generate output for the z80n", &c_cpu, NULL, CPU_Z80N },
    { 0, "mz180", OPT_ASSIGN|OPT_INT, "Generate output for the z180", &c_cpu, NULL, CPU_Z180 },
    { 0, "mr2ka", OPT_ASSIGN|OPT_INT, "Generate output for the Rabbit 2000A", &c_cpu, NULL, CPU_R2KA },
    { 0, "mr3k", OPT_ASSIGN|OPT_INT, "Generate output for the Rabbit 3000", &c_cpu, NULL, CPU_R3K },
    { 0, "mr4k", OPT_ASSIGN|OPT_INT, "Generate output for the Rabbit 4000", &c_cpu, NULL, CPU_R4K },
    { 0, "mr6k", OPT_ASSIGN|OPT_INT, "Generate output for the Rabbit 6000", &c_cpu, NULL, CPU_R4K|CPU_R6K },
    { 0, "mgbz80", OPT_ASSIGN|OPT_INT, "Generate output for the Gameboy CPU", &c_cpu, NULL, CPU_GBZ80 },
    { 0, "mkc160", OPT_ASSIGN|OPT_INT, "Generate output for the KC160", &c_cpu, NULL, CPU_KC160 },
    { 0, "mr800", OPT_ASSIGN|OPT_INT, "Generate output for the R800", &c_cpu, NULL, CPU_R800 },
    { 0, "mvm1", OPT_ASSIGN|OPT_INT, "Generate output for the KR580VM1", &c_cpu, NULL, CPU_KR580VM1 },
    { 0, "", OPT_HEADER, "Language options", NULL, NULL, 0 },
    { 0, "unsigned", OPT_BOOL, "Make all types unsigned", &c_default_unsigned, NULL, 0 },
    { 0, "std", OPT_FUNCTION|OPT_STRING|OPT_DOUBLE_DASH, "=<standard> The C standard: c89, c99, c11, c17, c23, c2y: The default is c23", NULL, opt_std, 0 },
    { 0, "no-c23", OPT_BOOL_FALSE|OPT_DOUBLE_DASH, "Treat bool, static_assert, constexpr, true, false, nullptr and digit separators as plain identifiers/errors (older code)", &c_c23, NULL, 0 },
    { 0, "reject", OPT_FUNCTION|OPT_STRING|OPT_DOUBLE_DASH, "=<list> Reject named language features (comma-separated) that are accepted by default. A name is one feature (case-ranges, elvis, hex-float, countof, octal-prefix, delimited-escapes, utf8-identifiers, kr-definition, empty-parameter-list, implicit-int) or a group: gnu (GNU extensions), c23, c2y, removed-in-c23 (features removed in C23 but still accepted with a warning). `all` rejects every one. The error says which name to pass.", NULL, opt_reject, 0 },


    { 0, "", OPT_HEADER, "Code generation options", NULL, NULL, 0 },
    { 0, "disable-builtins", OPT_BOOL|OPT_DOUBLE_DASH, "Disable builtin functions",&c_disable_builtins, NULL, 0},
    { 0, "params-offset", OPT_INT, "=<num> Base offset for the function parameters (default: 2)",&c_params_offset,NULL, 0},
    { 0, "banked-style=regular", OPT_ASSIGN|OPT_INT, "Use regular banked calling style", &c_banked_style, NULL, BANKED_STYLE_REGULAR },
    { 0, "banked-style=ti", OPT_ASSIGN|OPT_INT, "Use ticalc banked calling style", &c_banked_style, NULL, BANKED_STYLE_TICALC },
    
    { 0, "", OPT_HEADER, "Floating point options", NULL, NULL, 0 },
    { 0, "math-z88", OPT_ASSIGN|OPT_INT, "(deprecated) Make FP constants match z88", &c_maths_mode, NULL, MATHS_Z88 },
    { 0, "fp-exponent-bias", OPT_INT, "=<num> FP exponent bias (default: 128)", &c_fp_exponent_bias, NULL, 0 },
    { 0, "fp-mantissa-size", OPT_INT, "=<num> FP mantissa size (default: 5 bytes)", &c_fp_mantissa_bytes, NULL, 0 },
    { 0, "fp-mode=z80", OPT_ASSIGN|OPT_INT, "Use 48 bit doubles", &c_maths_mode, NULL, MATHS_Z80 },
    { 0, "fp-mode=ieee", OPT_ASSIGN|OPT_INT, "Use 32 bit IEEE doubles", &c_maths_mode, NULL, MATHS_IEEE },
    { 0, "fp-mode=mbf32", OPT_ASSIGN|OPT_INT, "Use 32 bit Microsoft Binary format", &c_maths_mode, NULL, MATHS_MBFS },
    { 0, "fp-mode=mbf40", OPT_ASSIGN|OPT_INT, "Use 40 bit Microsoft binary format", &c_maths_mode, NULL, MATHS_MBF40 },
    { 0, "fp-mode=mbf64", OPT_ASSIGN|OPT_INT, "Use 64 bit Microsoft binary format", &c_maths_mode, NULL, MATHS_MBF64 },
    { 0, "fp-mode=z88", OPT_ASSIGN|OPT_INT, "Use 40 bit z88 doubles", &c_maths_mode, NULL, MATHS_Z88 },
    { 0, "fp-mode=am9511", OPT_ASSIGN|OPT_INT, "Use 32 bit AM9511 doubles", &c_maths_mode, NULL, MATHS_AM9511 },
    

    { 0, "", OPT_HEADER, "Misc options", NULL, NULL, 0 },
    { 0, "standard-escape-chars", OPT_BOOL, "Use standard mappings for \\r and \\n (inert — escapes are always standard)", &c_standard_escapecodes, NULL, 0},
    { 0, "set-r2l-by-default", OPT_BOOL, "Use r->l calling convention by default", &c_use_r2l_calling_convention, NULL, 0 },
    { 0, "constseg", OPT_STRING|OPT_DOUBLE_DASH, "=<name> Set the const section name", &c_rodata_section, NULL, 0 },
    { 0, "codeseg", OPT_STRING|OPT_DOUBLE_DASH, "=<name> Set the code section name", &c_code_section, NULL, 0 },
    { 0, "bssseg", OPT_STRING|OPT_DOUBLE_DASH, "=<name> Set the bss section name", &c_bss_section, NULL, 0 },
    { 0, "dataseg", OPT_STRING|OPT_DOUBLE_DASH, "=<name> Set the data section name", &c_data_section, NULL, 0 },
    { 0, "initseg", OPT_STRING|OPT_DOUBLE_DASH, "=<name> Set the initialisation section name", &c_init_section, NULL, 0 },
    { 0, "gcline", OPT_BOOL, "Generate C_LINE directives", &c_cline_directive, NULL, 0 },
    { 0, "debug-defc", OPT_BOOL, "Create sdcc-compatible cdb debug info (defc __CDBINFO__)", &c_debug_adb_defc, NULL, 0 },
    { 0, "cc", OPT_BOOL, "Intersperse the assembler output with the source C code", &c_intermix_ccode, NULL, 0 },

    { 0, "", OPT_HEADER, "Frame pointer / index-register reservation:", NULL, NULL, 0 },
    { 0, "fframe-pointer", OPT_ASSIGN|OPT_INT, "Use IX as a frame pointer (address locals via ix+d); default where IX exists (a function is re-rendered against sp when that is smaller or faster)", &c_framepointer_is_ix, NULL, 1},
    { 0, "fomit-frame-pointer", OPT_ASSIGN|OPT_INT, "Omit the frame pointer; address locals via sp", &c_framepointer_is_ix, NULL, -1},
    { 0, "reserve-regs-iy", OPT_ASSIGN|OPT_INT|OPT_DOUBLE_DASH, "Reserve IY: never use it for residency (leaves at most one index register)", &c_reserve_iy, NULL, 1},
    { 0, "reserve-regs-ix", OPT_FUNCTION|OPT_BOOL|OPT_DOUBLE_DASH, "Reserve IX: never use it (selects sp-mode; a later -fframe-pointer overrides)", NULL, opt_reserve_ix, 0},
    { 0, "reg-index-invariant", OPT_ASSIGN|OPT_INT|OPT_DOUBLE_DASH, "Hold a loop-invariant in the spare index register (IX in sp-mode, IY in fp-mode)", &c_idx2_invariant, NULL, 1},
    { 0, "no-reg-index-invariant", OPT_ASSIGN|OPT_INT|OPT_DOUBLE_DASH, "Disable the spare-index-register loop-invariant resident", &c_idx2_invariant, NULL, 0},
    { 0, "reg-iy-half", OPT_ASSIGN|OPT_INT|OPT_DOUBLE_DASH, "(experimental) Hold a second loop-carried word in IY via index-half ops (ld iyl,c / sub iyl); sp-mode, z80/z80n only — undocumented opcodes, IY is callee-saved", &c_idx3_residency, NULL, 1},
    { 0, "no-reg-iy-half", OPT_ASSIGN|OPT_INT|OPT_DOUBLE_DASH, "Disable the index-half IY residency", &c_idx3_residency, NULL, 0},
    { 0, "exx", OPT_ASSIGN|OPT_INT|OPT_DOUBLE_DASH, "(experimental) Hold a loop-invariant in the exx/alt register set (sp-mode, z80/z80n)", &c_exx_residency, NULL, 1},
    { 0, "no-exx", OPT_ASSIGN|OPT_INT|OPT_DOUBLE_DASH, "Disable exx/alt register-set residency", &c_exx_residency, NULL, 0},
    { 0, "byte-resident", OPT_ASSIGN|OPT_INT|OPT_DOUBLE_DASH, "Keep a hot loop-carried char accumulator in a byte register", &c_byte_resident, NULL, 1},
    { 0, "no-byte-resident", OPT_ASSIGN|OPT_INT|OPT_DOUBLE_DASH, "Disable byte-register residency for char accumulators", &c_byte_resident, NULL, 0},
    { 0, "word-resident", OPT_ASSIGN|OPT_INT|OPT_DOUBLE_DASH, "Keep a hot loop-carried int accumulator in the DE register pair", &c_word_resident, NULL, 1},
    { 0, "no-word-resident", OPT_ASSIGN|OPT_INT|OPT_DOUBLE_DASH, "Disable word-register residency for int accumulators", &c_word_resident, NULL, 0},

    { 0, "", OPT_HEADER, "Optimisation options", NULL, NULL, 0 },
    { 0, "opt-disable", OPT_FUNCTION|OPT_STRING|OPT_DOUBLE_DASH, "=<list> Disable named optimisations (comma-separated). `all` disables every one; pattern:<name> disables one IR pattern-matcher entry. Every name is listed and described in src/80cc/OPTIONS.md; the same registry is reachable as IR_OFF=<list> in the environment, which is how the corpus scans measure it. Useful for bisecting miscompiles.", NULL, opt_disable, 0 },
    { 0, "opt-code-speed", OPT_FUNCTION|OPT_STRING|OPT_DOUBLE_DASH, "Bare --opt-code-speed (=all) expands x / 10 inline instead of calling the divide helper; other values are accepted and ignored", NULL, opt_code_speed_inert, 0 },
    { 0, "opt-code-size", OPT_BOOL|OPT_DOUBLE_DASH, "Prefer shorter library-helper calls to longer inline sequences (slower)", &c_opt_code_size, NULL, 0 },
    { 0, "opt-jr-uncond", OPT_BOOL|OPT_DOUBLE_DASH, "Relax unconditional jp to jr on every CPU that has jr (smaller, slower on z80/z80n); implied by --opt-code-size", &c_opt_jr_uncond, NULL, 0 },




    { 0, "zcc-opt", OPT_STRING, "Location for zcc_opt.def", &c_zcc_opt, NULL, (intptr_t)(void *)"zcc_opt.def"},

    { 0, "", OPT_HEADER, "Error/warning handling:", NULL, NULL, 0 },
    { 0, "stop-on-error", OPT_BOOL, "Stop on any error", &c_errstop, NULL, 0 },
    { 0, "old-diagnostic-format", OPT_BOOL|OPT_DOUBLE_DASH, "Use old style diagnostic messages", &c_old_diagnostic_fmt, NULL, 0 },
#if 0
    { 0, "Wnone", OPT_FUNCTION|OPT_BOOL, "Disable all warnings", NULL, SetNoWarn, 0 },
    { 0, "Wall", OPT_FUNCTION|OPT_BOOL, "Enable all warnings", NULL, SetAllWarn, 0 },
    { 0, "Wn", OPT_FUNCTION, "<num> Disable a warning", NULL, UnSetWarning, 0},
#endif
    { 0, "W", OPT_FUNCTION, "<type> Enable a class of warnings", NULL,  SetWarning, 0 },
    { 0, "", OPT_HEADER, "Debugging options", NULL, NULL, 0 },

    { 0, "intlog", OPT_INT, "=<val> Enable some extra logging", &debuglevel, NULL, 0 },
    { 0, "ext", OPT_STRING, "=<ext> Set the file extension for the generated output", &c_output_extension, NULL, 0 },
    
    { 0, "cpp", OPT_STRING|OPT_DOUBLE_DASH, "=<path> Override the preprocessor binary (default z88dk-ucpp)", &c_cpp_exe, NULL, 0 },
    { 0, "D", OPT_FUNCTION, "Define a preprocessor directive", NULL, SetDefine, 0 },
    { 0, "U", OPT_FUNCTION, "Undefine a preprocessor directive", NULL, SetUndefine, 0 },
    { 0, "I", OPT_FUNCTION, "Add an include path (forwarded to the preprocessor)", NULL, SetIncludePath, 0 },
    { 0, "c1mode", OPT_BOOL|OPT_DOUBLE_DASH, "Input is already preprocessed; skip the internal ucpp invocation", &c_c1mode, NULL, 0 },
    { 0, "lex-only", OPT_BOOL|OPT_DOUBLE_DASH, "Dump token stream from the internal tokeniser to stdout and exit (Phase L2)", &c_lex_only, NULL, 0 },
    { 0, "ast-print", OPT_BOOL|OPT_DOUBLE_DASH, "(experimental) Build the AST per function, print it to stderr, and skip code generation", &c_ast_print, NULL, 0 },
    { 0, "ast-print-types", OPT_BOOL|OPT_DOUBLE_DASH, "(experimental) Decorate the AST print with type/qualifier/attribute info; implies --ast-print", &c_ast_print_types, NULL, 0 },
    { 0, "", OPT_HEADER, "Assignments can either be = or as next argument", NULL, NULL, 0},
    { 0 }
};




/*
 *
 *      Code...
 *
 */

/*
 *      Compiler begins execution here
 */
int main(int argc, char** argv)
{
    gargc = argc;
    gargv = argv;

    /* allocate space for arrays */
    litq = MALLOC(FNLITQ); /* literals, these 2 dumped end */
    dubq = MALLOC(FNLITQ); /* Doubles */
    tempq = MALLOC(LITABSZ); /* Temp strings... */
    glbq = MALLOC(LITABSZ); /* Used for glb lits, dumped now */
    symtab = NULL;
    loctab = MALLOC(NUMLOC * sizeof(SYMBOL));
    wqueue = MALLOC(NUMWHILE * sizeof(WHILE_TAB));
    gotoq = MALLOC(NUMGOTO * sizeof(GOTO_TAB));

    swnext = MALLOC(NUMCASE * sizeof(SW_TAB));
    swend = swnext + (NUMCASE - 1);

    glbcnt = 0; /* clear global symbols */
    locptr = STARTLOC; /* clear local symbols */
    wqptr = wqueue; /* clear while queue */
    gltptr = 0; /* clear literal pools */
    *litq = 0; /* First entry in literal queue is zero */
    litptr = 1; /* So miniprintf search works */

    Zsp = /* stack ptr (relative) */
        errcnt = /* no errors */
        c_errstop = /* keep going after an error */
        c_eof = /* not c_eof yet */
        ncmp = /* no open compound states */
        lastst = /* not first file to asm */
        lineno = /* no lines read from file */
        infunc = /* not in function now */
        0; /*  ...all set to zero.... */

    input = /* no input file */
        saveout = /* no diverted output */
        output = NULL; /* no open units */

    currfn = NULL; /* no function yet */
    cmode = 1; /* enable preprocessing-aware lex (whitespace/include handling) */
    ncomp = need_floatpack = 0;
    c_default_unsigned = NO;
    nxtlab = 0;/* start numbers at lowest possible */
    c_intermix_ccode = 0; /* don't include the C text as comments */
    c_errstop =0;  /* don't stop after errors */
    c_verbose = 0;
    c_notaltreg = NO;
    debuglevel = NO;
    c_framepointer_is_ix = 1;   /* IX frame by default; no-IX CPUs force sp below */
    c_use_r2l_calling_convention = NO;

    /* The tokeniser singleton is shared across the whole process —
       setup_sym() feeds synthetic `#define` lines (Z80, SMALL_C)
       through the parser before any source file is open, so it
       must exist now. The filename is just a label for diagnostics;
       it's overwritten per-file once compilation starts. */
    current_tokeniser = tk_new_buffer("<command-line>", NULL, NULL);

    setup_sym(); /* define some symbols */
    /* Parse the command line options */
    atexit(atexit_deallocate); /* To free everything */
    clear();
    filenum = 0;
    gargc = option_parse(sccz80_opts, argc, argv);
    clear();

    /* Direct invocation spawns ucpp. zcc passes -std-version itself. */
    if (!c_c1mode)
        cpp_pass_std_version();

    if (gargc == 0) {
        info();
        exit(1);
    }

    if ( c_maths_mode == MATHS_IEEE ) {
        c_fp_size = 4;
        type_double = type_double4;
        c_fp_exponent_bias = 126;
        c_fp_mantissa_bytes = 3;
        WriteDefined("CLIB_32BIT_FLOATS", 1);
    } else if ( c_maths_mode == MATHS_MBFS ) {
        c_fp_size = 4;
        type_double = type_double4;
        c_fp_exponent_bias = 128;
        c_fp_mantissa_bytes = 3;
        WriteDefined("CLIB_32BIT_FLOATS", 1);
    } else if ( c_maths_mode == MATHS_MBF40 ) {
        c_fp_exponent_bias = 128;
        c_fp_mantissa_bytes = 4;
    } else if ( c_maths_mode == MATHS_MBF64 ) {
        c_fp_size = 8;
        type_double = type_double8;
        c_fp_exponent_bias = 128;
        c_fp_mantissa_bytes = 7;
        WriteDefined("CLIB_64BIT_FLOATS", 1);
    } else if ( c_maths_mode == MATHS_Z88 ) {
        c_fp_exponent_bias = 127;
        c_fp_mantissa_bytes = 4;
        c_fp_fudge_offset = 1;
    } else if ( c_maths_mode == MATHS_AM9511 ) {
        type_double = type_double4;
        c_fp_exponent_bias = 0;
        c_fp_mantissa_bytes = 3;
        c_fp_size = 4;
    }

    if ( c_debug_adb_defc ) {
        c_cline_directive = 1;
        /* cdb stack-local records (,B,1,d) are only meaningful against a stable
           frame base. sp mode has none (sp moves), so under -debug establish a
           frame pointer. On CPUs with IX, force a real IX frame: the prologue's
           `push ix / ld ix,0 / add ix,sp` gives every slot a fixed ix-relative
           offset. On CPUs without IX (8080/8085/gbz80, forced to sp below),
           c_debug_entry_points makes the prologue maintain a software frame
           pointer in the global __debug_framepointer (l_debug_push_frame); the
           saved 2 bytes are accounted for in the frame layout. Either way the
           records resolve against the same frame base. */
        c_debug_entry_points = 1;
        if ( c_framepointer_is_ix == -1 ) {
            c_framepointer_is_ix = 1;
        }
        /* ADR 0030: AST dead-store elimination drops a named local's store
           (and with it the local), and loop reversal replaces a named counter
           with a temporary, so neither runs under -debug. */
        c_opt_disable |= OPT_DISABLE_DSE | OPT_DISABLE_LOOP_REVERSE;
    }


    if ( c_cpu == CPU_8080 ) {
        c_notaltreg = 1;
        c_framepointer_is_ix = -1;   /* no IX/IY on 8080 */
        WriteDefined("CPU_8080", 1);
    }

    if ( c_cpu == CPU_8085 ) {
        c_notaltreg = 1;
        c_framepointer_is_ix = -1;   /* no IX/IY on 8085 */
        WriteDefined("CPU_8085", 1);
    }

    if ( c_cpu == CPU_KR580VM1 ) {
        c_notaltreg = 1;             /* the shadow set is the h'/l' pair only */
        c_framepointer_is_ix = -1;   /* no IX/IY on the KR580VM1 */
        WriteDefined("CPU_KR580VM1", 1);
    }

    if ( c_cpu == CPU_GBZ80 ) {
        c_notaltreg = 1;
        c_framepointer_is_ix = -1;   /* no IX/IY on GBZ80 */
        WriteDefined("CPU_GBZ80", 1);
    }

    utstring_new(debug2_utstr);

    litlab = getlabel(); /* Get labels for function lits*/
    openout(); /* get the output file */
    openin(); /* and initial input file */
    gen_file_header(); /* intro code */
    parse(); /* process ALL input */

    /* preproc.c closes at EOF and ccabort() on the error path; this only
       catches a parse that returned without reaching either. Drain first, or
       the close is itself what breaks the pipe. */
    if (input != NULL) {
        if (input_is_pipe) {
            char drain[4096];
            while (fread(drain, 1, sizeof(drain), input) > 0)
                ;
            cpp_close(input);
        } else {
            fclose(input);
        }
        input = NULL;
    }




    defer_flush();
    gen_switch_section(c_bss_section);
    gen_switch_section(c_code_section);
    outstr("; --- Start of Optimiser additions ---\n\n");
    /* dump literal queues, with label */
    /* litq starts from 1, so literp has to be -1 */
    dumplits(0, YES, litptr - 1, litlab, litq + 1);
    write_constant_queue();
    check_tentative_definitions();
    dumpvars();
    dumpfns();
    write_fp_format();

    if ( c_debug_adb_defc ) {
        dumpsymdebug();
    }

    gen_file_footer(); /* follow-up code */
    closeout();
    errsummary(); /* summarize errors */
    if (errcnt)
        exit(1);
    exit(0);
}

/*
 *      Abort compilation
 */
/* The assembly file being written, so a fatal error can remove the partial output. */
static char output_path[FILENAME_LEN + 1];

void ccabort(void)
{
    if (input != NULL) {
        if (input_is_pipe) cpp_close(input);
        else               fclose(input);
        input = NULL;
    }
    closeout();
    if (output_path[0])
        remove(output_path);
    fprintf(stderr, "Compilation aborted\n");
    exit(1);
}

/*
 * Process all input text
 *
 * At this level, only static declarations,
 * defines, includes, and function
 * definitions are legal...
 */
void parse(void)
{
    int storage;

    while (c_eof == 0) { /* do until no more input */
        /* `#asm` FIRST, before any keyword lookup. swallow() asks the
           tokeniser for a token, and the tokeniser treats a `#` at start of
           line as a preprocessor directive: it recognises `asm` and calls
           lex_asm_block, which spans lines. In buffer mode the tokeniser holds
           only the line preproc.c last fed it and has no refill callback
           (main.c passes NULL), so the block can never terminate and the file
           dies with "unterminated asm block". doasm() reads raw lines and does
           not have that problem, which is why in-function `#asm` has always
           worked — stmt.c tests TK_HASH before any keyword. Test it here too,
           so file-scope asm reaches the same handler. */
        if (match("#asm")) {
            doasm(1);
            attr_clear_pending();
            blanks(); /* force c_eof if pending */
            continue;
        }
        attr_parse_pending();
        top_level_specifiers();
        if (match("#asm")) {
            doasm(1);
        } else if (swallow(KW_STATIC_ASSERT)) {
            dostaticassert();
            cmatch(';');
        } else if (swallow(KW_EXTERN)) {
            top_level_specifiers();
            dodeclare(EXTERNAL);
        } else if (swallow(KW_STATIC)) {
            top_level_specifiers();
            dodeclare(LSTATIC);
        } else if (swallow(KW_TYPEDEF)) {
            dodeclare(TYPDEF);
        } else if ((storage = scan_trailing_storage()) != 0) {
            decl_strip_storage = 1;
            dodeclare(storage);
            decl_strip_storage = 0;
        } else if (dodeclare(STATIK)) {
            ;
        } else if ( swallow(KW_ADDRESSMOD)) {
            parse_addressmod();
        } else if (ch() == '#') {
            clear();
            blanks();
        } else if (implicit_int_declarator()) {     /* `main()`, `x = 3;` */
            decl_implicit_int = 2;
            dodeclare(STATIK);
        } else {
            declare_func_kr();
        }
        attr_clear_pending();
        blanks(); /* force c_eof if pending */
    }
}

/*
 *      Report errors for user
 */
void errsummary(void)
{
    /* see if anything left hanging... */
    if (ncmp) {
        errorfmt("Missing closing bracket", 0);
        nl();
    }
    if (c_verbose) {
        printf("Symbol table usage: %d\n", glbcnt);
        // printf("Structures defined: %ld\n", (long)(tagptr - tagtab));
        // printf("Members defined:    %ld\n", (long)(membptr - membtab));
        // printf("There %s %d %s in compilation.\n", (errcnt == 1 ? "was" : "were"), errcnt, (errcnt == 1 ? "error" : "errors"));
    }
}

/*
 * places in s the n-th argument (up to "size"
 * bytes). If successful, returns s. Returns 0
 * if the n-th argument doesn't exist.
 */

char *nextarg(int n, char* s, int size)
{
    char* str;
    char* str2;
    int i;

    if (n < 0 || n >= gargc)
        return NULL;
    i = 0;
    str = str2 = gargv[n];
    while (++i < size && (*s++ = *str++))
        ;
    if (*str2 == '\0')
        return NULL;
    return s;
}

/*
 * make a few preliminary entries in the symbol table
 */

void setup_sym(void)
{
    /* Always-on macros: forwarded to the preprocessor so `#ifdef
       Z80` / `#ifdef SMALL_C` work in user code. sccz80 itself no
       longer maintains a macro table — ucpp handles all expansion
       and conditional compilation upstream. */
    cpp_add_arg("-DZ80");
    cpp_add_arg("-DSMALL_C");
    /* C11 6.10.8.3: no VLAs, _Atomic, _Complex or <threads.h>. */
    cpp_add_arg("-D__STDC_NO_VLA__=1");
    cpp_add_arg("-D__STDC_NO_ATOMICS__=1");
    cpp_add_arg("-D__STDC_NO_COMPLEX__=1");
    cpp_add_arg("-D__STDC_NO_THREADS__=1");

    addglb("asm", asm_function("asm"), 0, KIND_LONG, 0, LSTATIC);
    addglb("__asm__", asm_function("__asm__"), 0, KIND_LONG, 0, LSTATIC);
}

void info(void)
{
    fputs(titlec, stderr);
    fputs(Version, stderr);
    fputs("\n(C) 1980-2026 Cain, Van Zandt, Hendrix, Yorston, z88dk\n", stderr);
    fprintf(stderr, "Usage: %s [flags] [file]\n", gargv[0]);
}


static void dumpsymdebug(void)
{
    const char *debug = utstring_body(debug2_utstr);
    const char *end = NULL;

    while ( ( end = strchr(debug,'\n')) != NULL ) {
        outfmt("%.*s\n", end - debug, debug);
        debug = end+1;        
    }
}

/*
 ***********************************************************************
 *
 *
 *      Routines To Write Out Scope of labels and to Dump
 *      the static variables, also for dumping the literal pool
 *
 *
 ***********************************************************************
 */

static void dumpfns(void)
{
    int type, storage;
    SYMBOL* ptr;
    FILE* fp;

    outstr("\n\n; --- Start of Scope Defns ---\n\n");

    if (!glbcnt)
        return;

    for ( ptr = symtab; ptr != NULL; ptr = ptr->hh.next ) {
        if (ptr->name[0] != '0' && ptr->ctype ) {
            type = ptr->type;
            storage = ptr->storage;
            if ( type == KIND_ENUM )
                continue;
            if (ptr->ctype->kind == KIND_PORT8 || ptr->ctype->kind == KIND_PORT16 ) {
                outfmt("\tdefc\t_%s =\t%d\n", ptr->name, ptr->ctype->value);
            } else {
                if ( storage != LSTATIC && storage != TYPDEF ) {
                    GlobalPrefix();                    
                    outname(ptr->name, dopref(ptr)); nl();
                    debug_write_symbol(ptr);
                    if ( ptr->ctype->flags & BANKED && c_banked_style == BANKED_STYLE_TICALC) {
                         GlobalPrefix();
                         outstr(BANKED_SYMBOL_PREFIX);
                         outname(ptr->name, dopref(ptr)); nl();
                    }
                }
                if ( ptr->flags & ASSIGNED_ADDR ) {
                    outfmt("\tdefc\t"); outname(ptr->name,1); outfmt("\t= %d\n", ptr->ctype->value);
                } 
            }
        }
    }

    if ((fp = fopen(c_zcc_opt, "a")) == NULL) {
        errorfmt("Can't open zcc_opt.def file", 1);
    }

    if (need_floatpack) {
        fprintf(fp, "\nIF !NEED_floatpack\n");
        fprintf(fp, "\tDEFINE\tNEED_floatpack\n");
        fprintf(fp, "ENDIF\n\n");
    }
    if (printf_format_option) {
        /* z80asm integers are 32 bits wide: the %ll<conv> bits (the upper half
           of the scan result) go in their own symbol */
        unsigned int lo = (unsigned int)(printf_format_option & 0xffffffffu);
        unsigned int hi = (unsigned int)(printf_format_option >> 32);

        fprintf(fp, "\nIF !DEFINED_CRT_printf_format\n");
        fprintf(fp, "\tdefc\tDEFINED_CRT_printf_format = 1\n");
        fprintf(fp, "\tdefc CRT_printf_format = 0x%08x\n", lo);
        fprintf(fp, "ELSE\n");
        fprintf(fp, "\tUNDEFINE temp_printf_format\n");
        fprintf(fp, "\tdefc temp_printf_format = CRT_printf_format\n");
        fprintf(fp, "\tUNDEFINE CRT_printf_format\n");
        fprintf(fp, "\tdefc CRT_printf_format = temp_printf_format | 0x%08x\n", lo);
        fprintf(fp, "ENDIF\n\n");
        if (hi) {
            fprintf(fp, "\nIF !DEFINED_CRT_printf_format_2\n");
            fprintf(fp, "\tdefc\tDEFINED_CRT_printf_format_2 = 1\n");
            fprintf(fp, "\tdefc CRT_printf_format_2 = 0x%08x\n", hi);
            fprintf(fp, "ELSE\n");
            fprintf(fp, "\tUNDEFINE temp_printf_format_2\n");
            fprintf(fp, "\tdefc temp_printf_format_2 = CRT_printf_format_2\n");
            fprintf(fp, "\tUNDEFINE CRT_printf_format_2\n");
            fprintf(fp, "\tdefc CRT_printf_format_2 = temp_printf_format_2 | 0x%08x\n", hi);
            fprintf(fp, "ENDIF\n\n");
        }
        fprintf(fp, "\nIF !NEED_printf\n");
        fprintf(fp, "\tDEFINE\tNEED_printf\n");
        fprintf(fp, "ENDIF\n\n");
    }

    if (scanf_format_option) {
        fprintf(fp, "\nIF !DEFINED_CRT_scanf_format\n");
        fprintf(fp, "\tdefc\tDEFINED_CRT_scanf_format = 1\n");
        fprintf(fp, "\tdefc CRT_scanf_format = 0x%08x\n", scanf_format_option);
        fprintf(fp, "ELSE\n");
        fprintf(fp, "\tUNDEFINE temp_scanf_format\n");
        fprintf(fp, "\tdefc temp_scanf_format = CRT_scanf_format\n");
        fprintf(fp, "\tUNDEFINE CRT_scanf_format\n");
        fprintf(fp, "\tdefc CRT_scanf_format = temp_scanf_format | 0x%08x\n", scanf_format_option);
        fprintf(fp, "ENDIF\n\n");
        fprintf(fp, "\nIF !NEED_scanf\n");
        fprintf(fp, "\tDEFINE\tNEED_scanf\n");
        fprintf(fp, "ENDIF\n\n");
    }
    fclose(fp);


    outstr("\n\n; --- End of Scope Defns ---\n\n");
}

/*
 * The format of the module's floats, for a debugger to read them from the map:
 * __fp_mode, __fp_exponent_bias and __fp_mantissa_size. The values of __fp_mode are
 * fixed by the map format, not by enum maths_mode: 0 z80, 1 ieee, 2 mbf32, 3 mbf40,
 * 4 mbf64, 5 z88, 6 am9511 (the names of -fp-mode). Every module writes them, so a
 * debugger reads each float in the format of the module that defines it. They are local,
 * as every module has them, and z80asm keeps a local constant in the object only once
 * it is used: hence the IF.
 */
static void write_fp_format(void)
{
    int mode;

    switch ( c_maths_mode ) {
    case MATHS_Z80:     mode = 0; break;
    case MATHS_IEEE:    mode = 1; break;
    case MATHS_MBFS:    mode = 2; break;
    case MATHS_MBF40:   mode = 3; break;
    case MATHS_MBF64:   mode = 4; break;
    case MATHS_Z88:     mode = 5; break;
    case MATHS_AM9511:  mode = 6; break;
    default:            return;
    }
    outfmt("\tdefc\t__fp_mode = %d\n", mode);
    outfmt("\tdefc\t__fp_exponent_bias = %d\n", c_fp_exponent_bias);
    outfmt("\tdefc\t__fp_mantissa_size = %d\n", c_fp_mantissa_bytes);
    outfmt("\tIF\t__fp_mode + __fp_exponent_bias + __fp_mantissa_size\n");
    outfmt("\tENDIF\n");
}

/*
 * Dump a function into the zcc_opt.def file - this allows us to pass
 * important functions to the appstartup code so it can call them
 * when appropriate, we also XREF it so we don't have to do that in
 * the startup code
 */

void WriteDefined(char* sname, int value)
{
    FILE* fp;

    if ((fp = fopen(c_zcc_opt, "a")) == NULL) {
        errorfmt("Can't open zcc_opt.def file", 1);
    }
    fprintf(fp, "\nIF !DEFINED_%s\n", sname);
    fprintf(fp, "\tdefc\tDEFINED_%s = 1\n", sname);
    fprintf(fp, "\tdefc %s = %d\n", sname, value);
    fprintf(fp, "ENDIF\n\n");
    fclose(fp);
}

/*
 */
void dumpvars(void)
{
    int ident, type, storage;
    SYMBOL* ptr;

    if (!glbcnt)
        return;

    /* Start at the start! */
    outstr("; --- Start of Static Variables ---\n\n");

    gen_switch_section(c_bss_section); // gen_switch_section("bss");

    for ( ptr = symtab; ptr != NULL; ptr = ptr->hh.next ) {
        if (ptr->name[0] != '0' ) {
            ident = ptr->ident;
            type = ptr->ctype ? ptr->ctype->kind : KIND_NONE;
            storage = ptr->storage;
            if ( ptr->initialised )
                continue;
            if ( ident == ID_ENUM || ident == ID_GOTOLABEL )
                continue;
            if ( type == KIND_FUNC || type == KIND_PORT8 || type == KIND_PORT16 )
                continue;
            if ( storage == TYPDEF ||  storage == EXTERNAL ) 
                continue;
            if ( type == KIND_ENUM )
                continue;
            if ( ptr->ctype->size == -1 )
                continue;
            if ( ptr->bss_section ) gen_switch_section(ptr->bss_section);
            prefix();
            outname(ptr->name, 1);
            col();
            defstorage();
            outdec(ptr->ctype->size);
            nl();
        }
    }

    /* Switch back to standard section */
    gen_switch_section(c_code_section); // gen_switch_section("code");
}

/*
 *      Dump the literal pool if it's not empty
 *      Modified by djm to be able to input which queue should be
 *      dumped..
 */
void dumplits(
    int size, int pr_label,
    int queueptr, int queuelab,
    unsigned char* queue)
{
    int j, k, lit;

    if (queueptr) {
        if (pr_label) {
            gen_switch_section(c_rodata_section); // gen_switch_section("text");
            prefix();
            queuelabel(queuelab);
            col();
            nl();
        }
        k = 0;
        while (k < queueptr) {
            /* pseudo-op to define byte */
            if (infunc)
                j = 1;
            else
                j = 10;
            if (size == 1)
                defbyte();
            else if (size == 4)
                deflong();
            else if (size == 0) {
                defmesg();
                j = 30;
            } else if ( size == 6 ) {
                defbyte();
                j = 6;
                size = 1;
            } else if ( size == 8 ) {
                defbyte();
                j = 8;
                size = 1;
            } else
                defword();
            while (j--) {
                if (size == 0) {
                    lit = getint(queue + k, 1);
                    if (lit >= 32 && lit <= 126 && lit != '"' && lit != '\\')
                        outbyte(lit);
                    else {
                        outstr("\"\n");
                        defbyte();
                        outdec(lit);
                        nl();
                        lit = 0;
                    }
                    k++;
                    if (j == 0 || k >= queueptr || lit == 0) {
                        if (lit)
                            outbyte('"');
                        nl();
                        break;
                    }
                } else {
                    outdec(getint(queue + k, size));
                    k += size;
                    if (j == 0 || k >= queueptr) {
                        nl(); /* need <cr> */
                        break;
                    }
                    outbyte(','); /* separate bytes */
                }
            }
        }
        //gen_switch_section(c_code_section); // gen_switch_section("code");
    }
}

/*
 * dump zeroes for default initial value
 * (or rather, get loader to do it for us)
 */
int dumpzero(int size, int count)
{
    if (count <= 0)
        return (0);
    defstorage();
    outdec(size * count);
    nl();
    return (size * count);
}

/********************************************************************
 *
 *      Routines to open the assembly and C source files
 *
 ********************************************************************
 */

/*
 *      Get output filename
 */
void openout(void)
{
    char filen2[FILENAME_LEN + 1];
    char extension[FILENAME_LEN+1];

    snprintf(extension,sizeof(extension),".%s",c_output_extension);
    FILE* fp;
    clear(); /* erase line */
    output = 0; /* start with none */
    if (nextarg(filenum, filen2, FILENAME_LEN) == NULL)
        return;
    if ((fp = fopen(filen2, "r")) == NULL) {
        fprintf(stderr, "Cannot open source file: %s\n", filen2);
        exit(1);
    }
    fclose(fp); /* Close it again... */

    /* copy file name to string */
    strcpy(Filename, filen2);

    if ( c_output_file != NULL ) {
        if ((output = fopen(c_output_file, "w")) == NULL && (!c_eof)) {
            fprintf(stderr, "Cannot open output file: %s\n", line);
            exit(1);
        }
        if (output)
            snprintf(output_path, sizeof(output_path), "%s", c_output_file);
    } else {
        strcpy(Filenorig, filen2);
        changesuffix(filen2, sizeof(filen2), extension); /* Change appendix to .asm */
        if ((output = fopen(filen2, "w")) == NULL && (!c_eof)) {
            fprintf(stderr, "Cannot open output file: %s\n", line);
            exit(1);
        }
        if (output)
            snprintf(output_path, sizeof(output_path), "%s", filen2);
    }
    clear(); /* erase line */
}

/*
 *      Get (next) input file
 */
void openin(void)
{
    input = NULL; /* none to start with */
    while (input == NULL) { /* any above 1 allowed */
        clear(); /* clear line */
        if (c_eof)
            break; /* if user said none */
        /* Deleted hopefully irrelevant code */
        if (Filename[0] == '-') {
            if (ncomp == 0)
                info();
            exit(1);
        }
        /* Phase L1: when the input is a raw `.c` file (no --c1mode),
           spawn the preprocessor and read its stdout off a pipe.
           In --c1mode (typical driver-managed flow), open the file
           directly — the driver already ran ucpp. */
        if (c_c1mode) {
            if ((input = fopen(Filename, "r")) == NULL) {
                fprintf(stderr, "Can't open: %s\n", Filename);
                exit(1);
            }
            input_is_pipe = 0;
            txt_prescan(input);
            use_prescan(input);
        } else {
            input = cpp_open(c_cpp_exe, Filename);
            if (input == NULL)
                exit(1);
            input_is_pipe = 1;
            use_prescan(NULL);          /* a pipe cannot be read ahead */
        }
        /* Phase L2: --lex-only drives the internal tokeniser over the
           preprocessed stream and dumps tokens to stdout. Bypasses
           the parser entirely. */
        if (c_lex_only) {
            Tokeniser *tk = tk_new(input, Filename);
            if (tk) {
                tk_dump_stream(tk, stdout);
                tk_free(tk);
            }
            if (input_is_pipe) cpp_close(input);
            else               fclose(input);
            exit(0);
        }
        /* Per-file tokeniser reset. The singleton is allocated once
           up at startup so setup_sym()'s synthetic `#define` lines
           have a buffer to feed; for each new source file we tear
           it down and re-allocate to clear lex state. */
        if (current_tokeniser) tk_free(current_tokeniser);
        current_tokeniser = tk_new_buffer(Filename, NULL, NULL);
        {
            unsigned char bombuf[4];
            unsigned char utf8bom[] = { 0xef, 0xbb, 0xbf };
            if (c_verbose)
                fprintf(stderr, "Compiling: %s\n", Filename);
            ncomp++;
            /* BOM-strip is only meaningful on a fopen'd file — pipes
               from ucpp never emit a BOM. (void)! to suppress warn
               unused result. */
            if (!input_is_pipe) {
                (void) !fread(bombuf, sizeof(char), 3, input);
                if ( memcmp(bombuf, utf8bom, 3) ) {
                    rewind(input);
                }
            }

            newfile();
        }
    }
    clear(); /* erase line */
}

/*
 *      Reset line count, etc.
 */
void newfile(void)
{
    lineno = /* no lines read */
        infunc = 0; /* therefore not in fn. */
    currfn = NULL; /* no fn. yet */
}

/*
 *      Close the output file
 */
void closeout(void)
{
    tofile(); /* if diverted, return to file */
    if (output) {
        /* if open, close it */
        fclose(output);
    }
    output = 0; /* mark as closed */
}



/* Parse --opt-disable=<csv> into the c_opt_disable bitmask. Each name
   in the list flips one bit; the special name "all" sets all bits.
   Unknown names are silently ignored — preserves forward compatibility
   when a pass gets renamed/removed. Match strings are prefix-tested
   against the longest distinguishing prefix so that e.g. "dead-code"
   doesn't get clobbered by a future "dead-store" name. */
static const struct { const char *name; uint32_t bit; } opt_disable_names[] = {
    { "all",             OPT_DISABLE_ALL },
    { "fold",            OPT_DISABLE_FOLD },
    { "prop",            OPT_DISABLE_PROP },
    { "simplify",        OPT_DISABLE_SIMPLIFY },
    { "typecheck",       OPT_DISABLE_TYPECHECK },
    { "compoundify",     OPT_DISABLE_COMPOUNDIFY },
    { "strength-reduce", OPT_DISABLE_STRENGTH_REDUCE },
    { "cse-synth",       OPT_DISABLE_CSE_SYNTH }, /* longer prefix first */
    { "cse",             OPT_DISABLE_CSE },
    { "licm",            OPT_DISABLE_LICM },
    { "dse",             OPT_DISABLE_DSE },
    { "dead-code",       OPT_DISABLE_DEAD_CODE },
    { "thread-jumps",    OPT_DISABLE_THREAD_JUMPS },
    { "demote-poststep", OPT_DISABLE_DEMOTE_POSTSTEP },
    { "loop-reverse",    OPT_DISABLE_LOOP_REVERSE },
};

/* --opt-code-speed is an sccz80/sdcc speed-optimisation knob. zcc forwards it to
   the shared sccz80-family arg channel (e.g. --math16 expands to
   --opt-code-speed=inlineints), so 80cc must ACCEPT it. Only the value `all`, which
   a bare --opt-code-speed carries, asks for the expansions that cost bytes
   (x / 10 inline); any other value, such as the inlineints a --math16 alias sends,
   is parsed and ignored. */
static void opt_code_speed_inert(option *arg, char *val)
{
    (void)arg;
    if (val && strstr(val, "all")) c_opt_code_speed_all = 1;
}

/* Named IR/lowering optimisation gates disabled via --opt-disable=<name>.
   There are >32, so they are a name-set rather than bits in c_opt_disable. */
typedef struct opt_name {
    char           *name;
    UT_hash_handle  hh;
} opt_name;
static opt_name *ir_opt_disabled_names;
static int   ir_opt_disable_all;

static void ir_opt_disable_add(const char *name, size_t len);

/* `IR_OFF=name,name` — the same registry as --opt-disable, reachable from the
   environment. The corpus and tick scans invoke the compiler as `env VAR=v zcc`
   and cannot pass a flag, which is the only reason the back end grew a private
   `IR_<FEATURE>=0` opt-out per optimisation. One registry, two front doors:
   the flag for a user, the variable for a measurement. */
static void ir_opt_disable_env(void)
{
    static int done;
    if (done) return;
    done = 1;
    const char *e = getenv("IR_OFF");
    if (!e) return;
    while (*e) {
        const char *c = e;
        while (*c && *c != ',') c++;
        if (c > e) {
            if (c - e == 3 && strncmp(e, "all", 3) == 0) ir_opt_disable_all = 1;
            else ir_opt_disable_add(e, (size_t)(c - e));
        }
        e = *c ? c + 1 : c;
    }
}

/* Non-zero if the named IR/lowering optimisation was disabled on the command
   line, in IR_OFF, or by `all` in either. Called from the IR passes / lowerer. */
int opt_disabled(const char *name)
{
    ir_opt_disable_env();
    if (ir_opt_disable_all) return 1;
    opt_name *found;
    HASH_FIND_STR(ir_opt_disabled_names, name, found);
    return found != NULL;
}

static void ir_opt_disable_add(const char *name, size_t len)
{
    opt_name *e = malloc(sizeof *e);
    char *s = malloc(len + 1);
    if (!e || !s) { free(e); free(s); return; }
    memcpy(s, name, len);
    s[len] = 0;
    opt_name *dup;
    HASH_FIND_STR(ir_opt_disabled_names, s, dup);
    if (dup) { free(e); free(s); return; }
    e->name = s;
    HASH_ADD_KEYPTR(hh, ir_opt_disabled_names, e->name, strlen(e->name), e);
}

/* --std=: the C23 features (bool, true, false, nullptr, constexpr, static_assert, digit separators) are on from C23 on.
   The features older standards have are always on. The warnings that name a later standard follow it too. */
/* --std= sets a ceiling on the language: a feature from a later standard is rejected, as --reject would. No --std
   leaves nothing rejected. Levels: 1 C99, 2 C11, 3 C17, 4 C23, 5 C2y; C89 is below all of them. */
static int  std_level = 99;
static char std_text[40];

/* ucpp's own default is C99. The value here is the same one zcc passes.
   --c1mode does not call this: the driver already set the macro. */
static void cpp_pass_std_version(void)
{
    const char *ver = "202311L";
    char buf[40];

    switch (std_level) {
    case 0: case 1: ver = "199901L"; break;
    case 2:         ver = "201112L"; break;
    case 3:         ver = "201710L"; break;
    case 5:         ver = "202400L"; break;
    default:        ver = "202311L"; break;
    }
    snprintf(buf, sizeof buf, "-std-version=%s", ver);
    cpp_add_arg(buf);
}

static void opt_std(option *arg, char *val)
{
    const char *v = val;
    int level;

    (void)arg;
    if (!v) return;
    while (*v == '=' || *v == ':') ++v;
    snprintf(std_text, sizeof std_text, "--std=%s", v);
    if (strncmp(v, "gnu", 3) == 0) v += 3; else if (*v == 'c') v += 1;
    if (strcmp(v, "2y") == 0 || strcmp(v, "3x") == 0) {
        c_c23 = 1;
        level = 5;
    } else if (strcmp(v, "23") == 0 || strcmp(v, "2x") == 0) {
        c_c23 = 1;
        level = 4;
    } else if (strcmp(v, "17") == 0 || strcmp(v, "18") == 0) {
        c_c23 = 0;
        level = 3;
    } else if (strcmp(v, "11") == 0 || strcmp(v, "1x") == 0) {
        c_c23 = 0;
        level = 2;
    } else if (strcmp(v, "99") == 0 || strcmp(v, "9x") == 0) {
        c_c23 = 0;
        level = 1;
    } else if (strcmp(v, "89") == 0 || strcmp(v, "90") == 0) {
        c_c23 = 0;
        level = 0;
    } else {
        errorfmt("Unknown C standard '%s' for --std", 0, val);
        return;
    }
    std_level = level;
}

static void opt_reserve_ix(option *arg, char *val)
{
    (void)arg; (void)val;
    c_reserve_ix = 1;
    /* A reserved IX cannot be the frame pointer either. Later options still
       win, so an explicit -fframe-pointer after this selects fp mode. */
    c_framepointer_is_ix = -1;
}

static void opt_disable(option *arg, char *val)
{
    (void)arg;
    if (!val) return;
    char *ptr = val;
    while (*ptr) {
        /* Skip leading separators. */
        while (*ptr == ',' || *ptr == ' ') ptr++;
        if (!*ptr) break;
        /* pattern:<name> — an IR pattern-matcher entry, disabled by
           name in ir_match.c rather than a bit here. */
        if (strncmp(ptr, "pattern:", 8) == 0) {
            char name[64];
            size_t n = 0;
            ptr += 8;
            while (*ptr && *ptr != ',' && *ptr != ' ') {
                if (n < sizeof(name) - 1) name[n++] = *ptr;
                ptr++;
            }
            name[n] = 0;
            ir_match_disable(name);
            continue;
        }
        size_t matched = 0;
        for (size_t i = 0; i < sizeof(opt_disable_names)/sizeof(opt_disable_names[0]); i++) {
            size_t n = strlen(opt_disable_names[i].name);
            if (strncmp(ptr, opt_disable_names[i].name, n) == 0
                && (ptr[n] == 0 || ptr[n] == ',' || ptr[n] == ' ')) {
                c_opt_disable |= opt_disable_names[i].bit;
                if (opt_disable_names[i].bit == OPT_DISABLE_ALL)
                    ir_opt_disable_all = 1;   /* `all` also disables IR opts */
                matched = n;
                break;
            }
        }
        if (matched == 0) {
            /* Not an AST-pass name: treat as a named IR/lowering opt
               (opt_disabled()); genuine typos simply never match a gate. */
            size_t n = 0;
            while (ptr[n] && ptr[n] != ',' && ptr[n] != ' ') n++;
            ir_opt_disable_add(ptr, n);
            ptr += n;
        } else {
            ptr += matched;
        }
    }
}

/* --reject=<list>: language features that 80cc accepts by default and that a build may
   want to turn away (GNU extensions, and C23/C2y additions to an older dialect). Kept
   apart from --opt-disable, which is for optimisations. */
static opt_name *ext_rejected_names;

static void opt_reject(option *arg, char *val)
{
    (void)arg;
    if (!val) return;
    char *ptr = val;
    while (*ptr) {
        while (*ptr == ',' || *ptr == ' ') ptr++;
        if (!*ptr) break;
        size_t n = 0;
        while (ptr[n] && ptr[n] != ',' && ptr[n] != ' ') n++;
        char *nm = malloc(n + 1);
        opt_name *e = malloc(sizeof *e), *dup;
        if (nm && e) {
            memcpy(nm, ptr, n);
            nm[n] = 0;
            HASH_FIND_STR(ext_rejected_names, nm, dup);
            if (dup) { free(nm); free(e); }
            else {
                e->name = nm;
                HASH_ADD_KEYPTR(hh, ext_rejected_names, e->name, strlen(e->name), e);
            }
        }
        ptr += n;
    }
}

/* The standard a feature group belongs to, as the levels above, or -1 for a group that is not a standard. */
static int group_level(const char *group)
{
    if (!group) return -1;
    if (strcmp(group, "c99") == 0) return 1;
    if (strcmp(group, "c23") == 0) return 4;
    if (strcmp(group, "c2y") == 0) return 5;
    return -1;
}

/* Why a feature is not accepted, as the text for the error ("--reject=c2y", "--std=c23"), or NULL when it is. The
   feature's own name, its group, `all` and a --std below the group's standard each turn it away. */
static const char *ext_reason(const char *name, const char *group)
{
    static char reason[64];
    opt_name *f = NULL;
    int gl = group_level(group);

    if (ext_rejected_names) {
        if (name) HASH_FIND_STR(ext_rejected_names, name, f);
        if (!f && group) HASH_FIND_STR(ext_rejected_names, group, f);
        if (!f) HASH_FIND_STR(ext_rejected_names, "all", f);
    }
    if (f) {
        snprintf(reason, sizeof reason, "--reject=%s", f->name);
        return reason;
    }
    if (gl >= 0 && std_level < gl) {
        snprintf(reason, sizeof reason, "%s", std_text);
        return reason;
    }
    return NULL;
}

/* Reports an error when `name` (or its `group`, or `all`) was rejected on the command line, or the --std is older than
   the standard that added it; `what` says what was written. Returns 1 when rejected. */
int ext_check(const char *name, const char *group, const char *what)
{
    const char *why = ext_reason(name, group);

    if (!why) return 0;
    errorfmt("%s is not accepted (%s)", 1, what, why);
    return 1;
}

/* For a feature that is a change of meaning, not new syntax: there is nothing to report, the code just means what it
   meant before the feature. Returns 1 when `group` (or `all`) was rejected, or the --std is older than it. */
int ext_rejected(const char *group)
{
    return ext_reason(NULL, group) != NULL;
}

void SetDefine(option *arg, char* val)
{
    /* Forward to the preprocessor — ucpp owns macro expansion. */
    char buf[512];
    snprintf(buf, sizeof(buf), "-D%s", val);
    cpp_add_arg(buf);
}

void SetUndefine(option *arg, char* val)
{
    char buf[512];
    snprintf(buf, sizeof(buf), "-U%s", val);
    cpp_add_arg(buf);
}

void SetIncludePath(option *arg, char *val)
{
    /* sccz80's own #include is rarely used now (ucpp handles
       includes upstream when not in c1mode), so we just forward.
       In c1mode this is a no-op since no preprocessor runs. */
    char buf[1024];
    snprintf(buf, sizeof(buf), "-I%s", val);
    cpp_add_arg(buf);
}


void SetWarning(option *arg, char *value) 
{
    parse_warning_option(value);
}


void DispInfo(option *arg, char *val)
{
    option *cur = &sccz80_opts[0];
    info();

    option_list(cur);

    exit(1);
}

void DispVersion(char* arg)
{
    info();
    exit(1);
}




/*
 *      This routine called via atexit to clean up memory
 */

void atexit_deallocate(void)
{
    FREENULL(litq);
    FREENULL(dubq);
    FREENULL(tempq);
    FREENULL(glbq);
    FREENULL(loctab);
    FREENULL(wqueue);
//    FREENULL(swnext);
    FREENULL(gotoq);
}

void* mymalloc(size_t size)
{
    void* ptr;

    if ((ptr = calloc(size, 1)) != NULL)
        return ptr;
    else {
        fprintf(stderr, "Out of memory...\n");
        exit(1);
    }
    return 0; /* Sigh */
}

