/*
 *      Small C+ Compiler -
 *
 *      Main() part
 *
 */

#include "../config.h"
#include "ccdefs.h"
/* MinGW <sys/stat.h> includes <io.h>. <io.h> declares int eof(int),
   and sccz80 already has extern int eof. */
#define eof sccz80_mingw_io_eof
#include <sys/stat.h>
#undef eof
#ifdef _WIN32
#include <time.h>
#include <process.h>
#endif

#if !defined(S_ISREG)
#define S_ISREG(m) (((m) & S_IFMT) == S_IFREG)
#endif

#if defined(__MSDOS__) && defined(__TURBOC__)
extern unsigned _stklen = 8192U; /* Default stack size 4096 bytes is too small. */
#endif

static char   *c_output_extension = "asm";
static char   *c_output_file = NULL;
static int     c_debug_adb_file = 0;
static int     c_debug_adb_defc = 0;
       char    c_debug_entry_points = 0;
int     c_banked_style = BANKED_STYLE_REGULAR;


static int      gargc; /* global copies of command line args */
static char   **gargv;
static SYMBOL  *savecurr;    /* copy of currfn for #include */
static int      saveline;    /* copy of lineno  "    " */
static int      saveinfn;    /* copy of infunc  "    " */
static int      filenum; /* next argument to be used */

UT_string       *debug_utstr;
UT_string       *debug2_utstr;

static Type *type_double4 = &(Type){ KIND_DOUBLE, 4, 0, .len=1 }; 
static Type *type_double8 = &(Type){ KIND_DOUBLE, 8, 0, .len=1 }; 

char Filenorig[FILENAME_LEN + 1];
static char output_name[FILENAME_LEN + 1];
/* The destination is created only when compilation finishes. An abort
   must not truncate -o, because that file may also be an include. */
static int output_publish;
static int output_exists;
static dev_t output_dev;
static ino_t output_ino;


int c_notaltreg; /* No alternate registers */
int c_standard_escapecodes = 0; /* \n = 13, \r = 10; consoles treat CR as newline */
int c_disable_builtins = 0;
int c_cline_directive = 0;
int c_cpu = CPU_Z80;
int c_params_offset = 2;
int c_old_diagnostic_fmt = 0;
char *c_zcc_opt = "zcc_opt.def";

/* Settings for genmath + math48 */
int c_fp_mantissa_bytes = 5;
int c_fp_exponent_bias = 128;
int c_fp_fudge_offset = 0;    // Fudge offset for z88math - it starts pickup from FA+1
int c_fp_size = 6;

enum maths_mode c_maths_mode = MATHS_Z80;

uint32_t c_speed_optimisation = OPT_RSHIFT32|OPT_LSHIFT32|OPT_INT_COMPARE;

char *c_rodata_section = "rodata_compiler";
char *c_data_section = "data_compiler";
char *c_bss_section = "bss_compiler";
char *c_code_section = "code_compiler";
char *c_init_section = "code_crt_init";
char *c_home_section = "code_home";

#include "option.h"



static void dumpsymdebug(void);
static void dumpdebug(void);
static void dumpfns(void);
static void write_fp_format(void);
static void dumpvars(void);
static void parse(void);
static void errsummary(void);
static char *nextarg(int n, char *s, size_t size);
static void setup_sym(void);
static void info(void);
static void openout(void);

static void SetWarning(option *arg, char* val);
static void SetDefine(option *arg, char *val);
static void SetUndefine(option *arg, char *val);
static void SetIncludePath(option *arg, char *val);
static void DispInfo(option *arg, char *val);
static void opt_code_speed(option *arg, char* val);
static void atexit_deallocate(void);

/* Swallowed no-op flags: options meaningful only to the sdcc/80cc backends
   (e.g. from the --math-cpc alias) that sccz80 must accept and ignore rather
   than reject as unknown. */
static int c_ignored_flag;

