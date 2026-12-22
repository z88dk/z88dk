/*
 *      Small C+ Compiler
 *
 *      All those nasty static variables!
 *
 *      I'm starting to split these up once more and stick them in
 *      the relevant files..
 *
 *      $Id: data.c,v 1.44 2016-09-01 04:08:32 aralbrec Exp $
 */

#include "../config.h"
#include "ccdefs.h"

/*      Now reserve some storage words          */

char amivers[] = "$VER: 80cc " Z88DK_VERSION;
char titlec[] = "80cc - z80 family Crosscompiler ";
char Banner[] = "* * * * *  80cc z88dk * * * * *";
char Version[] = "  Version: " Z88DK_VERSION;

SYMBOL *symtab, *loctab; /* global and local symbol tables */
SYMBOL *locptr; /* ptrs to next entries */
int glbcnt; /* number of globals used */


WHILE_TAB* wqueue; /* start of while queue */
WHILE_TAB* wqptr; /* ptr to next entry */
char pending_loop_name[LOOPNAMES]; /* a label just parsed: names the loop or switch that follows */
char loop_name_next[LOOPNAMES];   /* the name addwhile gives the entry it is about to add */

unsigned char *litq, *dubq; /* literal pool */
unsigned char* glbq; /* global literal queue */
unsigned char* tempq; /* Temp store string lits */
int gltptr, litptr, dubptr; /* index of next entry */


SW_TAB* swnext; /* address of next entry in switch table */
SW_TAB* swend; /* address of last entry in switch table */

char line[LINESIZE]; /* parsing buffer */
int lptr; /* index into line[] */
char Filename[FILENAME_LEN + 1]; /* original file name */

/*      Misc storage    */

/* My stuff for LIB of long common functions */

int need_floatpack, ncomp;

int stackargs;


int  c_default_unsigned;

int nxtlab, /* next avail label # */
    glblab, /* For initializing global literals */

    litlab, /* label # assigned to literal pool */
    Zsp, /* compiler relative stk ptr */
    ncmp, /* # open compound statements */
    errcnt, /* # errors in compilation */
    c_errstop, /* stop on error */
    c_eof, /* set non-zero on final input eof */
    c_intermix_ccode, /* non-zero to intermix c-source */
    cmode, /* non-zero while parsing c-code */
    /* zero when passing assembly code */
    declared, /* number of local bytes declared, else -1 when done */
    lastst, /* last executed statement type */
    lineno, /* line# in current file */
    infunc, /* "inside function" flag */
    c_verbose; /* Verbose to screen */

int      scope_block; /* */
int      current_block; /* number of the block being parsed */

FILE    *input; /* iob # for input file */
FILE    *output; /* iob # for output file (if any) */
FILE    *saveout; /* holds output ptr when diverted to console */



SYMBOL  *currfn; /* ptr to symtab entry for current fn. */


/*
 * Doms debug variable
 */

int debuglevel;






/* Frame pointer mode: 1 = IX frame (default where IX exists; a function is
   re-rendered against sp when that is smaller or faster), -1 = sp only
   (-fomit-frame-pointer, --reserve-regs-ix, or a CPU without IX). */
int c_framepointer_is_ix;
int c_opt_jr_uncond;     /* --opt-jr-uncond: relax unconditional jp to jr on every CPU with jr */
int c_fn_local_statics;  /* the function being parsed declared a local static */
int c_opt_code_size;     /* --opt-code-size: prefer shorter helper calls to inline sequences */
int c_opt_code_speed_all; /* --opt-code-speed[=all]: expand inline what costs bytes (x / 10) */

/* Platform-reserved index registers: when set, the compiler must not use that
   index register for ANY residency (idx2/idx3/exx-adjacent/LRA-IY homes).
   --reserve-regs-iy leaves at most one index register (IX); --reserve-regs-ix
   also selects sp-mode (unless a later -fframe-pointer overrides) and removes
   IX as the spare index register so, with the default idx3/LRA off, no index
   register is used at all. */
int c_reserve_iy = 0;
int c_reserve_ix = 0;

/* Keep one loop-invariant in the spare index register (the one NOT used as
   the frame pointer). Command-line settable (--idx2-invariant / --no-idx2-
   invariant); `--opt-disable=idx2` forces it off. Resolved per-CPU to
   a concrete register by ir_idx2_reg(). */
int c_idx2_invariant = 1;
/* Second index-register residency (sp-mode only): keep a hot loop-carried
   width-2 word in IY (the free index reg when IX is the idx2 spare), read/
   written via index halves. Opt-in (--idx3, off by default) — targets that
   reserve IY or the exx/shadow set must not enable it. z80/z80n only (index
   halves; z180 traps them). Resolved by ir_idx3_reg(). */
int c_idx3_residency = 0;
/* exx-bank residency (sp-mode only): keep a hot loop-INVARIANT word in the
   alternate register set (accessed via `exx`, read-only so it persists across
   the swap; the compare bridges through A, which `exx` does not swap). This
   frees an index register for a writable loop var — the exx co-design. Opt-in
   (--exx, off by default) — targets that use the exx/shadow set for their own
   purposes must not enable it. z80/z80n only. Resolved by ir_exx_reg(). */
int c_exx_residency = 0;
/* Width-1 byte-register residency: keep a hot loop-carried char accumulator
   in a byte register (C in the no-call BC-clean envelope) instead of a frame
   slot. `--opt-disable=byte-resident` in the environment forces off. */
int c_byte_resident = 1;

/* Word (int) accumulator residency: keep a hot loop-carried width-2
   accumulator in the DE pair instead of a frame slot (the word analog of
   c_byte_resident's E-home). The allocator picks the home; ir_lower gates it
   on a resident-loop region forming (else it reverts to the plain slot, so
   non-clean loops never regress), accumulates via `add hl,de; ex de,hl` with
   a DE-clean signed loop test. DEFAULT ON; --no-word-resident /
   `--opt-disable=word-resident` opts out. */
int c_word_resident = 1;


int c_use_r2l_calling_convention;

/* Phase L1: preprocessor subprocess wiring. Default (c_c1mode == 0)
   has sccz80 spawn `z88dk-ucpp` via popen on the input file. With
   --c1mode the input is opened directly (driver did ucpp itself). */
int c_c1mode;
char *c_cpp_exe = "z88dk-ucpp";
int input_is_pipe;

/* Phase L2: --lex-only inspection mode. Drives the new tokeniser
   over the preprocessed input and dumps the token stream to stdout,
   then exits without running the parser or codegen. Used for human
   inspection and as the input for the golden-test harness. */
int c_lex_only;

/* Phase L3b: singleton tokeniser handle — see data.h. */
struct Tokeniser *current_tokeniser;




/* scanf format requirements */
uint32_t scanf_format_option;
uint64_t printf_format_option;