static option  sccz80_opts[] = {
    { 'v', "verbose", OPT_BOOL, "Be verbose", &c_verbose, NULL, 0 },
    { 'h', "help", OPT_FUNCTION|OPT_BOOL, "Show this help page", NULL, DispInfo, 0 },
    { 'o', "output", OPT_STRING, "Set the output filename", &c_output_file, NULL, 0 },
    { 0, "", OPT_HEADER, "CPU Targetting:", NULL, NULL, 0 },
    { 0, "m8080", OPT_ASSIGN|OPT_INT, "Generate output for the i8080", &c_cpu, NULL, CPU_8080 },
    { 0, "m8085", OPT_ASSIGN|OPT_INT, "Generate output for the i8085", &c_cpu, NULL, CPU_8085 },
    { 0, "mvm1", OPT_ASSIGN|OPT_INT, "Generate output for the KR580VM1", &c_cpu, NULL, CPU_KR580VM1 },
    { 0, "mez80_z80", OPT_ASSIGN|OPT_INT, "Generate output for the ez80 in z80 mode", &c_cpu, NULL, CPU_EZ80_Z80 },
    { 0, "mz80", OPT_ASSIGN|OPT_INT, "Generate output for the z80", &c_cpu, NULL, CPU_Z80 },
    { 0, "mz80n", OPT_ASSIGN|OPT_INT, "Generate output for the z80n", &c_cpu, NULL, CPU_Z80N },
    { 0, "mz180", OPT_ASSIGN|OPT_INT, "Generate output for the z180", &c_cpu, NULL, CPU_Z180 },
    { 0, "mr2ka", OPT_ASSIGN|OPT_INT, "Generate output for the Rabbit 2000A", &c_cpu, NULL, CPU_R2KA },
    { 0, "mr3k", OPT_ASSIGN|OPT_INT, "Generate output for the Rabbit 3000", &c_cpu, NULL, CPU_R3K },
    { 0, "mr4k", OPT_ASSIGN|OPT_INT, "Generate output for the Rabbit 4000", &c_cpu, NULL, CPU_R4K },
    { 0, "mr6k", OPT_ASSIGN|OPT_INT, "Generate output for the Rabbit 4000", &c_cpu, NULL, CPU_R4K|CPU_R6K },
    { 0, "mgbz80", OPT_ASSIGN|OPT_INT, "Generate output for the Gameboy CPU", &c_cpu, NULL, CPU_GBZ80 },
    { 0, "mkc160", OPT_ASSIGN|OPT_INT, "Generate output for the KC160", &c_cpu, NULL, CPU_KC160 },
    { 0, "mr800", OPT_ASSIGN|OPT_INT, "Generate output for the R800", &c_cpu, NULL, CPU_R800 },
    { 0, "", OPT_HEADER, "Code generation options", NULL, NULL, 0 },
    { 0, "unsigned", OPT_BOOL, "Make all types unsigned", &c_default_unsigned, NULL, 0 },
    { 0, "disable-builtins", OPT_BOOL|OPT_DOUBLE_DASH, "Disable builtin functions",&c_disable_builtins, NULL, 0},
    { 0, "reserve-regs-iy", OPT_BOOL|OPT_DOUBLE_DASH, "(ignored) sdcc/80cc register-reservation flag", &c_ignored_flag, NULL, 0},
    { 0, "reserve-regs-ix", OPT_BOOL|OPT_DOUBLE_DASH, "(ignored) sdcc/80cc register-reservation flag", &c_ignored_flag, NULL, 0},
    { 0, "params-offset", OPT_INT, "=<num> Base offset for the function parameters (default: 2)",&c_params_offset,NULL, 0},
    { 0, "doublestr", OPT_BOOL, "Store FP constants as strings", &c_double_strings, NULL, 0 },
    { 0, "math-z88", OPT_ASSIGN|OPT_INT, "(deprecated) Make FP constants match z88", &c_maths_mode, NULL, MATHS_Z88 },
    { 0, "banked-style=regular", OPT_ASSIGN|OPT_INT, "Use regular banked calling style", &c_banked_style, NULL, BANKED_STYLE_REGULAR },
    { 0, "banked-style=ti", OPT_ASSIGN|OPT_INT, "Use ticalc banked calling style", &c_banked_style, NULL, BANKED_STYLE_TICALC },
    
    { 0, "fp-exponent-bias", OPT_INT, "=<num> FP exponent bias (default: 128)", &c_fp_exponent_bias, NULL, 0 },
    { 0, "fp-mantissa-size", OPT_INT, "=<num> FP mantissa size (default: 5 bytes)", &c_fp_mantissa_bytes, NULL, 0 },
    { 0, "fp-mode=z80", OPT_ASSIGN|OPT_INT, "Use 48 bit doubles", &c_maths_mode, NULL, MATHS_Z80 },
    { 0, "fp-mode=ieee", OPT_ASSIGN|OPT_INT, "Use 32 bit IEEE doubles", &c_maths_mode, NULL, MATHS_IEEE },
    { 0, "fp-mode=mbf32", OPT_ASSIGN|OPT_INT, "Use 32 bit Microsoft Binary format", &c_maths_mode, NULL, MATHS_MBFS },
    { 0, "fp-mode=mbf40", OPT_ASSIGN|OPT_INT, "Use 40 bit Microsoft binary format", &c_maths_mode, NULL, MATHS_MBF40 },
    { 0, "fp-mode=mbf64", OPT_ASSIGN|OPT_INT, "Use 64 bit Microsoft binary format", &c_maths_mode, NULL, MATHS_MBF64 },
    { 0, "fp-mode=z88", OPT_ASSIGN|OPT_INT, "Use 40 bit z88 doubles", &c_maths_mode, NULL, MATHS_Z88 },
    { 0, "fp-mode=am9511", OPT_ASSIGN|OPT_INT, "Use 32 bit AM9511 doubles", &c_maths_mode, NULL, MATHS_AM9511 },
    
    { 0, "noaltreg", OPT_BOOL, "Try not to use the alternative register set", &c_notaltreg, NULL, 0 },
    { 0, "standard-escape-chars", OPT_BOOL, "Use standard mappings for \\r and \\n", &c_standard_escapecodes, NULL, 0},
    { 0, "set-r2l-by-default", OPT_BOOL, "Use r->l calling convention by default", &c_use_r2l_calling_convention, NULL, 0 },
    { 0, "constseg", OPT_STRING|OPT_DOUBLE_DASH, "=<name> Set the const section name", &c_rodata_section, NULL, 0 },
    { 0, "codeseg", OPT_STRING|OPT_DOUBLE_DASH, "=<name> Set the code section name", &c_code_section, NULL, 0 },
    { 0, "bssseg", OPT_STRING|OPT_DOUBLE_DASH, "=<name> Set the bss section name", &c_bss_section, NULL, 0 },
    { 0, "dataseg", OPT_STRING|OPT_DOUBLE_DASH, "=<name> Set the data section name", &c_data_section, NULL, 0 },
    { 0, "initseg", OPT_STRING|OPT_DOUBLE_DASH, "=<name> Set the initialisation section name", &c_init_section, NULL, 0 },
    { 0, "gcline", OPT_BOOL, "Generate C_LINE directives", &c_cline_directive, NULL, 0 },
    { 0, "opt-code-speed", OPT_FUNCTION|OPT_STRING|OPT_DOUBLE_DASH, "Optimise for speed not size", NULL, opt_code_speed, 0},
    { 0, "zcc-opt", OPT_STRING, "Location for zcc_opt.def", &c_zcc_opt, NULL, (intptr_t)(void *)"zcc_opt.def"},

    { 0, "", OPT_HEADER, "Error/warning handling:", NULL, NULL, 0 },
    { 0, "stop-on-error", OPT_BOOL, "Stop on any error", &c_errstop, NULL, 0 },
    { 0, "old-diagnostic-format", OPT_BOOL|OPT_DOUBLE_DASH, "Use old style diagnostic messages", &c_old_diagnostic_fmt, NULL, 0 },
    { 0, "W", OPT_FUNCTION, "<type> Enable a class of warnings", NULL,  SetWarning, 0 },
    { 0, "", OPT_HEADER, "Debugging options", NULL, NULL, 0 },
    { 0, "debug-sect", OPT_BOOL, "Create adb/cdb debug section", &c_debug_adb_file, NULL, 0 },
    { 0, "debug-defc", OPT_BOOL, "Create adb/cdb debug defc", &c_debug_adb_defc, NULL, 0 },
    { 0, "cc", OPT_BOOL, "Intersperse the assembler output with the source C code", &c_intermix_ccode, NULL, 0 },
    { 0, "intlog", OPT_INT, "=<val> Enable some extra logging", &debuglevel, NULL, 0 },
    { 0, "ext", OPT_STRING, "=<ext> Set the file extension for the generated output", &c_output_extension, NULL, 0 },
    { 0, "D", OPT_FUNCTION, "Define a preprocessor directive", NULL, SetDefine, 0 },
    { 0, "U", OPT_FUNCTION, "Undefine a preprocessor directive", NULL, SetUndefine, 0 },
    { 0, "I", OPT_FUNCTION, "Add an include path (forwarded to the preprocessor)", NULL, SetIncludePath, 0 },
    { 0, "c1mode", OPT_BOOL|OPT_DOUBLE_DASH, "Input is already preprocessed; skip the internal ucpp invocation", &c_c1mode, NULL, 0 },
    { 0, "cpp", OPT_STRING|OPT_DOUBLE_DASH, "=<path> Override the preprocessor binary (default z88dk-ucpp)", &c_cpp_exe, NULL, 0 },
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
    litq = MALLOC(FNLITQ); /* literals, dumped at the end */
    tempq = MALLOC(LITABSZ); /* Temp strings... */
    glbq = MALLOC(LITABSZ); /* Used for glb lits, dumped now */
    symtab = NULL;
    loctab = MALLOC(NUMLOC * sizeof(SYMBOL));
    wqueue = MALLOC(NUMWHILE * sizeof(WHILE_TAB));
    /* Entries are stored at indexes 1..NUMGOTO. */
    gotoq = MALLOC((NUMGOTO + 1) * sizeof(GOTO_TAB));

    swnext = MALLOC(NUMCASE * sizeof(SW_TAB));
    swend = swnext + (NUMCASE - 1);

    stage = MALLOC(STAGESIZE);
    stagelast = stage + STAGELIMIT;


    glbcnt = 0; /* clear global symbols */
    locptr = STARTLOC; /* clear local symbols */
    wqptr = wqueue; /* clear while queue */
    gltptr = 0; /* clear literal pools */
    *litq = 0; /* First entry in literal queue is zero */
    litptr = 1; /* So miniprintf search works */

    Zsp = /* stack ptr (relative) */
        errcnt = /* no errors */
        c_errstop = /* keep going after an error */
        eof = /* not eof yet */
        ncmp = /* no open compound states */
        lastst = /* not first file to asm */
        lineno = /* no lines read from file */
        infunc = /* not in function now */
        0; /*  ...all set to zero.... */

    stagenext = NULL; /* direct output mode */

    input = /* no input file */
        inpt2 = /* or include file */
        saveout = /* no diverted output */
        output = NULL; /* no open units */

    currfn = NULL; /* no function yet */
    macptr = cmode = 1; /* clear macro pool and enable preprocessing */
    ncomp = need_floatpack = 0;
    c_default_unsigned = NO;
    nxtlab = 0;/* start numbers at lowest possible */
    c_intermix_ccode = 0; /* don't include the C text as comments */
    c_errstop =0;  /* don't stop after errors */
    c_verbose = 0;
    c_double_strings = 0;
    c_notaltreg = NO;
    debuglevel = NO;
    c_use_r2l_calling_convention = NO;

    setup_sym(); /* define some symbols */
    /* Parse the command line options */
    atexit(atexit_deallocate); /* To free everything */
    clear();
    filenum = 0;
    gargc = option_parse(sccz80_opts, argc, argv);
    clear();

    if (gargc == 0) {
        info();
        exit(1);
    }
    if (gargc != 1) {
        int i;
        for (i = 0; i < gargc; i++) {
            if (gargv[i][0] == '-') {
                fprintf(stderr, "Unknown option %s\n", gargv[i]);
                exit(1);
            }
        }
        fprintf(stderr, "Expected one source file\n");
        exit(1);
    }
    if (gargv[0][0] == '-')
        exit(1);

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

    if (c_fp_mantissa_bytes < 1 ||
        c_fp_mantissa_bytes > MAX_MANTISSA_SIZE - c_fp_fudge_offset) {
        fprintf(stderr, "Option -fp-mantissa-size is out of range\n");
        exit(1);
    }

    if ( c_debug_adb_file || c_debug_adb_defc ) {
        c_cline_directive = 1;
        c_debug_entry_points = 1;
    }


    if ( c_cpu == CPU_8080 ) {
        c_notaltreg = 1;
        WriteDefined("CPU_8080", 1);
    }

    if ( c_cpu == CPU_8085 ) {
        c_notaltreg = 1;
        WriteDefined("CPU_8085", 1);
    }

    if ( c_cpu == CPU_KR580VM1 ) {
        c_notaltreg = 1;
        WriteDefined("CPU_KR580VM1", 1);
    }

    if ( c_cpu == CPU_GBZ80 ) {
        c_notaltreg = 1;
        WriteDefined("CPU_GBZ80", 1);
    }

    utstring_new(debug_utstr);
    utstring_new(debug2_utstr);

    litlab = getlabel(); /* Get labels for function lits*/
    openout(); /* get the output file */
    openin(); /* and initial input file */
    gen_file_header(); /* intro code */
    parse(); /* process ALL input */




    gen_switch_section(c_bss_section);
    gen_switch_section(c_code_section);
    outstr("; --- Start of Optimiser additions ---\n\n");
    /* dump literal queues, with label */
    /* litq starts from 1, so literp has to be -1 */
    dumplits(0, YES, litptr - 1, litlab, litq + 1);
    write_constant_queue();
    dumpvars();
    dumpfns();
    write_fp_format();

    if ( c_debug_adb_defc ) {
        dumpsymdebug();
    }
    if ( c_debug_adb_file ) {
        dumpdebug();
    }

    gen_file_footer(); /* follow-up code */
    check_if_nest();
    output_publish = 1;
    closeout();
    errsummary(); /* summarize errors */
    if (errcnt)
        exit(1);
    exit(0);
}

/*
 *      Abort compilation
 */
void ccabort(void)
{
    if (inpt2 != NULL)
        endinclude();
    if (input != NULL) {
        if (input_is_pipe)
            cpp_close(input);
        else
            fclose(input);
        input = NULL;
    }
    closeout();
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
    while (eof == 0) { /* do until no more input */
        if (dodeclare(STATIK)) {
            ;
        } else if ( amatch("__addressmod")) {
            parse_addressmod();
        } else if (ch() == '#') {
            if (match("#asm")) {
                doasm();
            } else if (match("#include")) {
                doinclude();
            } else if (match("#define")) {
                addmac();
            } else {
                clear();
                blanks();
            }
        } else {
            declare_func_kr();
        }
        blanks(); /* force eof if pending */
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

char *nextarg(int n, char* s, size_t size)
{
    if (n < 0 || n >= gargc)
        return NULL;
    if (gargv[n][0] == '\0')
        return NULL;
    if (!copy_fit(s, size, gargv[n])) {
        fprintf(stderr, "File name is too long\n");
        exit(1);
    }
    return s;
}

/*
 * make a few preliminary entries in the symbol table
 */

void setup_sym(void)
{
    defmac("Z80");
    defmac("SMALL_C");
    /* C11 6.10.8.3. ucpp owns #if on a direct compile. #ifdef in
       --c1mode reads the symbol table, so the macro is recorded there too. */
    defmac("__STDC_NO_VLA__=1");
    defmac("__STDC_NO_ATOMICS__=1");
    defmac("__STDC_NO_COMPLEX__=1");
    defmac("__STDC_NO_THREADS__=1");
    /* ucpp owns #ifdef on a direct compile. These macros are the ones
       this compiler predefines; user -D/-U are appended after them. */
    cpp_add_arg("-DZ80");
    cpp_add_arg("-DSMALL_C");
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


static void dumpdebug(void)
{
    const char *debug = utstring_body(debug_utstr);
    const char *end = NULL;

    gen_switch_section("__ADBDEBUG");
    while ( ( end = strchr(debug,'\n')) != NULL ) {
        defmesg();
        outfmt("%.*s\\n\"\n", end - debug, debug);
        debug = end+1;        
    }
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
            if ( ptr->ident == ID_MACRO )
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
    /*
     * Now, we're gonna use #pragma define _FAR_PTR to indicate whether we need
     * far stuff - this has to go with a -D_FAR_PTR from the compile line
     * as well for everything to work just right, so if we find this then
     * we can indicate to the startup code via zcc_opt.def what the scam
     * is - this could be used for eg. to allocate space for file structures
     * etc
     */
    if ((ptr = findglb("_FAR_PTR")) && ptr->ident == ID_MACRO) {
        fprintf(fp, "\nIF !NEED_farstartup\n");
        fprintf(fp, "\tDEFINE NEED_farstartup\n");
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
            if ( ident == ID_ENUM || ident == ID_MACRO || ident == ID_GOTOLABEL )
                continue;
            if ( type == KIND_FUNC || type == KIND_PORT8 || type == KIND_PORT16 )
                continue;
            if ( storage == TYPDEF ||  storage == EXTERNAL ) 
                continue;
            if ( type == KIND_ENUM )
                continue;
            /* A file-scope tentative array with external linkage and a
               complete element type is one element (C90 6.7.2). A static
               array that is still incomplete is a constraint violation.
               extern stays incomplete so another unit can define it. */
            if (ptr->ctype->size < 0 && storage == STATIK && ident == ID_VARIABLE
                && type == KIND_ARRAY && ptr->ctype->ptr
                && ptr->ctype->ptr->size > 0) {
                ptr->ctype->len = 1;
                ptr->ctype->size = ptr->ctype->ptr->size;
            }
            if ( ptr->ctype->size == -1 ) {
                if (storage == LSTATIC && ident == ID_VARIABLE && type == KIND_ARRAY)
                    errorfmt("Array size missing in '%s'", 0, ptr->name);
                continue;
            }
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
#ifdef _WIN32
/* msys2 tmpfile() returns NULL. Same pattern as callfunc.c. */
static char **output_temps;
static int output_temps_num;

static void cleanup_output_temps(void)
{
    int i;

    for (i = 0; i < output_temps_num; i++) {
        unlink(output_temps[i]);
        free(output_temps[i]);
    }
}

static FILE *output_tmpfile(void)
{
    static char prefix[FILENAME_MAX + 1];
    static int inited = 0;
    char *tmpnam_path;
    char *saved;
    FILE *fp;

    if (!inited) {
        snprintf(prefix, sizeof(prefix), "sccz80%08X%04X",
            (unsigned)_getpid(), ((unsigned)time(NULL)) & 0xffffu);
        inited = 1;
        atexit(cleanup_output_temps);
    }
    tmpnam_path = _tempnam(".\\", prefix);
    if (tmpnam_path == NULL) {
        fprintf(stderr, "Cannot create temporary file\n");
        exit(1);
    }
    saved = strdup(tmpnam_path);
    free(tmpnam_path);
    if (saved == NULL) {
        fprintf(stderr, "Cannot create temporary file\n");
        exit(1);
    }
    output_temps = realloc(output_temps, (output_temps_num + 1) * sizeof(output_temps[0]));
    if (output_temps == NULL) {
        fprintf(stderr, "Cannot create temporary file\n");
        exit(1);
    }
    output_temps[output_temps_num++] = saved;
    fp = fopen(saved, "w+");
    if (fp == NULL) {
        fprintf(stderr, "Cannot create temporary file\n");
        exit(1);
    }
    return fp;
}
#else
static FILE *output_tmpfile(void)
{
    return tmpfile();
}
#endif

static int same_existing_file(const struct stat *a, const char *path)
{
    struct stat b;

    if (stat(path, &b) != 0)
        return 0;
    if (a->st_ino == 0 || b.st_ino == 0)
        return 0;
    return a->st_dev == b.st_dev && a->st_ino == b.st_ino;
}

/* #line names from ucpp include the quotes. The raw #include path does not. */
void refuse_include_output(const char *name)
{
    char buf[FILENAME_LEN + 1];
    const char *cp = name;
    size_t n;
    struct stat st;

    if (name == NULL || output_name[0] == '\0' || name[0] == '\0')
        return;
    n = strlen(name);
    if (n >= 2 && name[0] == '"' && name[n - 1] == '"') {
        n -= 2;
        if (n >= sizeof(buf))
            return;
        memcpy(buf, name + 1, n);
        buf[n] = '\0';
        cp = buf;
    }
    if (cp[0] == '\0')
        return;
    if (strcmp(cp, output_name) == 0 ||
        (stat(cp, &st) == 0 && output_exists && st.st_ino != 0 &&
         st.st_dev == output_dev && st.st_ino == output_ino)) {
        fprintf(stderr, "Output file is the same as an include file: %s\n", cp);
        ccabort();
    }
}

void openout(void)
{
    char filen2[FILENAME_LEN + 1];
    char outpath[FILENAME_LEN + 1];
    char extension[FILENAME_LEN+1];
    struct stat src_st;

    snprintf(extension,sizeof(extension),".%s",c_output_extension);
    clear(); /* erase line */
    output = 0; /* start with none */
    output_name[0] = '\0';
    if (nextarg(filenum, filen2, sizeof(filen2)) == NULL)
        return;
    /* stat before open: a fifo would block inside fopen. */
    if (stat(filen2, &src_st) != 0) {
        fprintf(stderr, "Cannot open source file: %s\n", filen2);
        exit(1);
    }
    if (!S_ISREG(src_st.st_mode)) {
        fprintf(stderr, "Not a regular file: %s\n", filen2);
        exit(1);
    }

    /* copy file name to string */
    strcpy(Filename, filen2);

    if ( c_output_file != NULL ) {
        if (!copy_fit(outpath, sizeof(outpath), c_output_file)) {
            fprintf(stderr, "File name is too long\n");
            exit(1);
        }
    } else {
        strcpy(Filenorig, filen2);
        if (!copy_fit(outpath, sizeof(outpath), filen2)) {
            fprintf(stderr, "File name is too long\n");
            exit(1);
        }
        changesuffix(outpath, sizeof(outpath), extension); /* Change appendix to .asm */
    }
    if (strcmp(outpath, filen2) == 0 || same_existing_file(&src_st, outpath)) {
        fprintf(stderr, "Output file is the same as the input file: %s\n", outpath);
        exit(1);
    }
    output_exists = 0;
    output_publish = 0;
    {
        struct stat out_st;

        if (stat(outpath, &out_st) == 0 && out_st.st_ino != 0) {
            output_exists = 1;
            output_dev = out_st.st_dev;
            output_ino = out_st.st_ino;
        }
    }
    if (!copy_fit(output_name, sizeof(output_name), outpath)) {
        fprintf(stderr, "File name is too long\n");
        exit(1);
    }
    if ((output = output_tmpfile()) == NULL) {
        fprintf(stderr, "Cannot create temporary file\n");
        exit(1);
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
        if (eof)
            break; /* if user said none */
        /* Deleted hopefully irrelevant code */
        if (Filename[0] == '-') {
            if (ncomp == 0)
                info();
            exit(1);
        }
        /* A raw .c file is read through z88dk-ucpp. --c1mode is the
           zcc path: the driver already ran ucpp, so open the file. */
        if (c_c1mode) {
            struct stat st;

            if (stat(Filename, &st) != 0) {
                fprintf(stderr, "Can't open: %s\n", Filename);
                exit(1);
            }
            if (!S_ISREG(st.st_mode)) {
                fprintf(stderr, "Not a regular file: %s\n", Filename);
                exit(1);
            }
            if ((input = fopen(Filename, "r")) == NULL) {
                fprintf(stderr, "Can't open: %s\n", Filename);
                exit(1);
            }
            input_is_pipe = 0;
        } else {
            input = cpp_open(c_cpp_exe, Filename);
            if (input == NULL)
                exit(1);
            input_is_pipe = 1;
        }
        {
            unsigned char bombuf[4];
            unsigned char utf8bom[] = { 0xef, 0xbb, 0xbf };
            if (c_verbose)
                fprintf(stderr, "Compiling: %s\n", Filename);
            ncomp++;
            /* ucpp does not emit a BOM. rewind is not valid on a pipe. */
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
 *      Open an include file
 */
void doinclude(void)
{
    char name[FILENAME_LEN + 1], *cp;

    blanks(); /* skip over to name */
    if (c_verbose) {
        toconsole();
        outstr(line);
        nl();
        tofile();
    }

    if (inpt2) {
        errorfmt("Can't nest include files", 1);
    } else {
        /* ignore quotes or angle brackets round file name */
        if (!copy_fit(name, sizeof(name), line + lptr)) {
            fprintf(stderr, "File name is too long\n");
            exit(1);
        }
        cp = name;
        if ((*cp == '"' || *cp == '<') && strlen(cp) >= 2) {
            size_t n = strlen(cp);
            if (cp[n - 1] == '"' || cp[n - 1] == '>')
                cp[n - 1] = '\0';
            ++cp;
        }
        {
            struct stat st;
            if (stat(cp, &st) != 0) {
                fprintf(stderr, "Can't open include file: %s\n", cp);
                closeout();
                exit(1);
            }
            if (!S_ISREG(st.st_mode)) {
                fprintf(stderr, "Not a regular file: %s\n", cp);
                closeout();
                exit(1);
            }
            refuse_include_output(cp);
        }
        if (!copy_fit(include_name, FILENAME_LEN + 1, cp)) {
            fprintf(stderr, "File name is too long\n");
            exit(1);
        }
        if ((inpt2 = fopen(cp, "r")) == NULL) {
            fprintf(stderr, "Can't open include file: %s\n", cp);
            include_name[0] = '\0';
            closeout();
            exit(1);
        } else {
            saveline = lineno;
            savecurr = currfn;
            saveinfn = infunc;
            newfile();
        }
    }
    clear(); /* clear rest of line */
    /* so next read will come from */
    /* new file (if open) */
}

/*
 *      Close an include file
 */
void endinclude(void)
{
    if (c_verbose) {
        toconsole();
        outstr("#end include\n");
        tofile();
    }

    inpt2 = 0;
    include_name[0] = '\0';
    lineno = saveline;
    currfn = savecurr;
    infunc = saveinfn;
}

/*
 *      Close the output file
 */
void closeout(void)
{
    FILE *dest;
    int c;
    int bad;

    tofile(); /* if diverted, return to file */
    if (output == NULL)
        return;
    if (!output_publish) {
        fclose(output);
        output = NULL;
        return;
    }
    bad = ferror(output);
    if (fflush(output) != 0)
        bad = 1;
    if (bad) {
        fprintf(stderr, "Cannot write output file: %s\n",
            output_name[0] ? output_name : "(unknown)");
        fclose(output);
        output = NULL;
        exit(1);
    }
    rewind(output);
    dest = fopen(output_name, "w");
    if (dest == NULL) {
        fprintf(stderr, "Cannot open output file: %s\n", output_name);
        fclose(output);
        output = NULL;
        exit(1);
    }
    while ((c = fgetc(output)) != EOF) {
        if (fputc(c, dest) == EOF) {
            bad = 1;
            break;
        }
    }
    if (ferror(output))
        bad = 1;
    if (fflush(dest) != 0 || ferror(dest) || fclose(dest) != 0)
        bad = 1;
    fclose(output);
    output = NULL;
    output_publish = 0;
    if (bad) {
        fprintf(stderr, "Cannot write output file: %s\n",
            output_name[0] ? output_name : "(unknown)");
        exit(1);
    }
}




static void opt_code_speed(option *arg, char* val)
{
    char   *ptr;

    if (val == NULL || val[0] == '\0') {
        fprintf(stderr, "Option --opt-code-speed requires a value\n");
        exit(1);
    }
    ptr = val - 1;

    c_speed_optimisation = 0;

    do {
        ptr++;
        if ( strncmp(ptr,"all",3) == 0 ) {
            c_speed_optimisation = ~0;
            break;
        } else if ( strncmp(ptr, "lshift32", 8) == 0 ) {
            c_speed_optimisation |= OPT_LSHIFT32;
        } else if ( strncmp(ptr, "rshift32", 8) == 0 ) {
            c_speed_optimisation |= OPT_RSHIFT32;
        } else if ( strncmp(ptr, "add32", 5) == 0 ) {
            c_speed_optimisation |= OPT_ADD32;
        } else if ( strncmp(ptr, "sub32", 5) == 0 ) {
            c_speed_optimisation |= OPT_SUB32;
        } else if ( strncmp(ptr, "sub16", 5) == 0 ) {
            c_speed_optimisation |= OPT_SUB16;
        } else if ( strncmp(ptr, "intcompare", 10) == 0 ) {
            c_speed_optimisation |= OPT_INT_COMPARE;
        } else if ( strncmp(ptr, "charcompare", 10) == 0 ) {
            c_speed_optimisation |= OPT_CHAR_COMPARE;
        } else if ( strncmp(ptr, "longcompare", 11) == 0 ) {
            c_speed_optimisation |= OPT_LONG_COMPARE;
        } else if ( strncmp(ptr, "ucharmult", 9) == 0 ) {
            c_speed_optimisation |= OPT_UCHAR_MULT;
        } else if ( strncmp(ptr, "floatconst", 10) == 0 ) {
            c_speed_optimisation |= OPT_DOUBLE_CONST;
        } else if ( strncmp(ptr, "constmul", 8) == 0 ) {
            c_speed_optimisation |= OPT_CONST_MUL;
        } else if ( strncmp(ptr, "switchbyte", 10) == 0 ) {
            c_speed_optimisation |= OPT_SWITCH_BYTE;
        }
    } while ( (ptr = strchr(ptr, ',')) != NULL );
}



static void forward_cpp_arg(const char *flag, const char *val, const char *too_long)
{
    size_t need = strlen(flag) + strlen(val) + 1;
    char *buf;
    int n;

    if (need > LINESIZE) {
        fprintf(stderr, "%s\n", too_long);
        exit(1);
    }
    buf = malloc(need);
    if (buf == NULL) {
        fprintf(stderr, "%s\n", too_long);
        exit(1);
    }
    n = snprintf(buf, need, "%s%s", flag, val);
    if (n < 0 || (size_t)n >= need) {
        free(buf);
        fprintf(stderr, "%s\n", too_long);
        exit(1);
    }
    cpp_add_arg(buf);
    free(buf);
}

void SetDefine(option *arg, char* val)
{
    if (val == NULL || val[0] == '\0' || val[0] == '-') {
        fprintf(stderr, "Option -D requires a value\n");
        exit(1);
    }
    forward_cpp_arg("-D", val, "Macro definition is too long");
    /* Still recorded for --c1mode, where this compiler's own #ifdef runs. */
    defmac(val);
}

void SetUndefine(option *arg, char* val)
{
    if (val == NULL || val[0] == '\0' || val[0] == '-') {
        fprintf(stderr, "Option -U requires a value\n");
        exit(1);
    }
    forward_cpp_arg("-U", val, "Macro definition is too long");
    if (!copy_fit(line, LINESIZE, val)) {
        fprintf(stderr, "Macro definition is too long\n");
        exit(1);
    }
    delmac();
}

/* -I-incdir is a path. -I -o is the next option, and is not a path. */
static int looks_like_option(const char *val)
{
    const option *o;
    const char *p;

    if (val == NULL || val[0] != '-')
        return 0;
    p = val + 1;
    if (*p == '-')
        ++p;
    if (*p == '\0')
        return 1;
    for (o = sccz80_opts; o->description != NULL; ++o) {
        size_t n;

        if (o->type & OPT_HEADER)
            continue;
        if (o->short_name && p[0] == o->short_name && p[1] == '\0')
            return 1;
        if (o->long_name == NULL || o->long_name[0] == '\0')
            continue;
        n = strlen(o->long_name);
        if (strncmp(p, o->long_name, n) != 0)
            continue;
        /* -D and -D=name are options. -DEBUG is a path. */
        if (p[n] == '\0' || p[n] == '=')
            return 1;
    }
    return 0;
}

void SetIncludePath(option *arg, char *val)
{
    if (val == NULL || val[0] == '\0' || looks_like_option(val)) {
        fprintf(stderr, "Option -I requires a value\n");
        exit(1);
    }
    forward_cpp_arg("-I", val, "Include path is too long");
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
    FREENULL(tempq);
    FREENULL(glbq);
    FREENULL(loctab);
    FREENULL(wqueue);
//    FREENULL(swnext);
    FREENULL(stage);
    FREENULL(gotoq);
    free_section_names();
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

