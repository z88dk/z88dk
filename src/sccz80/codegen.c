/*
 *      Small C+ Compiler
 *
 *      Z80 Code Generator
 *
 *      $Id: codegen.c,v 1.46 2016-09-19 09:17:50 dom Exp $
 *
 *      21/4/99 djm
 *      Added some conditional code for tests of zero with a char. The
 *      char-to-int expansion stays in the emitted text.
 *
 *      22/4/99 djm
 *      Major rewrite!! All operations have one single routine now
 *      so the compile might actually run quicker, and uses less
 *      of those dodgy pointers to functions
 *
 *      23/4/99 djm
 *      With a bit of luck this file will no contain all assembler
 *      related output, this means that if Gunther gets macros worked
 *      into z80asm, we can change the output of the compiler to be
 *      macros which we can then optimize a lot easier..hazzah!
 *
 *      21/1/2014 Stefano
 *      z80asm syntax is evolving, now we declare the public objects
 *      with 'EXTERN' and 'PUBLIC'.
 */

#include "ccdefs.h"
#include "define.h"
#include <time.h>
#include <math.h>



extern int check_lastop_was_comparison(LVALUE* lval);


extern char Filenorig[];

static void swap(void);
static void put_far_bitfield(LVALUE *lval);
static void stored_field_value(LVALUE *lval, const char *store);
static void ex_sp_hl(void);
static void dpush_under(Kind val_type);
static void push(const char *ret);
static void pop(const char *ret);
static void immed2(void);
static void constbc(int32_t val);
static void push_bc_words(const uint16_t *words, int count);
static void addbchl(int val);
static void dcallrts(char *sname,Kind to);
static void quikmult(int type, int32_t size, char preserve, int is_unsigned);
static void threereg(void);
static void fivereg(void);
static void sixreg(void);
static void loada(int n);
static void setcond(int val);

/*
 * Data for this module
 */

static int    donelibheader;
static const char  *current_section = ""; /**< Name of the current section */
static const char  *current_nspace = NULL;

/* Mappings between default library names - allows use of sdcc maths library with sccz80 */
struct _mapping {
    char     *opname;
    char     *fp_48bit;
    char     *fp_16bit;
    char     *fp_32bit;
    char     *fp_64bit;
    char     *fix_16bit;
    char     *fix_32bit;
} mappings[] = {
        { "dload","dload", "l_gint", "l_glong"  , "l_f64_load", "l_gint", "l_glong" },
        { "dstore","dstore","l_pint", "l_plong", "l_f64_store", "l_pint", "l_plong" },
        { "fadd", "dadd", "l_f16_add", "l_f32_add", "l_f64_add", NULL, NULL },
        { "fsub", "dsub", "l_f16_sub", "l_f32_sub", "l_f64_sub", NULL, NULL },
        { "fmul", "dmul", "l_f16_mul", "l_f32_mul", "l_f64_mul", NULL, NULL },
        { "fdiv", "ddiv", "l_f16_div", "l_f32_div", "l_f64_div", NULL, NULL },
        { "fle",  "dleq", "l_f16_le", "l_f32_le",  "l_f64_le", NULL, NULL },
        { "flt",  "dlt",  "l_f16_lt", "l_f32_lt",  "l_f64_lt", NULL, NULL },
        { "fge",  "dge",  "l_f16_ge", "l_f32_ge",  "l_f64_ge", NULL, NULL  },
        { "fgt",  "dgt",  "l_f16_gt", "l_f32_gt",  "l_f64_gt", NULL, NULL  },
        { "feq",  "deq",  "l_f16_eq", "l_f32_eq",  "l_f64_eq", NULL, NULL  },
        { "fne",  "dne",  "l_f16_ne", "l_f32_ne",  "l_f64_ne", NULL, NULL  },
        { "schar2f", "l_int2long_s_float","l_f16_schar2f","l_f32_schar2f", "l_f64_schar2f", "l_fix16_schar2f", "l_fix32_schar2f" },
        { "uchar2f", "l_int2long_u_float","l_f16_uchar2f","l_f32_uchar2f", "l_f64_uchar2f", "l_fix16_uchar2f", "l_fix32_uchar2f" },
        { "sint2f", "l_int2long_s_float","l_f16_sint2f", "l_f32_sint2f",   "l_f64_sint2f",  "l_fix16_sint2f", "l_fix32_sint2f" },
        { "uint2f", "l_int2long_u_float","l_f16_uint2f", "l_f32_uint2f",   "l_f64_uint2f",  "l_fix16_uint2f", "l_fix32_uint2f" },
        { "slong2f", "float", "l_f16_slong2f", "l_f32_slong2f", "l_f64_slong2f",  "l_fix16_slong2f", "l_fix32_slong2f" },
        { "ulong2f", "ufloat","l_f16_ulong2f", "l_f32_ulong2f", "l_f64_ulong2f", "l_fix16_ulong2f", "l_fix32_ulong2f" },
        { "sllong2f", "l_f48_sllong2f", "l_f16_sllong2f", "l_f32_sllong2f", "l_f64_sllong2f", "l_fix16_sllong2f", "l_fix32_sllong2f" },
        { "ullong2f", "l_f48_ullong2f", "l_f16_ullong2f", "l_f32_ullong2f", "l_f64_ullong2f", "l_fix16_ullong2f", "l_fix32_ullong2f" },
        { "f2sint",  "ifix",  "l_f16_f2sint",  "l_f32_f2sint",  "l_f64_f2sint", "l_fix16_f2sint", "l_fix32_f2sint" },
        { "f2uint",  "ifix",  "l_f16_f2uint",  "l_f32_f2uint",  "l_f64_f2uint", "l_fix16_f2uint", "l_fix32_f2uint" },
        { "f2slong", "ifix",  "l_f16_f2slong", "l_f32_f2slong", "l_f64_f2slong", "l_fix16_f2slong", "l_fix32_f2slong" },
        { "f2ulong", "ifix",  "l_f16_f2ulong", "l_f32_f2ulong", "l_f64_f2ulong", "l_fix16_f2ulong", "l_fix32_f2ulong" },
        { "f2sllong", "l_f48_f2sllong", "l_f16_f2sllong", "l_f32_f2sllong", "l_f64_f2sllong", "l_fix16_f2sllong", "l_fix32_f2sllong" },
        { "f2ullong",  "l_f48_f2ullong", "l_f16_f2ullong", "l_f32_f2ullong", "l_f64_f2ullong", "l_fix16_f2ullong", "l_fix32_f2ullong" },
        { "fpush",   "dpush",  NULL,            NULL, "l_f64_dpush", NULL, NULL },
        { "dpush_under_long", "dpush3", NULL, NULL, "l_f64_dpush3", NULL, NULL }, // Inlined
        { "dpush_under_int", "dpush2", NULL, NULL, "l_f64_dpush2", NULL, NULL }, // Inlined
        { "fswap", "dswap",   NULL, "l_f32_swap", "l_f64_swap", NULL, "l_fix32_swap" },
        { "fnegate", "minusfa", "l_f16_negate", "l_f32_negate", "l_f64_negate", "l_fix16_negate", "l_fix32_negate" },
        { "ldexp", "l_f48_ldexp", "l_f16_ldexp", "l_f32_ldexp", "l_f64_ldexp", NULL, NULL },
        { "f16tof", "l_f48_f16tof", "l_f16_f16tof", "l_f32_f16tof", "l_f64_f16tof", "l_f16_ftofix16", "l_f16_ftofix32" },
        { "ftof16", "l_f48_ftof16", "l_f16_ftof16", "l_f32_ftof16", "l_f64_ftof16", "l_fix16_fixtof16", "l_fix32_fixtofi16" },
        { "ftofix16s", "l_f48_ftofix16s", "l_f16_ftofix16s", "l_f32_ftofix16s", "l_f64_ftofix16s", NULL, "l_fix32_ftofix16s" },
        { "ftofix16u", "l_f48_ftofix16u", "l_f16_ftofix16u", "l_f32_ftofix16u", "l_f64_ftofix16u", NULL, "l_fix32_ftofix16u" },
        { "fix16tof", "l_f48_fix16tof", "l_f16_fix16tof", "l_f32_fix16tof", "l_f64_fix16tof", NULL, "l_fix32_fix16tof" },
        { "ftofix32s", "l_f48_ftofix32s", "l_f16_ftofix32s", "l_f32_ftofix32s", "l_f64_ftofix32s", "l_fix16_ftofix32s", NULL },
        { "ftofix32u", "l_f48_ftofix32u", "l_f16_ftofix32u", "l_f32_ftofix32u", "l_f64_ftofix32u", "l_fix16_ftofix32u", NULL },
        { "fix32tof", "l_f48_fix32tof", "l_f16_fix32tof", "l_f32_fix32tof", "l_f64_fix32tof", "l_fix16_fix32tof", NULL },
        { "inversef", NULL, NULL, NULL,  NULL, "l_fix16_inv", "l_fix32_inv" }, 
        { NULL }
};

static const char *map_library_routine(const char *wanted, Kind to)
{
    struct _mapping *map = &mappings[0];

    while ( map->opname != NULL ) {
        if ( strcmp(wanted, map->opname) == 0) {
            if (to == KIND_FLOAT16 ) {
                return map->fp_16bit;
            } else if ( to == KIND_ACCUM16 ) {
                return map->fix_16bit;
            } else if ( to == KIND_ACCUM32 ) {
                return map->fix_32bit;
            } else if ( c_fp_size == 4 ) {
                return map->fp_32bit;
            } else if ( c_fp_size == 8 ) {
                return map->fp_64bit;
            }
            return map->fp_48bit;
        }
        map++;
    }
    return wanted;
}

/* Output a comment line for the assembler */
void gen_comment(const char *message)
{
    outfmt(";%s:%d: %s\n",Filename, lineno, message);
}

/* Put out assembler info before any code is generated */

void gen_file_header(void)
{
    time_t tim;
    char* timestr;

    outfmt(";%s\n",Banner);
    outfmt(";%s\n",Version);
    outfmt(";\n");
    outfmt(";\tReconstructed for z80 Module Assembler\n");

    donelibheader = 0;
    if ((tim = time(NULL)) != -1) {
        timestr = ctime(&tim);
        outfmt(";\n");
        outfmt(";\tModule compile time: %s\n",timestr);
    }
    nl();
}


void DoLibHeader(void)
{
    char filen[FILENAME_LEN + 1];
    char* segment;

    if (donelibheader)
        return;
    /*
     * Copy filename over (obtained by preprocessor), carefully skipping
     * over the quotes!
     */

    {
        const char *src = Filename;
        size_t n;

        /* #line names are quoted. A short or unquoted name must not
           walk off the front of the string. */
        if (src[0] == '"') {
            src++;
            n = strlen(src);
            if (n > 0 && src[n - 1] == '"')
                n--;
        } else {
            n = strlen(src);
        }
        if (n >= sizeof(filen)) {
            host_fatal("File name is too long", 0);
        }
        memcpy(filen, src, n);
        filen[n] = '\0';
    }
    if (1) {
        char* ptr = filen;
        if (!isalpha(*ptr) && *ptr != '_') {
            memmove(ptr + 1, ptr, strlen(ptr) + 1);
            *ptr = 'X';
        }
        while (*ptr) {
            if (!isalnum(*ptr)) {
                *ptr = '_';
            }
            ptr++;
        }
        /* Compiling a program */
        outstr("\n\tMODULE\t");
        if (strlen(filen) && strncmp(filen, "<stdin>", 7)) {
            if ((segment = strrchr(filen, '/'))) /* Unix */
                ++segment;
            else if ((segment = strrchr(filen, '\\'))) /*DOG*/
                segment++;
            else if ((segment = strrchr(filen, ':'))) /*Amiga*/
                segment++;
            else
                segment = filen;
            debug_write_module();
            outstr(segment);
        } else {
            /* This handles files produced by a filter cpp */
            strcpy(filen, Filenorig);
            if ((segment = strrchr(filen, '/'))) /* Unix */
                ++segment;
            else if ((segment = strrchr(filen, '\\'))) /*DOG*/
                segment++;
            else if ((segment = strrchr(filen, ':'))) /*Amiga*/
                segment++;
            else
                segment = filen;
            outstr("scp_"); /* alpha id incase tmpfile is numeric */
            debug_write_module();
            outstr(segment);
        }
        nl();
    }
    outstr("\n\n\tINCLUDE \"z80_crt0.hdr\"\n\n\n");
    if (c_notaltreg) {
        ol("EXTERN\tsaved_hl");
    }
    donelibheader = 1;
}

/* Print any assembler stuff needed after all code */
void gen_file_footer(void)
{
    outfmt("\n; --- End of Compilation ---\n");
}

/* Print out a name such that it won't annoy the assembler
 *      (by matching anything reserved, like opcodes.)
 */
void outname(const char* sname, char pref)
{
    if (pref) {
        outstr(Z80ASM_PREFIX);
    }
    outstr(sname);
}


void reset_namespace(void)
{
    current_nspace = NULL;
}

static void switch_namespace(char *name)
{
    namespace *ns;

    if ( current_nspace == name || name == NULL ) {
        return;
    }
    current_nspace = name;

    if ( name != NULL ) {
        ns = get_namespace(name);
        if ( ns != NULL ) {
            gen_call(-1, ns->bank_function->name, ns->bank_function);
        }
    }

}

/* Fetch a static memory cell into the primary register */
/* Can only have directly accessible things here...so should be
 * able to just check for far to see if we need to pick up second
 * bit of long pointer (check for type POINTER as well...
 */
void gen_load_static(SYMBOL* sym)
{
    if ( sym->ctype->flags & FARACC ) {
        LVALUE lval={0};

        // Load the address and convert it
        gen_address(sym);
        
        lval.ltype = sym->ctype;
        lval.flags = FARACC;
        lval.indirect_kind = sym->ctype->kind;
        gen_load_indirect(&lval);
        return;
    }
    switch_namespace(sym->ctype->namespace);
    if (sym->ctype->kind == KIND_CHAR) {
        if ( (sym->ctype->isunsigned) == 0 )  {
            ot("ld\thl,");
            outname(sym->name, dopref(sym));
            nl();
            callrts("l_gchar");
        } else {
            /* Unsigned char - new method - allows more optimizations! */
            ot("ld\thl,");
            outname(sym->name, dopref(sym));
            nl();
            ol("ld\tl,(hl)");
            /* The cast that truncates this add clears H. Skipping the
               extend here is the saving; a later ld h,0 would only move it. */
            if (c_skip_uchar_extend)
                c_skipped_uchar_extend = 1;
            else
                ol("ld\th,0");
        }
    } else if (sym->ctype->kind == KIND_DOUBLE && c_fp_size > 4 ) {
        gen_address(sym);
        dcallrts("dload", KIND_DOUBLE);
    } else if (sym->ctype->kind == KIND_LONGLONG ) {
        gen_address(sym);
        callrts("l_i64_load");
    } else if (sym->ctype->kind == KIND_LONG || (sym->ctype->kind == KIND_DOUBLE && c_fp_size == 4) || sym->ctype->kind == KIND_CPTR ) {  // 4 byte doubles only
        if ( IS_GBZ80() ) {
            ot("ld\thl,");
            outname(sym->name, dopref(sym));
            outstr("\n");
            callrts("l_glong");
        } else {
            ot("ld\thl,(");
            outname(sym->name, dopref(sym));
            outstr(")\n");
            if ( !IS_808x() ) {
                ot("ld\tde,(");
                outname(sym->name, dopref(sym));
                outstr("+2)\n");
            } else {
                swap();
                ot("ld\thl,(");
                outname(sym->name, dopref(sym));
                outstr("+2)\n");
                swap();
            }
        }
        if (sym->ctype->kind == KIND_CPTR) {
            ol("ld\td,0");
        }
    } else {   /* KIND_INT */
        if ( IS_GBZ80() ) {
            ot("ld\thl,");
            outname(sym->name, dopref(sym));
            outstr("\n");
            callrts("l_gint");
        } else {
            ot("ld\thl,(");
            outname(sym->name, dopref(sym));
            outstr(")\n");
        }
    }
}

/* Fetch the address of the specified symbol (from stack)
 */
int getloc(SYMBOL* sym, int off)
{
    int offs;
    offs = sym->offset.i - Zsp + off;
    vconst(offs);
    ol("add\thl,sp");
    return (offs);
}


void gen_address(SYMBOL* ptr)
{
    if ( ptr->ctype->flags & FARACC ) {
        outfmt("\tld\thl,+(%s%s %% 65536)\n", dopref(ptr) ? Z80ASM_PREFIX : "", ptr->name);
        outfmt("\tld\tde,+(%s%s / 65536)\n",  dopref(ptr) ? Z80ASM_PREFIX : "", ptr->name);
        callrts("l_far_mapaddr");
    } else {
        immed();
        outname(ptr->name, dopref(ptr));
        nl();
        if ( ptr->ctype->kind == KIND_CPTR ) {
            const2(0);
        }
    }
}


/* Store the primary register at the far address in e'h'l' */
static void gen_far_store(Kind kind)
{
    switch (kind) {
    case KIND_DOUBLE:
        dcallrts("lp_pdoub", KIND_DOUBLE);
        break;
    case KIND_CPTR:
        callrts("lp_pptr");
        break;
    case KIND_LONGLONG:
        callrts("lp_i64_load");
        break;
    case KIND_LONG:
    case KIND_ACCUM32:
        callrts("lp_plong");
        break;
    case KIND_CHAR:
        callrts("lp_pchar");
        break;
    case KIND_STRUCT:
        errorfmt("Cannot assign a __far struct", 0);
        break;
    default:
        callrts("lp_pint");
    }
}

/* Store the primary register into the specified */
/*      static memory cell */
void gen_store_static(SYMBOL* sym)
{
    if ( sym->ctype->flags & FARACC ) {
        ol("exx");
        gen_address(sym);
        ol("exx");
        gen_far_store(sym->ctype->kind);
        return;
    }
    switch_namespace(sym->ctype->namespace);
    if (sym->ctype->kind == KIND_DOUBLE && c_fp_size > 4 ) {
        gen_address(sym);
        dcallrts("dstore", KIND_DOUBLE);
    } else if (sym->ctype->kind == KIND_CHAR) {
        ol("ld\ta,l");
        ot("ld\t(");
        outname(sym->name, dopref(sym));
        outstr("),a\n");
    } else if (sym->ctype->kind == KIND_LONGLONG) {
        ot("ld\tbc,");
        outname(sym->name, dopref(sym));
        outstr("\n");
        callrts("l_i64_store");
    } else if (sym->ctype->kind == KIND_LONG || sym->ctype->kind == KIND_ACCUM32 || (sym->ctype->kind == KIND_DOUBLE && c_fp_size == 4) ) { // 4 byte doubles
        if ( IS_GBZ80() ) {
            ot("ld\tbc,");
            outname(sym->name, dopref(sym));
            outstr("\n");
            callrts("l_plong");
        } else {
            ot("ld\t(");
            outname(sym->name, dopref(sym));
            outstr("),hl\n");
            if ( !IS_808x() ) {
                ot("ld\t(");
                outname(sym->name, dopref(sym));
                outstr("+2),de\n");
            } else {
                swap();
                ot("ld\t(");
                outname(sym->name, dopref(sym));
                outstr("+2),hl\n");
                swap();
            }
        }
    } else if (sym->ctype->kind == KIND_CPTR) {
        if ( IS_GBZ80() ) {
            ot("ld\tbc,");
            outname(sym->name, dopref(sym));
            outstr("\n");
            callrts("l_putptr");
        } else {
            ot("ld\t(");
            outname(sym->name, dopref(sym));
            outstr("),hl\n");
            ol("ld\ta,e");
            ot("ld\t(");
            outname(sym->name, dopref(sym));
            outstr("+2),a\n");
        }
    } else {
        if ( IS_GBZ80() ) {
            ot("ld\tde,");
            outname(sym->name, dopref(sym));
            outstr("\n");
            callrts("l_pint");
        } else {
            ot("ld\t(");
            outname(sym->name, dopref(sym));
            outstr("),hl\n");
        }
    }
}

/*
 *  Store type at TOS - used for initialising auto vars
 */
void gen_store_to_tos(Kind typeobj)
{
    switch (typeobj) {
    case KIND_LONGLONG:
        llpush();
        return;
    case KIND_LONG:
    case KIND_ACCUM32:
        lpush();
        return;
    case KIND_CHAR:
        ol("dec\tsp");
        ol("ld\ta,l");
        pop("hl");
        ol("ld\tl,a");
        push("hl");
        Zsp--;
        return;
    case KIND_DOUBLE:
        gen_push_float(typeobj);
        return;
    case KIND_CPTR:
        ol("dec\tsp");
        ol("ld\ta,e");
        pop("de"); /* pop de */
        ol("ld\te,a");
        push("de");
        push("hl");
        Zsp--;
        return;
    case KIND_ACCUM16:
    default:
        push("hl");
        return;
    }
}

/*
 * Store the object at the frame position marked by offset
 * We already know that it's in range
 */

/* Store the specified object type in the primary register */
/*      at the address on the top of the stack */
void putstk(LVALUE *lval)
{
    char flags = 0;
    Type *ctype;
    Kind typeobj = lval->indirect_kind;

    //outfmt("; %s val_type=%d indirect=%d\n", lval->ltype->name, lval->val_type, lval->indirect_kind);
    /* Store via long pointer... */
    ctype = retrstk(&flags);
    if ( ctype != NULL ) {
        switch_namespace(ctype->namespace);
    }
    //outfmt(";Restore %p flags %02d\n",ptr, flags);
    if ((flags & FARACC) && ctype && ctype->bit_size) {
        put_far_bitfield(lval);
        stored_field_value(lval, NULL);
        return;
    }
    if (flags & FARACC) {
        /* exx pop hl, pop de, exx */
        ol("exx");
        pop("hl");
        pop("de");
        ol("exx");
        gen_far_store(typeobj);
        return;
    }

    if ( ctype && ctype->bit_size ) {
        int bit_offset = lval->ltype->bit_offset;
        int doinc = 0;

        /* A _Bool bit is 1 for any nonzero value, before the shift. */
        if (lval->ltype->isbool)
            gen_conv_to_bool_int();

        if ( bit_offset >= 8 ) {
            bit_offset -= 8;
            doinc = 1;
        }

        if ( lval->ltype->bit_size + bit_offset <= 8 ) {
            int i;
            pop("de"); // de address
            if ( doinc ) {
                ol("inc\tde");
            }

            ol("ld\ta,l");
            if ( bit_offset >= 4) {
                for ( i = 0; i < (8 - bit_offset); i++ ) {
                    ol("rrca");
                }
            } else {
                for ( i = 0; i < bit_offset; i++ ) {
                    ol("rlca");
                }
            }
            outfmt("\tand\t%d\n",((1 << lval->ltype->bit_size) - 1) << bit_offset);
            ol("ld\tl,a");
            ol("ld\ta,(de)");
            outfmt("\tand\t%d\n",0xff - (((1 << lval->ltype->bit_size) - 1) << bit_offset));
            ol("or\tl");
        } else {
            // hl = value, lets shift into the right place
            asl_const(lval, lval->ltype->bit_offset);
            zand_const(lval,((1 << lval->ltype->bit_size) - 1) << bit_offset);
            pop("de");  // de = destination address
            ol("ld\ta,(de)");
            outfmt("\tand\t%d\n",(0xffff - (((1 << lval->ltype->bit_size) - 1) << bit_offset)) % 256);
            ol("or\tl");
            ol("ld\t(de),a");
            ol("inc\tde");
            ol("ld\ta,(de)");
            outfmt("\tand\t%d\n",(0xffff - (((1 << lval->ltype->bit_size) - 1) << bit_offset)) / 256);
            ol("or\th");
        }
        stored_field_value(lval, "ld\t(de),a");
        return;
    }


    switch (typeobj) {
    case KIND_DOUBLE:
        if ( c_fp_size > 4) {
            pop("hl");
            dcallrts("dstore", KIND_DOUBLE);
        } else {
            pop("bc");
            dcallrts("dstore", KIND_DOUBLE);
        }
        break;
    case KIND_CPTR:
        pop("bc");
        callrts("l_putptr");
        break;
    case KIND_LONGLONG:
        pop("bc");
        callrts("l_i64_store");
        break;
    case KIND_LONG:
    case KIND_ACCUM32:
        pop("bc");
        callrts("l_plong");
        break;
    case KIND_CHAR:
        pop("de");
        ol("ld\ta,l");
        ol("ld\t(de),a");
        break;
    case KIND_STRUCT:
        pop("de");
        switch ( lval->ltype->size ) {
        case 2:
            ol("ldi");
        case 1:
            ol("ldi");
            break;
        default:
            outfmt("\tld\tbc,%d\n",lval->ltype->size);
            ol("ldir");
        }
        break;
    default:
        pop("de");
        callrts("l_pint");
    }
}

/* store a two byte object in the primary register at TOS */
void puttos(void)
{
    ol("pop\tbc");
    ol("push\thl");
}

/* store a two byte object in the primary register at 2nd TOS */
void put2tos(void)
{
    ol("pop\tde");
    puttos();
    ol("push\tde");
}

/*
 * loadargc - load accumulator with number of words of stack
 *            if n=0 then emit xor a instead of ld a,0
 *            (this is picked up by the optimizer, but even so)
 */
static void loadargc(int n)
{
    n >>= 1;
    loada(n);
}

static void loada(int n)
{
    if (n) {
        ot("ld\ta,");
        outdec(n);
        nl();
    } else
        ol("xor\ta");
}

/* Step the far address in ehl to the second byte of a bitfield's word */
static void far_next_byte(void)
{
    ol("ld\tbc,1");
    ol("add\thl,bc");
    ol("jr\tnc,ASMPC+3");
    ol("inc\te");
}

/* Store the value in hl in a bitfield, whose far address is on the stack: read what is
   there, merge and write it back. */
static void put_far_bitfield(LVALUE *lval)
{
    int offset = lval->ltype->bit_offset, size = lval->ltype->bit_size;
    int second = offset >= 8, mask;

    /* A _Bool bit is 1 for any nonzero value, before the shift. */
    if (lval->ltype->isbool)
        gen_conv_to_bool_int();
    if ( second )
        offset -= 8;
    mask = ((1 << size) - 1) << offset;
    asl_const(lval, offset);
    zand_const(lval, mask);
    ol("ld\tbc,hl");
    pop("hl");
    pop("de");
    if ( second )
        far_next_byte();
    push("bc");
    lpush();
    if ( size + offset <= 8 ) {
        callrts("lp_guchar");
    } else {
        callrts("lp_gint");
        ol("ld\ta,h");
        outfmt("\tand\t%d\n", 255 - mask / 256);
        ol("ld\th,a");
    }
    ol("ld\ta,l");
    outfmt("\tand\t%d\n", 255 - mask % 256);
    ol("ld\tl,a");
    ol("exx");
    pop("hl");
    pop("de");
    ol("exx");
    pop("de");
    ol("ld\ta,l");
    ol("or\te");
    ol("ld\tl,a");
    if ( size + offset <= 8 ) {
        callrts("lp_pchar");
    } else {
        ol("ld\ta,h");
        ol("or\td");
        ol("ld\th,a");
        callrts("lp_pint");
    }
}

/* The low bits of a, or of a and e for a field over 8 bits, as the value of the field in hl */
static void extend_field(LVALUE *lval)
{
    if ( lval->ltype->bit_size <= 8 ) {
        if ( lval->ltype->bit_size % 8 ) {
            outfmt("\tand\t%d\n",(1 << lval->ltype->bit_size) - 1);
        }
        if ( lval->ltype->isunsigned == 0 ) {
            // We need to do some bit extension here
            if ( lval->ltype->bit_size % 8 ) {
                if ( IS_808x() ) {
                    ol("ld\tl,a");
                    outfmt("\tand\t%d\n",(1 << (lval->ltype->bit_size - 1)));
                    ol("ld\ta,l");
                    ol("jp\tz,ASMPC+5");
                } else {
                    outfmt("\tbit\t%d,a\n",lval->ltype->bit_size - 1);
                    ol("jr\tz,ASMPC+4");
                }
                outfmt("\tor\t%d\n",0xff - ((1 << lval->ltype->bit_size) - 1));
            }
            ol("ld\tl,a");
            ol("rlca");
            ol("sbc\ta,a");
            ol("ld\th,a");
        } else {
            ol("ld\tl,a");
            ol("ld\th,0");
        }
    } else {
        outfmt("\tand\t%d\n",(1 << (lval->ltype->bit_size - 8)) - 1);
        if ( lval->ltype->isunsigned == 0 ) {
            if ( IS_808x() ) {
                ol("ld\th,a");
                outfmt("\tand\t%d\n",(1 << (lval->ltype->bit_size - 8 - 1)));
                ol("ld\ta,h");
                ol("jp\tz,ASMPC+5");
            } else {
                outfmt("\tbit\t%d,a\n",lval->ltype->bit_size - 8 - 1);
                ol("jr\tz,ASMPC+4");
            }
            outfmt("\tor\t%d\n",0xff - ((1 << (lval->ltype->bit_size - 8)) - 1));
        }
        ol("ld\th,a");
        ol("ld\tl,e");
    }
}

/* hl as the value of the field */
void gen_field_value(LVALUE *lval)
{
    if ( lval->ltype->bit_size <= 8 ) {
        ol("ld\ta,l");
    } else {
        ol("ld\te,l");
        ol("ld\ta,h");
    }
    extend_field(lval);
}

/* The value of an assignment to a bit-field: its store, which ends with the line `store`,
   leaves the byte or the word that holds the field in hl */
static void stored_field_value(LVALUE *lval, const char *store)
{
    int offset = lval->ltype->bit_offset % 8;

    start_field_value(store);
    if ( offset ) {
        int i;

        ol("ld\ta,l");
        for ( i = 0; i < (offset >= 4 ? 8 - offset : offset); i++ )
            ol(offset >= 4 ? "rlca" : "rrca");
        extend_field(lval);
    } else {
        gen_field_value(lval);
    }
    end_field_value();
}

// Read a bitfield from (hl), or from the far address in ehl
void get_bitfield(LVALUE *lval)
{
    int bit_offset = lval->ltype->bit_offset;
    int is_far = lval->flags & FARACC;

    if ( bit_offset >= 8 ) {
        bit_offset -= 8;
        if ( is_far )
            far_next_byte();
        else
            ol("inc\thl");
    }

    if ( lval->ltype->bit_size + bit_offset <= 8 ) {
        int i;
        if ( is_far ) {
            callrts("lp_guchar");
            ol("ld\ta,l");
        } else
            ol("ld\ta,(hl)");
        // Shift right as necessary
        if ( bit_offset >= 4) {
            for ( i = 0; i < (8 - bit_offset); i++ ) {
                ol("rlca");
            }
        } else {
            for ( i = 0; i < bit_offset; i++ ) {
                ol("rrca");
            }
        }
        extend_field(lval);
    } else {
        // This is a value that starts and bit 0 and then carries on into the next byte
        if ( is_far ) {
            callrts("lp_gint");
            ol("ex\tde,hl");
            ol("ld\ta,d");
        } else {
            ol("ld\te,(hl)");
            ol("inc\thl");
            ol("ld\ta,(hl)");
        }
        extend_field(lval);
    }
}


/* Fetch the specified object type indirect through the */
/*      primary register into the primary register */
void gen_load_indirect(LVALUE* lval)
{
    char sign;
    char flags;
    Kind typeobj;

    typeobj = lval->indirect_kind;
    flags = lval->flags;

    sign = lval->ltype->isunsigned;

    switch_namespace(lval->ltype->namespace);
    /* Fetch from far pointer */
    if (flags & FARACC) { /* Access via far method */
        if ( lval->ltype->bit_size ) {
            get_bitfield(lval);
            return;
        }
        switch (typeobj) {
        case KIND_CHAR:
            if (!sign) {
                callrts("lp_gchar");
            } else {
                callrts("lp_guchar");
            }
            break;
        case KIND_CPTR:
            callrts("lp_gptr");
            break;
        case KIND_LONGLONG:
            callrts("lp_glonglong");
            break;
        case KIND_LONG:
        case KIND_ACCUM32:
            callrts("lp_glong");
            break;
        case KIND_DOUBLE:
            dcallrts("lp_gdoub",KIND_DOUBLE);
            break;
        case KIND_STRUCT:
            errorfmt("Cannot retrieve a struct via __far", 0);
        default:
            callrts("lp_gint");
        }
        return;
    }

    if ( lval->ltype->bit_size ) {
        get_bitfield(lval);
        return;
    }

    switch (typeobj) {
    case KIND_CHAR:
        if (!sign) {
            callrts("l_gchar");
        } else {
            ol("ld\tl,(hl)");
            if (c_skip_uchar_extend)
                c_skipped_uchar_extend = 1;
            else
                ol("ld\th,0");
        }
        break;
    case KIND_CPTR:
        callrts("l_getptr");
        break;
    case KIND_LONGLONG:
        callrts("l_i64_load");
        break;
    case KIND_LONG:
    case KIND_ACCUM32:
        callrts("l_glong");
        break;
    case KIND_DOUBLE:
        dcallrts("dload",KIND_DOUBLE);
        break;
    case KIND_STRUCT:
        break;
    default:
        ot("call\tl_gint\t;");
        nl();
    }
}

/* Swap the primary and secondary registers */
static void swap(void)
{
    if ( IS_GBZ80() ) {
        // Crude emulation - we can probably do better on a case by case basis
        ol("push\thl");
        ol("ld\tl,e");
        ol("ld\th,d");
        ol("pop\tde");
    } else {
        ol("ex\tde,hl");
    }
}

/* Swap HL with TOS. Native `ex (sp),hl` on Z80/808x.
 * gbz80 has no such opcode — z80asm would emit call __z80asm__ex_sp_hl (148c).
 * Open-code through BC (36c). Clobbers BC; preserves DE and AF. */
static void ex_sp_hl(void)
{
    if ( IS_GBZ80() ) {
        ol("ld\tb,h");
        ol("ld\tc,l");
        ol("pop\thl");
        ol("push\tbc");
    } else {
        ol("ex\t(sp),hl");
    }
}

/* Print partial instruction to get an immediate value */
/*      into the primary register */
void immed(void)
{
    ot("ld\thl,");
}

/* Print partial instruction to get an immediate value */
/*      into the secondary register */
static void immed2(void)
{
    ot("ld\tde,");
}

/* Partial instruction to access literal */
void immedlit(int lab, int offs)
{
    outfmt("\tld\thl,i_%d+%d",lab,offs);
}

/* Push long onto stack */
void lpush(void)
{
    push("de");
    push("hl");
}

void llpush(void)
{
    callrts("l_i64_push");
    Zsp -= 8;
}

void gen_push_primary(LVALUE *lval)
{
    switch ( lval->val_type ) {
    case KIND_DOUBLE:
    case KIND_FLOAT16:
        gen_push_float(lval->val_type);
        break;
    case KIND_LONGLONG:
        llpush();
        break;
    case KIND_LONG:
    case KIND_CPTR:
        lpush();
        break;
    case KIND_ARRAY:
        if ( lval->flags & FARACC ) {
            lpush();
        } else {
            zpush();
        }
        break;
    default:
        zpush();
    }
}

/* Push the primary register onto the stack */
void zpush(void)
{
    push("hl");
}

/* Push the primary floating point register onto the stack */

void gen_push_float(Kind typeToPush)
{
    if ( typeToPush == KIND_FLOAT16 || typeToPush == KIND_ACCUM16 ) {
        push("hl");
    } else if ( c_fp_size == 4 || typeToPush == KIND_ACCUM32 ) {
        push("de");
        push("hl");
    } else {
        dcallrts("fpush",KIND_DOUBLE);
        Zsp -= c_fp_size;
    }
}

/* The float that gen_push_float() pushed: load it again, or only drop it. The other float is not changed. */
void gen_pop_float(Kind type)
{
    if ( type == KIND_FLOAT16 ) {
        ol("pop\thl");
        Zsp += 2;
    } else if ( c_fp_size == 4 ) {
        ol("pop\thl");
        Zsp += 2;
        ol("pop\tde");
        Zsp += 2;
    } else {
        ol("ld\thl,0");
        ol("add\thl,sp");
        dcallrts("dload", type);
        gen_drop_float(type);
    }
}

void gen_drop_float(Kind type)
{
    Zsp = modstk(Zsp + (type == KIND_FLOAT16 ? 2 : c_fp_size), KIND_NONE, NO, NO);
}

/* Push an argument for a direct call. The one-byte sdcc char push is
 * this path. A function pointer uses push_function_argument_fnptr and
 * keeps the word push.
 */
int gen_push_function_argument(Kind expr, Type *type, int push_sdccchar)
{
    if (expr == KIND_DOUBLE) {
        gen_push_float(expr);
        return type_double->size;
    } else if ( expr == KIND_LONGLONG ) {
        llpush();
        return 8;
    } else if (expr == KIND_LONG || expr == KIND_CPTR || expr == KIND_ACCUM32) {
        lpush();
        return 4;
    } else if ( expr == KIND_CHAR && push_sdccchar ) {
        ol("ld\tb,l");
        ol("push\tbc");
        ol("inc\tsp");
        Zsp--;
        return 1;
    } else if (expr == KIND_STRUCT) {
        swap();             /* de = stack address */
        vconst(-type->size);
        ol("add\thl,sp");
        ol("ld\tsp,hl");
        Zsp -= type->size;
        swap();
        outfmt("\tld\tbc,%d\n",type->size);
        ol("ldir");
        return type->size;
    } else if ( expr == KIND_ARRAY && (type->flags & FARACC) ) {
        lpush();
        return 4;
    }
    // Default push the word
    push("hl");
    return 2;
}

/* Push an argument for a function pointer call
 *
 * \return The stack offset
 *
 * For int/long sized parameters, we need to leave the parameter in the registers for the last
 * argument
 */
int push_function_argument_fnptr(Kind expr, Type *type, Type *functype, int is_last_argument)
{
    if (expr == KIND_LONG || expr == KIND_CPTR || ( c_fp_size == 4 && expr == KIND_DOUBLE)) {
        if (is_last_argument == 0 || (functype->flags & FASTCALL) == 0 ) {
            if ( IS_GBZ80() ) {
                /* HL=LSW, DE=MSW, TOS=addr. Leave HL=addr, stack=LSW,MSW. */
                ol("ld\tb,h");
                ol("ld\tc,l");
                ol("pop\thl");
                ol("push\tde");
                push("bc");
            } else {
                swap(); /* MSW -> hl */
                ol("ex\t(sp),hl"); /* MSW -> stack, addr -> hl */
                push("de"); /* LSW -> stack, addr = hl */
            }
            return 4;
        }
    } else if ( expr == KIND_LONGLONG ) {
        if (is_last_argument == 0 || (functype->flags & FASTCALL) == 0 ) {
            callrts("l_i64_push_under_int");
            Zsp -= 6;
            return 8;
        }
    } else if (expr == KIND_DOUBLE  ) {
        if (is_last_argument == 0 || (functype->flags & FASTCALL) == 0 ) {
            dpush_under(KIND_INT);
            pop("hl");
            return c_fp_size;
        }
    } else if (expr == KIND_STRUCT ) {
        // 13 bytes
        swap();             // de = address of struct
        ol("pop\tbc");      // return address
        vconst(-type->size);
        ol("add\thl,sp");
        ol("ld\tsp,hl");
        ol("push\tbc");
        Zsp -= type->size;
        swap();
        outfmt("\tld\tbc,%d\n",type->size);
        ol("ldir");
        pop("hl");
        return type->size;
    } else if (is_last_argument == 0 || (functype->flags & FASTCALL) == 0 ) {
        if ( IS_GBZ80() ) {
            ol("ld\td,h");
            ol("ld\te,l");
            ol("pop\thl");
            ol("push\tde");
        } else {
            ol("ex\t(sp),hl");
        }
        return 2;
    }
    return 0;
}



/* Push the primary floating point register, preserving the top value  */
void dpush_under(Kind val_type)
{
   // Only called for KIND_DOUBLE
    if ( val_type == KIND_LONG || val_type == KIND_CPTR ) {
        if ( c_fp_size == 4 ) {
            if ( IS_GBZ80() ) {
                int loop = getlabel();
                push("de");
                push("hl");
                ol("ld\thl,sp+0");
                ol("ld\td,h");
                ol("ld\te,l");
                ol("ld\thl,sp+4");
                ol("ld\tb,4");
                postlabel(loop);
                ol("ld\ta,(de)");
                ol("ld\tc,(hl)");
                ol("ld\t(hl),a");
                ol("ld\ta,c");
                ol("ld\t(de),a");
                ol("inc\thl");
                ol("inc\tde");
                ol("dec\tb");
                opjumpr("nz,", loop);
            } else {
                ol("pop\tbc");  // addr2 -> bc
                swap(); /* MSW -> hl */
                ol("ex\t(sp),hl"); /* MSW -> stack, addr1 -> hl */
                push("de"); /* LSW -> stack, addr1 = hl */
                push("hl");     // addr -> stack
                ol("push\tbc"); // addr2 -> stack
            }
        } else {
           dcallrts("dpush_under_long",KIND_DOUBLE);
           Zsp -= c_fp_size;
        }
    } else {
        if ( c_fp_size == 4 ) {
            swap(); /* MSW -> hl */
            ex_sp_hl(); /* MSW -> stack, addr -> hl */
            push("de"); /* LSW -> stack, addr = hl */
            push("hl");
        } else if (c_fp_size == 2 ) {
            ex_sp_hl(); /* float -> stack, addr -> hl */
            push("hl");
        } else {
            dcallrts("dpush_under_int",KIND_DOUBLE);
            Zsp -= c_fp_size;
        }
    }
}


static void push(const char *reg)
{
    outfmt("\tpush\t%s\n",reg);
    Zsp -= 2;
}

static void pop(const char *reg)
{
    outfmt("\tpop\t%s\n",reg);
    Zsp += 2;
}


/* Pop the top of the stack into the secondary register */
void zpop(void)
{
    pop("de");
}

/* Output the call op code */
void gen_call(int arg_count, const char *name, SYMBOL *sym)
{
    if (sym->ctype->return_type->kind == KIND_LONGLONG) {
        ol("ld\tbc,__i64_acc");
        push("bc");
    }
    if (arg_count != -1 ) {
        loadargc(arg_count);
    }
    ot("call\t"); outname(name, dopref(sym)); nl();
}

void gen_shortcall(Type *functype, int rst, int value)
{
    if ((functype->flags & SHORTCALL_HL) == SHORTCALL_HL) {
        if ((functype->flags & FASTCALL) == FASTCALL) {
            // preserve HL from FASTCALL into BC because hl is going to erase it
            outfmt("\tld bc,\thl\n");
        }
        vconst(value);
        outfmt("\trst\t%d\n", rst);
    } else {
        if (functype->return_type->kind == KIND_LONGLONG) {
            ol("ld\tbc,__i64_acc");
            push("bc");
        }
        outfmt("\trst\t%d\n",rst);
        outfmt("\t%s\t%d\n", value < 0x100 ? "defb" : "defw", value);
    }
}

void gen_hl_call(Type *functype, int module, int address)
{
    if ((functype->flags & FASTCALL) == FASTCALL) {
        // preserve HL from FASTCALL into BC because hl is going to erase it
        outfmt("\tld bc,\thl\n");
    }
    vconst(module);
    outfmt("\tcall\t%d\n", address);
}

void gen_bankedcall(SYMBOL *sym)
{
    if (sym->ctype->return_type->kind == KIND_LONGLONG) {
        ol("ld\tbc,__i64_acc");
        push("bc");
    }
    if ( c_banked_style == BANKED_STYLE_TICALC ) {
        ol("rst\t$28");            // BCALL, meaning the system will handle paging for us

        outfmt(".%s%x%s%s\n",    // This label can be exported as a .map for appmake
            BANKED_SYMBOL_PREFIX, 
            getlabel(), // All labels must be unique
            dopref(sym) ? "_" : "",
            sym->name                  // Label must to the same to label in the other page file
            ); 
        ol("defw 0"); // Should be replaced with appmake

    } else {
        ol("call\tbanked_call");
        ot("defq\t"); outname(sym->name, dopref(sym)); nl();
    }
 }

/* djm (move this!) Decide whether to print a prefix or not
 * This uses new flags bit LIBRARY
 */

char dopref(SYMBOL* sym)
{
    if (sym->ctype->flags & LIBRARY && (sym->ctype->kind == KIND_FUNC ) ) { // || sym->ident == FUNCTIONP)) {
        return (0);
    }
    return (1);
}

/* Call a run-time library routine */
void callrts(char* sname)
{
    const char *func_name = map_library_routine(sname, KIND_VOID);
    ot("call\t");
    outstr(func_name);
    nl();
}

void dcallrts(char* sname, Kind to)
{
    const char *func_name = map_library_routine(sname, to);
    ot("call\t");
    outstr(func_name);
    nl();
}


/*
 * Perform subroutine call to value on top of stack
 * Put arg count in A in case subroutine needs it
 *
 * Returns an "nargs" adjustment to handle fastcall
 */
int callstk(Type *type, int n, int isfarptr, int last_argument_size)
{
    if ( isfarptr ) {
        // The function address is on the stack at +n
        if ( n > 0 ) {
            vconst(n);
            ol("add\thl,sp");
            ol("ld\te,(hl)");
            ol("inc\thl");
            ol("ld\td,(hl)");
            ol("inc\thl");
            ol("ld\tl,(hl)");
            ol("ex\tde,hl");
        }
        loadargc(n);
        callrts("l_farcall");
    } else if ( type->flags & FASTCALL && last_argument_size <= 4 ) {
        int ret = 0;
        int label = getlabel();

        // TOS = address, dehl = parameter (or in memory)
        if ( last_argument_size == 2 ) {
            ret -= 4;
        }

        /* The address is on the stack and the argument is in HL or DEHL.
           Z80 push/pop af keeps every bit, so the address can travel in AF.
           8080, 8085 and gbz80 force unused flag bits, so that round trip
           changes the address. The VM1 also keeps the data-bank select in
           the flags. BC is not an argument register: pop the address into
           BC and call a stub that jumps through it. The call instruction
           pushes the return address. A long-long return also leaves the
           hidden __i64_acc pointer in the address slot. DEHL stays the
           argument. gbz80 has no ex (sp),hl, and the open-coded swap
           clobbers BC, so that CPU copies the slot by hand. */
        if ( IS_808x() || IS_GBZ80() ) {
            int tramp = getlabel();

            ot("jp\t"); printlabel(label); nl();
            postlabel(tramp);
            ol("push\tbc");
            ol("ret");
            postlabel(label);
            if ( type->return_type->kind == KIND_LONGLONG ) {
                if ( IS_GBZ80() ) {
                    push("hl");
                    ol("ld\thl,__i64_acc");
                    push("hl");
                    ol("ld\thl,sp+4");
                    ol("ld\ta,(hl)");
                    ol("ld\tc,a");
                    ol("inc\thl");
                    ol("ld\ta,(hl)");
                    ol("ld\tb,a");
                    ol("ld\thl,sp+0");
                    ol("ld\ta,(hl)");
                    ol("ld\thl,sp+4");
                    ol("ld\t(hl),a");
                    ol("ld\thl,sp+1");
                    ol("ld\ta,(hl)");
                    ol("ld\thl,sp+5");
                    ol("ld\t(hl),a");
                    ol("ld\thl,sp+2");
                    ol("ld\ta,(hl)");
                    ol("inc\thl");
                    ol("ld\th,(hl)");
                    ol("ld\tl,a");
                    ol("add\tsp,4");
                    Zsp += 4;
                } else {
                    ol("pop\tbc");
                    push("hl");
                    ol("ld\thl,__i64_acc");
                    ol("ex\t(sp),hl");
                    Zsp += 2;
                }
            } else {
                ol("pop\tbc");
                Zsp += 2;
            }
            ot("call\t"); printlabel(tramp); nl();
            return ret;
        }
        if (CPU_POP_AF_IS_SAFE()) {
            ol("pop\taf");
        } else {
            ol("inc\tsp");
            ol("inc\tsp");
        }
        if (type->return_type->kind == KIND_LONGLONG) {
            ol("ld\tbc,__i64_acc");
            push("bc");
        }
        outstr("\tld\tbc,"); printlabel(label);  nl();     // bc = return address
        ol("push\tbc");
        ol("push\taf");
        Zsp += 2;

        ol("ret");
        postlabel(label);
        return ret;
    } else {
        // Non __z88dk_fastcall function pointers and those qwhich have a
        // fastcall argument that's stored in memory
        if ( type->funcattrs.hasva )
            loadargc(n);

        if (type->return_type->kind == KIND_LONGLONG) {
            ol("ld\tbc,__i64_acc");
            push("bc");
        }
        callrts("l_jphl");
    }
    return 0;
}

void gen_save_pointer(LVALUE *lval)
{
    if (lval->flags & FARACC)
        lpush();
    else
        zpush();
}


/* Jump to specified internal label number */
void gen_jp_label(int label, int end_of_scope)
{
    opjump("", label, end_of_scope);
}

/* Jump relative to specified internal label */
void jumpr(int label)
{
    opjumpr("", label);
}

/*
 * Output the jump code, with conditions as needed
 */

void opjump(char* cc, int label, int end_of_scope)
{
    ot("jp\t");
    outstr(cc);
    printlabel(label);
    outstr("\t;");
    if ( end_of_scope ) {
        outstr("EOS");
    }
    nl();
}

void opjumpr(char* cc, int label)
{
    /* jr only across a fixed span that contains no call. copt may grow
     * a call after this file is emitted, and z80asm does not widen an
     * out-of-range jr. A longer branch is jp (opjump). A peephole may
     * shorten a jp when the matched window cannot grow.
     * 8080/8085/VM1 have no JR. Emit JP (no trailing comment, unlike
     * opjump) so copt can fold &&/|| 0/1 sandwiches on the real insn.
     * z80asm would map a compiler JR to JP later; JR-sized folds then
     * alias labels. GBZ80 has JR, so it keeps jr. */
    if (IS_808x())
        ot("jp\t");
    else
        ot("jr\t");
    outstr(cc);
    printlabel(label);
    nl();
}

void jumpc(int label)
{
    opjump("c,", label, 0);
}

void jumpnc(int label)
{
    opjump("nc,", label, 0);
}

static void setcond(int val)
{
    if (val == 1)
        ol("scf");
    else
        ol("and\ta");
}

/* Test the primary register and jump if false to label */
/* The bits of a float in HL do not say if it is zero: make it 0 or 1 */
static int float_to_test(LVALUE *lval)
{
    if (!kind_is_floating(lval->val_type) || !check_lastop_was_comparison(lval))
        return 0;
    gen_conv_to_bool_decimal(lval->val_type);
    return 1;
}

void testjump(LVALUE* lval, int label)
{
    Kind type;

    type = lval->val_type;

    /* A long long that is not a comparison result lives in __i64_acc
     * (check_lastop_was_comparison is non-zero for such a value) */
    if (type == KIND_LONGLONG && check_lastop_was_comparison(lval)) {
        callrts("l_i64_eq0");
        opjump("z,", label, 0);
        return;
    }
    if (float_to_test(lval))
        type = KIND_INT;

    ol("ld\ta,h");
    ol("or\tl");

    /* Long/CPTR/i64 rvalue: false only if every word is zero.
     * 0x00010000 has HL==0. After a comparison, check_lastop uses
     * carry instead: l_compare_result already left HL=0/1. */
    if ((type == KIND_LONG || type == KIND_ACCUM32) && check_lastop_was_comparison(lval)) {
        ol("or\td");
        ol("or\te");
    } else if (type == KIND_CPTR && check_lastop_was_comparison(lval)) {
        ol("or\te");
    }
    opjump("z,", label, 0);
}


/* Print pseudo-op to define a byte */
void defbyte(void)
{
    ot("defb\t");
}

/*Print pseudo-op to define storage */
void defstorage(void)
{
    ot("defs\t");
}

/* Print pseudo-op to define a word */
void defword(void)
{
    ot("defw\t");
}

/* Print pseudo-op to dump a long */
void deflong(void)
{
    ot("defq\t");
}

/* Print pseudo-op to define a string */
void defmesg(void)
{
    ot("defm\t\"");
}

/* Point to following object */
void point(void)
{
    ol("defw\tASMPC+2");
}


/* critical_mark[n] is the SP to reach before leaving level n.
   A cpu that saves the enable flag has pushed a word there.
   A flagless cpu records the same SP and pushes nothing.
   docritical() rejects a nested block. The array is the backstop. */
static int critical_mark[CRITICAL_MARKS];
static int critical_marks;

/*
 * \brief Generate the leave state for a function
 *
 * \param vartype The type of variable we're leaving with
 * \param type 1=c, 2=nc, 0=no carry state
 */
void gen_leave_function(Kind vartype, char type)
{
    int savesp;
    Kind save = vartype;
    int callee_cleanup = (currfn->ctype->flags & CALLEE) && (stackargs > 2);
    int saved_hl = 0;
    int saved_marks;
    int saved_Zsp;
    int saved_critical;

    if ( (currfn->flags & NAKED) == NAKED ) {
        return;
    }
    /* critical_marks is the depth this leave restores. */

    if (vartype == KIND_CPTR) /* they are the same in any case! */
        vartype = KIND_LONG;
    else if ( vartype == KIND_DOUBLE ) {
        if ( c_fp_size == 4 ) {
            vartype = KIND_LONG;
        } else {
            vartype = KIND_NONE;
            save = NO;
        }
    } else if (vartype == KIND_FLOAT16|| vartype == KIND_ACCUM16 ) {
        vartype = KIND_INT;
    } else if (vartype == KIND_LONGLONG) {
        vartype = KIND_NONE; 
    } else if (vartype == KIND_ACCUM32) {
        vartype = KIND_LONG;
    }

    /* Locals sit above a saved interrupt word. Pop them, then leave
       that level. A flagless cpu has no word: the same loop emits
       ei or ipres. Marks go back when the drain ends. Zsp goes back
       after the epilogue, so a later return keeps the straight-line depth. */
    saved_marks = critical_marks;
    saved_Zsp = Zsp;
    saved_critical = saved_marks > 0;
    if ( saved_critical ) {
        while ( critical_marks > 0 ) {
            Zsp = modstk(critical_mark[critical_marks - 1], vartype, NO, YES);
            gen_critical_leave();
        }
        critical_marks = saved_marks;
    }

    modstk(0, vartype, NO,YES);

    if (callee_cleanup) {

        // TODO: LONGLONG stuffed pointer

        savesp = Zsp;
        Zsp = -stackargs;

        if ( save == KIND_LONGLONG) {
            pop("de");
            pop("hl");
            push("de");
            callrts("l_i64_copy");
        }

        if ( (c_debug_entry_points || (currfn->flags & SAVEFRAME )) &&
            (currfn->flags & NAKED) == 0) {
            gen_pop_frame();
            Zsp += 2;
        }

        if ( c_notaltreg && vartype == KIND_LONG && abs(Zsp) >= 13 ) { // Return address is considered part of Zsp here, so +2 on modstk code
            // 8080, save hl, pop return int hl
            ol("ld\t(saved_hl),hl");
            saved_hl = 1;
        }
        // Pop return address into bc
        pop("bc");
   
        if ( Zsp > 0 ) {
            errorfmt("Internal error: Cannot cleanup function by lowering sp: Zsp=%d",1,Zsp);
        }
        modstk(0, vartype, NO, NO);

        ol("push\tbc");

        if (saved_hl) {
            ol("ld\thl,(saved_hl)");
         }
         Zsp = savesp;
    } else {
        gen_pop_frame(); /* Restore previous frame pointer if needed */
    }

    if ( (currfn->flags & INTERRUPT) == INTERRUPT ) {
        gen_interrupt_leave(currfn);
        if ( saved_critical ) {
            Zsp = saved_Zsp;
        }
        return;
    }

    if ( !callee_cleanup && save == KIND_LONGLONG ) {
        pop("de");
        pop("hl");
        push("hl");
        push("de");
        callrts("l_i64_copy");
    }


    if (type)
        setcond(type);

    ol("ret"); nl(); nl(); /* and exit function */
    if ( saved_critical ) {
        /* This path ends in ret. The marks are already back.
           Restore Zsp for the next return. */
        Zsp = saved_Zsp;
    }
}


int gen_restore_frame_after_call(int offset, Kind save, int saveaf, int usebc)
{
    return modstk(Zsp + offset, save, saveaf, usebc);
}

/* Modify the stack pointer to the new value indicated
 * \param newsp - Where we need to be
 * \param save - NO or the variable type that we need to preserve
 * \param saveaf - Whether we should save af
 *
 * \return newsp value
 */
int modstk(int newsp, Kind save, int saveaf, int usebc)
{
    int k, flag = NO;

    k = newsp - Zsp;

    if (k == 0)
        return newsp;
    if ( (c_cpu & CPU_RABBIT) && abs(k) > 1 && abs(k) <= 127 ) {
    /* Rabbit is 4 clocks so always makes sense to use this -pop
    is 7 clocks */
        outstr("\tadd\tsp,"); outdec(k); nl();
        return newsp;
    }
    if ( (c_cpu & CPU_GBZ80) && abs(k) > 2 && abs(k) <= 127 ) {
    /* gbz80 is 16 clocks, 2 bytes; pop xx is 12 clocks, 1 byte */
        outstr("\tadd\tsp,"); outdec(k); nl();
        return newsp;
    }

    // Handle short cases
    if (k > 0) {
        if (k < 11) {
            if (k & 1) {
                ol("inc\tsp");
                --k;
            }
            while (k) {
                if (usebc) {
                    ol("pop\tbc");
                } else if (CPU_POP_AF_IS_SAFE()) {
                    ol("pop\taf");
                } else {
                    ol("inc\tsp");       /* VM1: AF would take MF with it */
                    ol("inc\tsp");
                }
                k -= 2;
            }
            return newsp;
        }
    } else if (k < 0) {
        if (k > -11) {
            if (k & 1) {
                flag = YES;
                ++k;
            }
            while (k) {
                ol("push\tbc");
                k += 2;
            }
            if (flag)
                ol("dec\tsp");
            return newsp;
        }
    }

    // It's a case where modifying sp via hl is easiest
    if (save == KIND_CPTR) /* they are the same in any case! */
        save = KIND_LONG;
    else if ( save == KIND_DOUBLE ) {
        if ( c_fp_size == 4 ) {
            save = KIND_LONG;
        }
        // For a 6/8 byte double the value is safely in the exx set or in FA
    } else if ( save == KIND_FLOAT16 ) {
        save = KIND_INT;
    } else if ( save == KIND_ACCUM16 ) {
        save = KIND_INT;
    } else if ( save == KIND_ACCUM32 ) {
        save = KIND_LONG;
    }

    if ( c_notaltreg ) {
        if ( saveaf ) {
            errorfmt("Cannot generate code for target that returns a value and carry flag\n",1);
        }
        // We're on 8080 and returning a value
        if ( save == KIND_LONG ) {
            // usebc=NO for return from callee function
            if ( usebc ) {
                ol("ld\tb,h");
                ol("ld\tc,l");
            }
        } else if ( ( save != KIND_NONE && save != KIND_DOUBLE)) {
            swap();
        }
        vconst(k);
        ol("add\thl,sp");
        ol("ld\tsp,hl");
        if ( save == KIND_LONG ) {
            if ( usebc ) {
                ol("ld\th,b");
                ol("ld\tl,c");
            }
        } else if ( ( save != KIND_NONE && save != KIND_DOUBLE)) {
            swap();
        }
        return newsp;
    }

    // We're on a z80 or other platform with alt registers
    if ( saveaf )  ol("ex\taf,af");
    if ( ( save != KIND_NONE && save != KIND_DOUBLE && save != KIND_LONGLONG)) ol("exx");
    vconst(k);
    ol("add\thl,sp");
    ol("ld\tsp,hl");
    if ( ( save != KIND_NONE && save != KIND_DOUBLE && save != KIND_LONGLONG)) ol("exx");
    if ( saveaf )  ol("ex\taf,af");

    return newsp;
}

/* Multiply the primary register by the length of some variable. The
   integer operand's signedness is only needed for a struct scale, where
   the low 16 bits of the product are the same for both signs and the
   unsigned helper skips the sign wrapper. */
void scale(Kind type, Type *tag, int is_unsigned)
{
    switch (type) {
    case KIND_INT:
    case KIND_PTR:
    case KIND_FLOAT16:
    case KIND_ACCUM16:
        ol("add\thl,hl");
        break;
    case KIND_CPTR:
        threereg();
        break;
    case KIND_LONG:
    case KIND_ACCUM32:
        ol("add\thl,hl");
        ol("add\thl,hl");
        break;
    case KIND_LONGLONG:
        ol("add\thl,hl");
        ol("add\thl,hl");
        ol("add\thl,hl");
        break;
    case KIND_DOUBLE:
        if ( c_fp_size == 4 ) {
            ol("add\thl,hl");
            ol("add\thl,hl");
        } else {
            sixreg();
        }
        break;
    case KIND_STRUCT:
        /* try to avoid multiplying if possible */
        quikmult(KIND_INT, tag->size, YES, is_unsigned);
        break;
    case KIND_ARRAY:
        /* tag is the array type. A non-positive size is incomplete. */
        if (tag && tag->size > 0)
            quikmult(KIND_INT, tag->size, YES, is_unsigned);
        break;
    default:
        break;
    }
}

/* Double-and-add for a constant that the packed table in quikmult does not
   cover. This is a win where the multiply is a library loop; a CPU with a
   native 16x16 multiply keeps its one instruction. The sequence is bounded
   so a dense program is not inflated for a rare constant. The larger budget
   is a speed-for-size trade behind OPT_CONST_MUL. KC160, R800, and Rabbit
   stay on that 16x16 op. Z80N l_mult is three hardware mul de
   instructions, and only a sequence of at most 12 inline instructions
   beats that call. OPT_CONST_MUL, off by default, keeps Z80N on
   call l_mult. With the flag on, the Z80N budget is 12. Other CPUs
   use 18. */
static int const_multiply_shift_add(int32_t value)
{
    uint32_t v = (uint32_t)value & 0xffffu;
    int budget = (c_speed_optimisation & OPT_CONST_MUL) ? 18 : 12;
    int bits = 0;
    int ones = 0;
    int i;

    if (IS_KC160() || IS_R800() || (c_cpu & CPU_RABBIT))
        return 0;
    /* Z80N l_mult is three hardware mul de. Flag off keeps the call.
       Flag on caps the inline budget at 12. */
    if (IS_Z80N()) {
        if (!(c_speed_optimisation & OPT_CONST_MUL))
            return 0;
        budget = 12;
    }
    if (v == 0)
        return 0;
    for (i = 0; i < 16; i++) {
        if (v & (1u << i)) {
            bits = i + 1;
            ones++;
        }
    }
    /* bits + ones instructions in total, including the two that park the
       value in BC. Twelve is the default size budget. Eighteen is the
       OPT_CONST_MUL budget where l_mult is a library loop, and inlines
       every constant through 511. Z80N stays at twelve. */
    if (bits + ones > budget)
        return 0;
    ol("ld\tb,h");
    ol("ld\tc,l");
    for (i = bits - 2; i >= 0; i--) {
        ol("add\thl,hl");
        if (v & (1u << i))
            ol("add\thl,bc");
    }
    return 1;
}

/* One-bit left shift of the long in DEHL. Same bytes as the open-coded ladder. */
static void emit_asl_dehl(void)
{
    ol("add\thl,hl");
    if ( IS_8085() ) {
        ol("rl\tde");
    } else if ( IS_8080_CLASS() ) {
        ol("ld\ta,e");
        ol("rla");
        ol("ld\te,a");
        ol("ld\ta,d");
        ol("rla");
        ol("ld\td,a");
    } else {
        ol("rl\te");
        ol("rl\td");
    }
}

static void quikmult(int type, int32_t size, char preserve, int is_unsigned)
{
#define mult2l() emit_asl_dehl()

     if ( type == KIND_LONG ) {

        /* Normal long multiplication is:
           push, push, ld hl, ld de, call l_long_mult = 11 bytes
        */
        switch ( size ) {
            case 0:
                vlongconst(0);
                break;
            case 1:
                break;
            case 65536:
                ol("ex\tde,hl");
                vconst(0);
                break;
            case 128:
                mult2l();
                /* Fall through to x64 */
            case 64:
                mult2l();
                /* Fall through to x32 */
            case 32:
                mult2l();
                /* Fall through to x16 */
            case 16:
                mult2l();
                /* Fall through to x8 */
            case 8:
                mult2l();
                /* Fall through to x4 */
            case 4:
                mult2l();
                /* Fall through to x2 */
            case 2:
                mult2l();
                break;
            case 2048:
                mult2l();
                /* Fall through to x1024 */
            case 1024:
                mult2l();
                /* Fall through to x512 */
            case 512:
                mult2l();
                /* Fall through to x256 */
            case 256:
                ol("ld\td,e");
                ol("ld\te,h");
                ol("ld\th,l");
                ol("ld\tl,0");
                break;
            case 6:
                if ( !IS_8080_CLASS() ) {
                    ol("add\thl,hl");
                    if ( IS_8085() ) {
                        ol("rl\tde");
                    } else {
                        ol("rl\te");
                        ol("rl\td");
                    }
                    /* Fall through to x3 */
                }
                // Fall through all the way to default for 8080
            case 3:
                if ( !IS_8080_CLASS() ) {
                    if ( IS_8085() ) {
                        ol("push\tde");
                        ol("push\thl");
                        ol("add\thl,hl");
                        ol("rl\tde");
                        ol("pop\tbc");
                        ol("add\thl,bc");
                        ol("pop\tbc");
                        ol("ld\ta,e");
                        ol("adc\tc");
                        ol("ld\te,a");
                        ol("ld\ta,d");
                        ol("adc\tb");
                        ol("ld\td,a");
                    } else if ( IS_GBZ80() ) {
                        ol("push\tde");
                        ol("push\thl");
                        ol("add\thl,hl");
                        ol("rl\te");
                        ol("rl\td");
                        ol("pop\tbc");
                        ol("add\thl,bc");
                        ol("pop\tbc");
                        ol("ld\ta,e");
                        ol("adc\tc");
                        ol("ld\te,a");
                        ol("ld\ta,d");
                        ol("adc\tb");
                        ol("ld\td,a");
                    } else {
                        ol("push\tde");
                        ol("push\thl");
                        ol("add\thl,hl");
                        ol("rl\te");
                        ol("rl\td");
                        ol("pop\tbc");
                        ol("add\thl,bc");
                        ol("pop\tbc");
                        ol("ex\tde,hl");
                        ol("adc\thl,bc");
                        ol("ex\tde,hl");
                    }
                    break;
                }
                // Fall through all the way to default for 8080
            case 40:
                if ( !IS_8080_CLASS() ) {
                    ol("add\thl,hl");
                    if ( IS_8085() ) {
                        ol("rl\tde");
                    } else {
                        ol("rl\te");
                        ol("rl\td");
                    }
                    /* Fall through to x20 */
                }
                // Fall through all the way to default for 8080
            case 20:
                if ( !IS_8080_CLASS() ) {
                    ol("add\thl,hl");
                    if ( IS_8085() ) {
                        ol("rl\tde");
                    } else {
                        ol("rl\te");
                        ol("rl\td");
                    }
                    /* Fall through to x10 */
                }
                // Fall through all the way to default for 8080
            case 10:
                if ( !IS_8080_CLASS() ) {
                    ol("add\thl,hl");
                    if ( IS_8085() ) {
                        ol("rl\tde");
                    } else {
                        ol("rl\te");
                        ol("rl\td");
                    }
                    /* Fall through to x5 */
                }
                // Fall through all the way to default for 8080
            case 5:
                if ( !IS_8080_CLASS() ) {
                    if ( IS_8085() ) {
                        ol("push\tde");
                        ol("push\thl");
                        ol("add\thl,hl");
                        ol("rl\tde");
                        ol("add\thl,hl");
                        ol("rl\tde");
                        ol("pop\tbc");
                        ol("add\thl,bc");
                        ol("pop\tbc");
                        ol("ld\ta,e");
                        ol("adc\tc");
                        ol("ld\te,a");
                        ol("ld\ta,d");
                        ol("adc\tb");
                        ol("ld\td,a");
                    } else if ( IS_GBZ80() ) {
                        ol("push\tde");
                        ol("push\thl");
                        ol("add\thl,hl");
                        ol("rl\te");
                        ol("rl\td");
                        ol("add\thl,hl");
                        ol("rl\te");
                        ol("rl\td");
                        ol("pop\tbc");
                        ol("add\thl,bc");
                        ol("pop\tbc");
                        ol("ld\ta,e");
                        ol("adc\tc");
                        ol("ld\te,a");
                        ol("ld\ta,d");
                        ol("adc\tb");
                        ol("ld\td,a");
                    } else {
                        ol("push\tde");
                        ol("push\thl");
                        ol("add\thl,hl");
                        ol("rl\te");
                        ol("rl\td");
                        ol("add\thl,hl");
                        ol("rl\te");
                        ol("rl\td");
                        ol("pop\tbc");
                        ol("add\thl,bc");
                        ol("pop\tbc");
                        ol("ex\tde,hl");
                        ol("adc\thl,bc");
                        ol("ex\tde,hl");
                    }
                    break;
                }
                // Fall through all the way to default for 8080
            case 7:
                if ( !IS_8080_CLASS() ) {
                    if ( IS_8085() ) {
                        ol("push\tde");
                        ol("push\thl");
                        ol("add\thl,hl");
                        ol("rl\tde");
                        ol("add\thl,hl");
                        ol("rl\tde");
                        ol("add\thl,hl");
                        ol("rl\tde");
                        ol("pop\tbc");
                        ol("sub\thl,bc");
                        ol("pop\tbc");
                        ol("ld\ta,e");
                        ol("sbc\tc");
                        ol("ld\te,a");
                        ol("ld\ta,d");
                        ol("sbc\tb");
                        ol("ld\td,a");
                    } else if ( IS_GBZ80() ) {
                        ol("push\tde");
                        ol("push\thl");
                        ol("add\thl,hl");
                        ol("rl\te");
                        ol("rl\td");
                        ol("add\thl,hl");
                        ol("rl\te");
                        ol("rl\td");
                        ol("add\thl,hl");
                        ol("rl\te");
                        ol("rl\td");
                        ol("pop\tbc");
                        ol("ld\ta,l");
                        ol("sub\tc");
                        ol("ld\tl,a");
                        ol("ld\ta,h");
                        ol("sbc\tb");
                        ol("ld\th,a");
                        ol("pop\tbc");
                        ol("ld\ta,e");
                        ol("sbc\tc");
                        ol("ld\te,a");
                        ol("ld\ta,d");
                        ol("sbc\tb");
                        ol("ld\td,a");
                    } else {
                        ol("push\tde");
                        ol("push\thl");
                        ol("add\thl,hl");
                        ol("rl\te");
                        ol("rl\td");
                        ol("add\thl,hl");
                        ol("rl\te");
                        ol("rl\td");
                        ol("add\thl,hl");
                        ol("rl\te");
                        ol("rl\td");
                        ol("pop\tbc");
                        ol("and\ta");
                        ol("sbc\thl,bc");
                        ol("pop\tbc");
                        ol("ex\tde,hl");
                        ol("sbc\thl,bc");
                        ol("ex\tde,hl");
                    }
                    break;
                }
                // Fall through all the way to default for 8080
            case 9:
                if ( !IS_8080_CLASS() ) {
                    if ( IS_8085() ) {
                        ol("push\tde");
                        ol("push\thl");
                        ol("add\thl,hl");
                        ol("rl\tde");
                        ol("add\thl,hl");
                        ol("rl\tde");
                        ol("add\thl,hl");
                        ol("rl\tde");
                        ol("pop\tbc");
                        ol("add\thl,bc");
                        ol("pop\tbc");
                        ol("ld\ta,e");
                        ol("adc\tc");
                        ol("ld\te,a");
                        ol("ld\ta,d");
                        ol("adc\tb");
                        ol("ld\td,a");
                    } else if ( IS_GBZ80() ) {
                        ol("push\tde");
                        ol("push\thl");
                        ol("add\thl,hl");
                        ol("rl\te");
                        ol("rl\td");
                        ol("add\thl,hl");
                        ol("rl\te");
                        ol("rl\td");
                        ol("add\thl,hl");
                        ol("rl\te");
                        ol("rl\td");
                        ol("pop\tbc");
                        ol("add\thl,bc");
                        ol("pop\tbc");
                        ol("ld\ta,e");
                        ol("adc\tc");
                        ol("ld\te,a");
                        ol("ld\ta,d");
                        ol("adc\tb");
                        ol("ld\td,a");
                    } else {
                        ol("push\tde");
                        ol("push\thl");
                        ol("add\thl,hl");
                        ol("rl\te");
                        ol("rl\td");
                        ol("add\thl,hl");
                        ol("rl\te");
                        ol("rl\td");
                        ol("add\thl,hl");
                        ol("rl\te");
                        ol("rl\td");
                        ol("pop\tbc");
                        ol("add\thl,bc");
                        ol("pop\tbc");
                        ol("ex\tde,hl");
                        ol("adc\thl,bc");
                        ol("ex\tde,hl");
                    }
                    break;
                }
                // Fall through all the way to default for 8080
            default:
                lpush();
                vlongconst(size);
                callrts("l_long_mult");
                Zsp += 4;
        }

    } else {    // type == KIND_INT

        switch (size) {
        case 0:
            vconst(0);
            break;
        case 2048:
            ol("ld\th,l"); /* 6 bytes, 44T */
            ol("ld\tl,0");
            ol("add\thl,hl");
            ol("add\thl,hl");
            ol("add\thl,hl");
            break;
        case 1024:
            ol("ld\th,l"); /* 5 bytes, 33T */
            ol("ld\tl,0");
            ol("add\thl,hl");
            ol("add\thl,hl");
            break;
        case 512:
            ol("ld\th,l");  /* 4 bytes, 22T */
            ol("ld\tl,0");
            ol("add\thl,hl");
            break;
        case 256:
            ol("ld\th,l"); /* 3 bytes, 11T */
            ol("ld\tl,0");
            break;
        case 1:
            break;
        case 64:
            ol("add\thl,hl");  /* 6 bytes, 66T, (RCM) 6 bytes, 12T */
        case 32:
            ol("add\thl,hl");
        case 16:
            ol("add\thl,hl");
        case 8:
            ol("add\thl,hl");
        case 4:
            ol("add\thl,hl");
        case 2:
            ol("add\thl,hl");
            break;
        case 12:
            ol("add\thl,hl");
        case 6:
            sixreg();
            break;
        case 9:
            threereg();
        case 3:
            threereg();
            break;
        case 15:
            threereg();
        case 5:
            fivereg();
            break;
        case 10:
            fivereg();
            ol("add\thl,hl");
            break;
        case 20:
            fivereg();
            ol("add\thl,hl");
            ol("add\thl,hl");
            break;
        case 40:
            fivereg();
            ol("add\thl,hl");
            ol("add\thl,hl");
            ol("add\thl,hl");
            break;
        case 14:
            ol("add\thl,hl");
        case 7:
            sixreg();
            ol("add\thl,bc");  /* BC contains original value */
            break;
        case 65535:
        case -1:
            callrts("l_neg");
            break;
        default:
            if (const_multiply_shift_add(size))
                break;
            if (preserve)
                ol("push\tde");
            const2(size);
            if ( c_cpu & CPU_KC160) {
                ol("mul\tde,hl");
            } else if (IS_R800()) {
                ol("defb\t$ED,$D3\t; muluw hl,de");
            } else {
                callrts(is_unsigned ? "l_mult_u" : "l_mult"); /* WATCH OUT!! */
            }
            if (preserve)
                ol("pop\tde");
            break;
        }

    }
}

/* Multiply the primary register by three */
static void threereg(void)
{
    ol("ld\tb,h");
    ol("ld\tc,l");
    ol("add\thl,bc");
    ol("add\thl,bc");
}

/* Multiply the primary register by five */
static void fivereg(void)
{
    ol("ld\tb,h");
    ol("ld\tc,l");
    ol("add\thl,hl");;
    ol("add\thl,hl");;
    ol("add\thl,bc");
}

/* Multiply the primary register by six */
static void sixreg(void)
{
    threereg();
    ol("add\thl,hl");;
}

/*
 * New routines start here! What we do is have a single routine for
 * each operation type, the routine takes an lval, and it all works
 * out well..honest!
 */

/* Add the primary and secondary registers (result in primary) */
void zadd(LVALUE* lval)
{
    switch (lval->val_type) {
    case KIND_LONGLONG:
        callrts("l_i64_add");
        Zsp += 8;
        break;
    case KIND_LONG:
    case KIND_ACCUM32:
    case KIND_CPTR:
        if ( c_speed_optimisation & OPT_ADD32 ) {
            if ( IS_808x() || IS_GBZ80() ) {
                ol("pop\tbc");      /* 9 bytes, 54T */
                ol("add\thl,bc");
                ol("pop\tbc");
                ol("ld\ta,c");
                ol("adc\te");
                ol("ld\te,a");
                ol("ld\ta,b");
                ol("adc\td");
                ol("ld\td,a");
            } else {
                ol("pop\tbc");      /* 7 bytes, 54T */
                ol("add\thl,bc");
                ol("ex\tde,hl");
                ol("pop\tbc");
                ol("adc\thl,bc");
                ol("ex\tde,hl");
            }
        } else {
            callrts("l_long_add");  /* 3 bytes, 76 + 17 = 93T */
        }
        Zsp += 4;
        break;
    case KIND_FLOAT16:
        dcallrts("fadd",lval->val_type);
        Zsp += 2;
        break;
    case KIND_DOUBLE:
        dcallrts("fadd",lval->val_type);
        Zsp += c_fp_size;
        break;
    case KIND_ACCUM16:
        zpop();
        // Fall through
    default:
        ol("add\thl,de");           // 11T
    }
}


static int add_to_high_word(int64_t value)
{
    int16_t    delta = value >> 16;

    switch ( delta ) {
    case -4:   // 4, 24
        ol("dec\tde");
    case -3:
        ol("dec\tde");
    case -2:
        ol("dec\tde");
    case -1:
        ol("dec\tde");
        break;
    case 4:
        ol("inc\tde");
    case 3:
        ol("inc\tde");
    case 2:
        ol("inc\tde");
    case 1:
        ol("inc\tde");
        break;
    default:
        return 0;
    }
    return 1; // Handled it
}

void zadd_const(LVALUE *lval, int64_t value64)
{
    int32_t value = (int32_t)value64;
    if ( lval->val_type == KIND_LONGLONG ) {
        // TODO: If 2 <= value <= 255 then there's a libsrc call to add a
        /* The low 32 bits of 4294967296 are 0. -1 must decrement. */
        if ( value64 == 1 ) {
            inc(lval);
        } else if ( value64 == -1 ) {
            dec(lval);
        } else if ( value64 != 0 ) {
            llpush();
            vllongconst_exact((uint64_t)value64);
            zadd(lval);
        }
        return;
    }


    switch (value) {
    case -3:
        if ( lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR )
            break;
        dec(lval);
    case -2:
        if ( lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR )
            break;
        dec(lval);
    case -1:
        if ( (lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR)
             && (c_speed_optimisation & OPT_SUB32) ) {
            // 6 bytes, 27T (best), 28T (worst)
            ol("ld\ta,h");    // 1, 4
            ol("or\tl");      // 1, 4
            ol("dec\thl");    // 1, 6
            if ( IS_808x() ) {
                ol("jp\tnz,ASMPC+4");
            } else {
                ol("jr\tnz,ASMPC+3"); // 2, 12/7
            }
            ol("dec\tde");    // 1, 6
            return;
        }
        /* dec() is l_declong once the value is a long or a far pointer. */
        dec(lval);
        return;
    case 0:
        return;
    case 3:
        if ( lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR )
            break;
        inc(lval);
    case 2:
        if ( lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR )
            break;
        inc(lval); // (long) = 66T best (6 bytes) vs 51T (10 bytes)
    case 1:
        if ( (lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR)
             && (c_speed_optimisation & OPT_ADD32) ) {
            // 6 bytes, 27T (best), 28T (worst)
            ol("inc\thl");    // 1, 6
            ol("ld\ta,h");    // 1, 4
            ol("or\tl");      // 1, 4
            if ( IS_808x() ) {
                ol("jp\tnz,ASMPC+4");
            } else {
                ol("jr\tnz,ASMPC+3"); // 2, 12/7
            }
            ol("inc\tde");    // 1, 6
            return;
        }
        /* inc() is l_inclong once the value is a long or a far pointer. */
        inc(lval);  // (int) =1, 6T
        return;
    }

    if ( lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR ) {
        uint32_t highword = ((uint32_t)value) / 65536;
        if ( (value % 65536) == 0 ) {
            if ( add_to_high_word(value) == 0 ) {
                swap();         // 1, 4
                addbchl(((uint32_t)value) / 65536); // 4, 21
                swap();         // 4
            }
            return;
        }

        // 10/11 bytes, 51/54T vs 11 bytes + l_long_add ( 11 + 11 + 10 + 10 + 17  + 76 = 135T)
        // If < 65536 - 7 bytes, 33T (best), 34T (worst)
        constbc(((uint32_t)value) % 65536);   // 3, 10
        ol("add\thl,bc");                     // 1, 11
        if ( value >= 0 && value < 65536 ) {
            if ( IS_808x() ) {
                ol("jp\tnc,ASMPC+4");
            } else {
                ol("jr\tnc,ASMPC+3"); // 2, 12/7
            }
            ol("inc\tde");                    // 1, 6
        } else if ( highword <= 4 ) {
            if ( IS_808x() ) {
                ol("jp\tnc,ASMPC+4");
            } else {
                ol("jr\tnc,ASMPC+3"); // 2, 12/7
            }
            ol("inc\tde");                    // 1, 6
            add_to_high_word(value);          // it will be < 7 bytes, 33T
        } else if ( highword >= 65532 && highword <= 65535  ) {
            // Jump into the block of dec de that we produce
            if ( IS_808x() ) {
                ol("jp\tc,ASMPC+4");
            } else {
                ol("jr\tc,ASMPC+3"); // 2, 12/7
            }
            add_to_high_word(value);          // it will be < 7 bytes, 33T
        } else {
            if ( IS_808x() || IS_GBZ80()) {
                uint32_t v = ((uint32_t)value) / 65536;
                uint8_t lo = (uint8_t)(v % 256);
                uint8_t hi = (uint8_t)(v / 256);
                /* ld a,0 is rewritten to xor a, which clears the carry from add hl,bc. */
                if (lo == 0)
                    ol("ld\ta,0\t;carry");
                else
                    outfmt("\tld\ta,%d\n", lo);       // 2, 7
                ol("adc\te");                         // 1, 4
                ol("ld\te,a");                        // 1, 4
                if (hi == 0)
                    ol("ld\ta,0\t;carry");
                else
                    outfmt("\tld\ta,%d\n", hi);       // 2, 7
                ol("adc\td");                         // 1, 4
                ol("ld\td,a");                        // 1, 4
            } else {
                ol("ex\tde,hl");                      // 1, 4
                constbc(((uint32_t)value) / 65536);   // 3, 10
                ol("adc\thl,bc");                     // 2, 15
                ol("ex\tde,hl");                      // 1, 4
            }
        }

    } else {
        if ( value % 256 == 0 ) {
            switch ( value / 256 ) {
            case 3:
                ol("inc\th");
            case 2:
                ol("inc\th");
            case 1:
                ol("inc\th");
                break;
            case -3:
                ol("dec\th");
            case -2:
                ol("dec\th");
            case -1:
                ol("dec\th");
                break;
            default:
                loada(value / 256);
                ol("add\th");
                ol("ld\th,a");
            }
        } else {
            addbchl(value);
        }
    }
}

/* Subtract the primary register from the secondary */
/*      (results in primary) */
void zsub(LVALUE* lval)
{
    switch (lval->val_type) {
    case KIND_LONGLONG:
        callrts("l_i64_sub");
        Zsp += 8;
        break;
    case KIND_LONG:
    case KIND_CPTR:
    case KIND_ACCUM32:
        if ( c_speed_optimisation & OPT_SUB32 ) {
            if ( IS_8085() || IS_KR580VM1() ) {
                /* Both have DSUB B. Beats the z80 route below (13 bytes/78T)
                   and the byte-wise one (14/68); the VM1's own `sbc hl,bc`
                   would not, since that route spends its gain on ex de,hl. */
                ol("ld\tbc,hl");        /* 11 bytes: 8 + 10 + 10 + 10 + 6*4 = 62T */
                ol("pop\thl");
                ol("sub\thl,bc");
                ol("pop\tbc");
                ol("ld\ta,c");
                ol("sbc\te");
                ol("ld\te,a");
                ol("ld\ta,b");
                ol("sbc\td");
                ol("ld\td,a");
            } else if ( IS_8080_CLASS() || IS_GBZ80() ) {
                ol("pop\tbc");          /* 14 bytes: 10 + 6*4 + 10 + 6*4 = 68T */
                ol("ld\ta,c");
                ol("sub\tl");
                ol("ld\tl,a");
                ol("ld\ta,b");
                ol("sbc\th");
                ol("ld\th,a");
                ol("pop\tbc");
                ol("ld\ta,c");
                ol("sbc\te");
                ol("ld\te,a");
                ol("ld\ta,b");
                ol("sbc\td");
                ol("ld\td,a");
            } else {
                ol("ld\tbc,hl");        /* 13 bytes: 8 + 10 + 4 + 15 + 4  + 8 + 10 + 15 + 4 = 78T */
                ol("pop\thl");
                ol("and\ta");
                ol("sbc\thl,bc");
                ol("ex\tde,hl");
                ol("ld\tbc,hl");
                ol("pop\thl");
                ol("sbc\thl,bc");
                ol("ex\tde,hl");
            }
        } else {
            callrts("l_long_sub"); /* 3 bytes: 100 + 17T = 117t */
        }
        Zsp += 4;
        break;
    case KIND_FLOAT16:
        dcallrts("fsub",lval->val_type);
        Zsp += 2;
        break;
    case KIND_DOUBLE:
        dcallrts("fsub",lval->val_type);
        Zsp += c_fp_size;
        break;
    case KIND_ACCUM16:
        zpop();
        // Fall through
    default:
        if ( c_speed_optimisation & OPT_SUB16 ) {
            if ( IS_KR580VM1() ) {
                /* DSUB D. The 8085 has to stage through BC because its DSUB
                   only takes that pair; the VM1 subtracts DE where it sits,
                   which is the shortest form on any cpu here. */
                ol("ex\tde,hl");        /* 2 bytes: 4 + 10 = 14T */
                ol("sub\thl,de");
            } else if ( IS_8085() ) {
                ol("ex\tde,hl");        /* 4 bytes: 4 + 8 + 10 = 22T */
                ol("ld\tbc,de");
                ol("sub\thl,bc");
            } else if ( IS_8080_CLASS() || IS_GBZ80() ) {
                ol("ld\ta,e");          /* 6 bytes: 4 + 4 + 4 + 4 + 4 + 4 +  = 24T */
                ol("sub\tl");
                ol("ld\tl,a");
                ol("ld\ta,d");
                ol("sbc\th");
                ol("ld\th,a");
            } else {
                ol("ex\tde,hl");        /* 4 bytes: 4 + 4 + 15 = 25T */
                ol("and\ta");
                ol("sbc\thl,de");
            }
        } else {
            callrts("l_sub");
        }
    }
}

/* Multiply the primary and secondary registers */
/*      (results in primary */
void mult(LVALUE* lval)
{
    switch (lval->val_type) {
    case KIND_LONGLONG:
        if (ulvalue(lval))
            callrts("l_i64_mult_u");
        else
            callrts("l_i64_mult");
        Zsp += 8;
        break;
    case KIND_LONG:
    case KIND_CPTR:
        if (ulvalue(lval))
            callrts("l_long_mult_u");
        else
            callrts("l_long_mult");
        Zsp += 4;
        break;
    case KIND_FLOAT16:
        dcallrts("fmul",lval->val_type);
        Zsp += 2;
        break;
    case KIND_ACCUM16:
        if ( ulvalue(lval))
            callrts("l_fix16_mulu");
        else 
            callrts("l_fix16_muls");
        Zsp += 2;
        break;
    case KIND_ACCUM32:
        if ( ulvalue(lval))
            callrts("l_fix32_mulu");
        else 
            callrts("l_fix32_muls");
        Zsp += 4;
        break;
    case KIND_DOUBLE:
        dcallrts("fmul",lval->val_type);
        Zsp += c_fp_size;
        break;
    case KIND_CHAR:
        if ( lval->ltype->isunsigned ) {
            if (c_cpu == CPU_Z180 || IS_EZ80() ) {
                ot("ld\th,e\n");
                ot("mlt\thl\n");
                break;
            } else if (IS_KC160()) {
                /* KC160 8x8 is mul hl. mlt hl is not in that set. */
                ot("ld\th,e\n");
                ot("mul\thl\n");
                break;
            } else if (IS_Z80N()) {
                /* mul de is D*E -> DE, the same product as l_mulu_de. */
                ot("ld\td,l\n");
                ot("mul\tde\n");
                ot("ex\tde,hl\n");
                break;
            } else if ( (c_cpu & CPU_RABBIT) ) {
                /* copt turns call l_mult into mul, also at -O0. */
            } else if ( c_speed_optimisation & OPT_UCHAR_MULT ) {
                int label1 = getlabel();
                int label2 = getlabel();
                ol("ld\th,l");
                ol("ld\tl,0");
                ol("ld\td,l");
                ol("ld\tb,8");
                postlabel(label1);
                opjumpr("nc,",label2);
                ol("add\thl,de");
                postlabel(label2);
                outfmt("\tdjnz\ti_%d\n",label1);
                break;
            }
        }
    default:
        if (c_cpu & CPU_KC160 ) {
            ol( ulvalue(lval) ? "mul\tde,hl" : "muls\tde,hl");
        } else if (IS_R800()) {
            ol("defb\t$ED,$D3\t; muluw hl,de");
        } else {
            callrts( ulvalue(lval) ? "l_mult_u" : "l_mult");
        }
    }
}

void mult_const(LVALUE *lval, int64_t value64)
{
    int32_t value = (int32_t)value64;
    if ( lval->val_type == KIND_LONGLONG ) {
        int c = 0;
        int64_t p = value64;
        // Determine if it's a power of two:
        while (((p & 1) == 0) && p > 1) { /* While x is even and > 1 */
            c++;
            p >>= 1;
        }
        if ( p == 1 ) {
            llpush();
            loada(c);
            callrts("l_i64_aslo");
            Zsp += 8;
        } else {
            llpush();
            vllongconst_exact((uint64_t)value64);
            callrts("l_i64_mult");
            Zsp += 8;
        }
        return;
    } else {
        quikmult(lval->val_type, value, NO,
                 lval->ltype != NULL && lval->ltype->isunsigned);
    }
}

/* SP+n in HL. DE and BC stay. These sites do not read flags.
   gbz80: native `ld hl,sp+n` (cpu-gbz80 §1). It forces Z to 0.
   8085, DE live, unsigned offset: cpu-8085 §2 preserve-DE form
   (ex de,hl / ld de,sp+n / ex de,hl), 4 bytes, 18 cycles, no flags.
   Z80, 8080, VM1, and every other CPU: native `ld hl,nn` / `add hl,sp`
   (cpu-z80; cpu-8080 §1). `ld de,sp+n` is 8085 LDSI. It is not emitted
   here: on Z80 it is an ex dance, and on 8080 it is a 6-byte synthetic. */
static void hl_at_sp_keep(int n)
{
    if (IS_GBZ80() && n >= -128 && n <= 127) {
        outfmt("\tld\thl,sp+%d\n", n);
        return;
    }
    if (IS_8085() && n >= 0 && n <= 255) {
        ol("ex\tde,hl");
        outfmt("\tld\tde,sp+%d\n", n);
        ol("ex\tde,hl");
        return;
    }
    outfmt("\tld\thl,%d\n", n);
    ol("add\thl,sp");
}

/* SP+n in HL. DE is dead. 8085: cpu-8085 §2 "DE free" row,
   `ld de,sp+n` / `ex de,hl` (XCHG), 3 bytes, 14 cycles.
   That pair is 8085-only. Every other CPU uses hl_at_sp_keep. */
static void hl_at_sp(int n)
{
    if (IS_8085() && n >= 0 && n <= 255) {
        outfmt("\tld\tde,sp+%d\n", n);
        ol("ex\tde,hl");
        return;
    }
    hl_at_sp_keep(n);
}

/* Add n to SP. HL survives. DE is scratch on entry: the preceding
   l_i64_load uses DE on 8085 and VM1, and ldir uses DE on Z80. On 8080
   the load preserves DE, but that DE is a second copy of this HL.
   gbz80: `add sp,n` (cpu-gbz80 §2). It keeps HL. `ex de,hl` is not used.
   8085: park HL with XCHG (cpu-8085 §2, DE dead), then
   `ld hl,n` / `add hl,sp` / `ld sp,hl` (cpu-8085 §3).
   Z80 and 8080: the park is native `ex de,hl` / XCHG, and the adjust is
   `ld hl,nn` / `add hl,sp` / `ld sp,hl` (cpu-z80; cpu-8080 §2).
   `ld de,sp+n` is not used. It would replace the pointer parked in DE,
   and it is not a Z80 or 8080 opcode. */
static void raise_sp_keep_hl(int n)
{
    if (IS_GBZ80() && n >= -128 && n <= 127) {
        outfmt("\tadd\tsp,%d\n", n);
        return;
    }
    ol("ex\tde,hl");
    outfmt("\tld\thl,%d\n", n);
    ol("add\thl,sp");
    ol("ld\tsp,hl");
    ol("ex\tde,hl");
}

/* The wide offset was pushed before the pointer was loaded. Multiply that
   stacked value by the element size. A near pointer returns in HL. A far
   pointer is parked as DEHL and returned there: the scale calls clobber
   every register.

   Each address below is open-coded. The offsets are 2, 4 and 8, which fit
   an unsigned 8085 LDSI byte and a signed gbz80 stack offset. These sites
   do not read flags. `ld hl,sp+n` is not emitted on 8085: z80asm expands
   it to ex de,hl / ld de,sp+n / ex de,hl (EB 38 nn EB), the preserve-DE
   form, even when DE is dead. */
void scale_stacked_offset(LVALUE *offset, int step, int far_ptr)
{
    if (!offset || step <= 1)
        return;
    if (far_ptr && (offset->val_type == KIND_LONG || offset->val_type == KIND_LONGLONG)) {
        push("de");
        push("hl");
        if (offset->val_type == KIND_LONGLONG) {
            /* HL = SP+4, DE dead. The far pointer is already on the stack.
               l_i64_load reads the address from HL and then uses DE.
               8085: cpu-8085 §2 DE-free row, one XCHG (3 bytes, 14 cycles).
               gbz80: cpu-gbz80 §1 `ld hl,sp+n` (Z forced 0).
               Z80, 8080, VM1: cpu-8080 §1 / cpu-z80, `ld hl,nn` / `add hl,sp`.
               VM1 has no LDSI (cpu-8080 unused-slot table, byte 38 is RS). */
            if (IS_GBZ80())
                ol("ld\thl,sp+4");
            else if (IS_8085()) {
                ol("ld\tde,sp+4");
                ol("ex\tde,hl");
            } else {
                ol("ld\thl,4");
                ol("add\thl,sp");
            }
            callrts("l_i64_load");
            mult_const(offset, step);
            /* BC = SP+4, DE dead. The product is in __i64_acc.
               l_i64_store reads the address from BC.
               8085: LDSI is DE only (cpu-8085 pitfall 12), then
               `ld bc,de` (cpu-8085 §10).
               gbz80: cpu-gbz80 §1 then `ld bc,hl` (cpu-gbz80 §4).
               Z80, 8080, VM1: `ld hl,nn` / `add hl,sp` / `ld bc,hl`. */
            if (IS_GBZ80()) {
                ol("ld\thl,sp+4");
                ol("ld\tbc,hl");
            } else if (IS_8085()) {
                ol("ld\tde,sp+4");
                ol("ld\tbc,de");
            } else {
                ol("ld\thl,4");
                ol("add\thl,sp");
                ol("ld\tbc,hl");
            }
            callrts("l_i64_store");
        } else {
            /* HL = SP+4, DE dead. Same contract as the long long load. */
            if (IS_GBZ80())
                ol("ld\thl,sp+4");
            else if (IS_8085()) {
                ol("ld\tde,sp+4");
                ol("ex\tde,hl");
            } else {
                ol("ld\thl,4");
                ol("add\thl,sp");
            }
            ol("ld\tc,(hl)");
            ol("inc\thl");
            ol("ld\tb,(hl)");
            ol("inc\thl");
            ol("ld\te,(hl)");
            ol("inc\thl");
            ol("ld\td,(hl)");
            ol("ld\tl,c");
            ol("ld\th,b");
            mult_const(offset, step);
            ol("ld\tbc,hl");
            /* HL = SP+4, DE live: it is the product high word, and the
               stores below read E and D. 8085 preserve-DE (cpu-8085 §2):
               ex de,hl / ld de,sp+4 / ex de,hl (4 bytes, 18 cycles).
               gbz80 `ld hl,sp+n` leaves DE (cpu-gbz80 §1).
               Z80, 8080, VM1: `ld hl,4` / `add hl,sp` leaves DE. */
            if (IS_GBZ80())
                ol("ld\thl,sp+4");
            else if (IS_8085()) {
                ol("ex\tde,hl");
                ol("ld\tde,sp+4");
                ol("ex\tde,hl");
            } else {
                ol("ld\thl,4");
                ol("add\thl,sp");
            }
            ol("ld\t(hl),c");
            ol("inc\thl");
            ol("ld\t(hl),b");
            ol("inc\thl");
            ol("ld\t(hl),e");
            ol("inc\thl");
            ol("ld\t(hl),d");
        }
        pop("hl");
        pop("de");
        return;
    }
    if (offset->val_type == KIND_LONGLONG) {
        /* The pointer is in HL and the long long is on the stack.
           Scale that value in the accumulator, drop the old eight
           bytes, and put the product under the pointer.
           l_i64_push_under_int returns the word in HL. */
        push("hl");
        hl_at_sp(2);
        callrts("l_i64_load");
        pop("hl");
        raise_sp_keep_hl(8);
        Zsp += 8;
        push("hl");
        mult_const(offset, step);
        callrts("l_i64_push_under_int");
        /* The word is consumed and the eight product bytes remain. */
        Zsp -= 6;
        return;
    }
    if (offset->val_type != KIND_LONG)
        return;
    /* Park the pointer under the long while it is scaled. The multiply
       pops only the long it pushes, so the parked word stays put. */
    ol("ld\tb,h");
    ol("ld\tc,l");
    pop("hl");
    pop("de");
    push("bc");
    mult_const(offset, step);
    pop("bc");
    push("de");
    push("hl");
    ol("ld\th,b");
    ol("ld\tl,c");
}

int mult_dconst(LVALUE *lval, double value, int isrhs)
{
    int exp;

    if ( value == 1.0 ) {
        return 1;
    } else if ( kind_is_floating(lval->val_type) && frexp(value, &exp) == 0.5 ) {
        // It's a power of two so we can nobble the exponent
        loada(exp - 1);
        dcallrts("ldexp",lval->val_type);
        return 1;
    }

    return 0;
}


/* Divide the secondary register by the primary */
/*      (quotient in primary, remainder in secondary) */
void zdiv(LVALUE* lval)
{
    switch (lval->val_type) {
    case KIND_LONGLONG:
        if (ulvalue(lval))
            callrts("l_i64_div_u");
        else
            callrts("l_i64_div");
        Zsp += 8;
        break;
    case KIND_LONG:
    case KIND_CPTR:
        if (ulvalue(lval))
            callrts("l_long_div_u");
        else
            callrts("l_long_div");
        Zsp += 4;
        break;
    case KIND_ACCUM16:
        if ( ulvalue(lval))
            callrts("l_fix16_divu");
        else 
            callrts("l_fix16_divs");
        Zsp += 2;
        break;
    case KIND_FLOAT16:
        dcallrts("fdiv",lval->val_type);
        Zsp += 2;
        break;
    case KIND_ACCUM32:
      if ( ulvalue(lval))
            callrts("l_fix32_divu");
        else 
            callrts("l_fix32_divs");
        Zsp += 4;
        break;
    case KIND_DOUBLE:
        dcallrts("fdiv",lval->val_type);
        Zsp += c_fp_size;
        break;
    default:
        if (ulvalue(lval))
            callrts("l_div_u");
        else
            callrts("l_div");
    }
}

static void add_if_negative(LVALUE *lval, int32_t toadd)
{
    int label;

    if ( ulvalue(lval) )
        return;
    label = getlabel();
    if ( lval->val_type == KIND_LONG ) {
        if ( IS_808x() ) {
            ol("ld\ta,d");
            ol("rla");
            ot("jp\tnc,");
        } else {
            ol("bit\t7,d");
            ot("jr\tz,");
        }
        printlabel(label);
        nl();
    } else {
        if ( IS_808x() ) {
            ol("ld\ta,h");
            ol("rla");
            ot("jp\tnc,");
        } else {
            ol("bit\t7,h");
            ot("jr\tz,");
        }
        printlabel(label);
        nl();
    }
    zadd_const(lval,toadd);
    postlabel(label);
}

void zdiv_const(LVALUE *lval, int64_t value64)
{
    int32_t value = (int32_t)value64;
    if ( lval->val_type == KIND_LONGLONG ) {
        llpush();
        vllongconst(value64);
        zdiv(lval);
        return;
    } else if ( lval->val_type == KIND_LONG && ulvalue(lval) ) {
        if ( value == 256 ) {
            ol("ld\tl,h");
            ol("ld\th,e");
            ol("ld\te,d");
            ol("ld\td,0");
            return;
        } else if ( value == 8192 && ulvalue(lval) ) {
            asr_const(lval, 13);
            return;
        } else if ( value == 65536 ) {
            swap();
            const2(0);
            return;
        }
    } else if ( lval->val_type == KIND_INT && ulvalue(lval) ) {
        if ( value == 512 && !IS_808x()) {
            ol("ld\tl,h");
            ol("ld\th,0");
            ol("srl\tl");
            return;
        } else if ( value == 256 ) {
            ol("ld\tl,h");
            ol("ld\th,0");
            return;
        }
    }

    switch ( value ) {
        case 1:
            break;
        case 2:
            add_if_negative(lval, 1);
            asr_const(lval,1);
            break;
        case 4:
            add_if_negative(lval, 3);
            asr_const(lval,2);
            break;
        case 8:
            add_if_negative(lval, 7);
            asr_const(lval,3);
            break;
        case 16:
            add_if_negative(lval, 15);
            asr_const(lval,4);
            break;
        case 32:
            add_if_negative(lval, 31);
            asr_const(lval,5);
            break;
        case 64:
            add_if_negative(lval, 63);
            asr_const(lval,6);
            break;
        case 128:
            add_if_negative(lval, 127);
            asr_const(lval,7);
            break;
        case 256:
            /* Unsigned is dealt with above */
            add_if_negative(lval, 255);
            asr_const(lval,8);
            break;
        default:
            if ( lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR ) {
                lpush();
                vlongconst(value);
            } else {
                const2(value & 0xffff);
                swap();
            }
            zdiv(lval);
    }
}

int zdiv_dconst(LVALUE *lval, double value, int isrhs)
{
    if ( isrhs == 0 && value == 1.0 &&
        (lval->val_type == KIND_ACCUM16 || lval->val_type == KIND_ACCUM32)) {
        dcallrts("inversef",lval->val_type);
        return 1;
    }

    return 0;
}


/* Compute remainder (mod) of secondary register divided
 *      by the primary
 *      (remainder in primary, quotient in secondary)
 */
void zmod(LVALUE* lval)
{
    if (c_notaltreg && (lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR)) {
        if (ulvalue(lval))
            callrts("l_long_mod_u");
        else
            callrts("l_long_mod");
        Zsp += 4;
    } else {
        if ( IS_GBZ80() && lval->val_type != KIND_LONGLONG ) {
            if (ulvalue(lval))
                callrts("l_mod_u");
            else
                callrts("l_mod");
        } else if ( lval->val_type == KIND_LONGLONG) {
            if (ulvalue(lval))
                callrts("l_i64_mod_u");
            else
                callrts("l_i64_mod");
            Zsp += 8;
        } else if (lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR ) {
            if (ulvalue(lval))
                callrts("l_long_mod_u");
            else
                callrts("l_long_mod");
            Zsp += 4;
        } else {
            zdiv(lval);
            swap();
        }
    }
}

void zmod_const(LVALUE *lval, int64_t value64)
{
    LVALUE  templval={0};
    int32_t value = (int32_t)value64;

    /* The 16-bit remainder shortcut drops every bit above the low word.
       4294967296LL % 10 is 6, and the low word of that dividend is 0. */
    if ( lval->val_type == KIND_LONGLONG) {
        llpush();
        vllongconst_exact((uint64_t)value64);
        zmod(lval);
        return;
    }

    templval.val_type = KIND_INT;
    if ( ulvalue(lval) )
        templval.ltype = type_uint;
    else
        templval.ltype = type_int;

    /* The x & (2^k-1) bitmask shortcut below is only valid for UNSIGNED
       modulo; for signed x it yields |x| & mask, not the C99 sign-of-dividend
       result (e.g. -1 % 2 would give 1, not -1). Route signed `%` through the
       sign-correct l_div / l_long_mod helper instead. (value 1 -> 0 holds
       either way, so leave it to the switch.) */
    if ( !ulvalue(lval) && value != 1 ) {
        if ( lval->val_type == KIND_LONG || lval->val_type == KIND_ACCUM32 ) {
            lpush();
            vlongconst(value);
            zmod(lval);
        } else {
            const2(value & 0xffff);
            swap();
            zmod(&templval);
        }
        return;
    }

    if ( lval->val_type == KIND_LONG || lval->val_type == KIND_ACCUM32 ) {
        if ( value <= 256 && value > 0 && (value & (value-1)) == 0 ) {
            // Fall through to the logical and operation for powers of 2
        } else if ( value == 65536 && ulvalue(lval) ) {
            const2(0);
            return;
        } else if ( value == 65536 * 256 && ulvalue(lval)  ) {
            ol("ld\td,0");
            return;
        } else if ( value == 8192 && ulvalue(lval) ) {
            zand_const(lval, 8191);
            return;
        } else {
            lpush();
            vlongconst(value);
            zmod(lval);
            return;
        }
    }

    switch ( value ) {
        case 1:
            vconst(0);
            break;
        case 2:
            zand_const(&templval,1);
            break;
        case 4:
            zand_const(&templval, 3);
            break;
        case 8:
            zand_const(&templval,7);
            break;
        case 16:
            zand_const(&templval,15);
            break;
        case 32:
            zand_const(&templval, 31);
            break;
        case 64:
            zand_const(&templval,63);
            break;
        case 128:
            zand_const(&templval,127);
            break;
        case 256:
            ol("ld\th,0");
            break;
        default:
            const2(value & 0xffff);
            swap();
            zmod(&templval);
    }

    if ( lval->val_type == KIND_LONG ) {
        const2(0);
    }
}

/* Both operands are unsigned chars and their promoted values are already
   zero-extended in HL and DE. H and D are zero, so the byte op leaves the
   complete 16-bit result in HL. */
static void uchar_bitwise(const char *op)
{
    ol("ld\ta,l");
    outfmt("\t%s\te\n", op);
    ol("ld\tl,a");
}

/* Inclusive 'or' the primary and secondary */
/*      (results in primary) */
void zor(LVALUE* lval )
{
    switch (lval->val_type) {
    case KIND_LONGLONG:
        callrts("l_i64_or");
        Zsp += 8;
        break;
    case KIND_LONG:
    case KIND_CPTR:
        callrts("l_long_or");
        Zsp += 4;
        break;
    case KIND_CHAR:
        if (lval->ltype && lval->ltype->isunsigned) {
            uchar_bitwise("or");
            break;
        }
        callrts("l_or");
        break;
    default:
        callrts("l_or");
    }
}


int zor_handle_pow2(int64_t value)
{
    int c = 0;
    switch ( value ) {
        case 0:
            return 1;
        case 0x80:
            c++;
        case 0x40:
            c++;
        case 0x20:
            c++;
        case 0x10:
            c++;
        case 0x08:
            c++;
        case 0x04:
            c++;
        case 0x02:
            c++;
        case 0x01:
            c++;
            if ( IS_808x() ) return 0;
            outfmt("\tset\t%d,l\n",c-1);
            break;
        case 0x8000:
            c++;
        case 0x4000:
            c++;
        case 0x2000:
            c++;
        case 0x1000:
            c++;
        case 0x800:
            c++;
        case 0x400:
            c++;
        case 0x200:
            c++;
        case 0x100:
            c++;
            if ( IS_808x() ) return 0;
            outfmt("\tset\t%d,h\n",c-1);
            break;
        case 0x800000:
            c++;
        case 0x400000:
            c++;
        case 0x200000:
            c++;
        case 0x100000:
            c++;
        case 0x80000:
            c++;
        case 0x40000:
            c++;
        case 0x20000:
            c++;
        case 0x10000:
            c++;
            if ( IS_808x() ) return 0;
            outfmt("\tset\t%d,e\n",c-1);
            break;
        case 0x80000000:
            c++;
        case 0x40000000:
            c++;
        case 0x20000000:
            c++;
        case 0x10000000:
            c++;
        case 0x8000000:
            c++;
        case 0x4000000:
            c++;
        case 0x2000000:
            c++;
        case 0x1000000:
            c++;
            if ( IS_808x() ) return 0;
            outfmt("\tset\t%d,d\n",c-1);
            break;
    }
    return c;
}


void zor_const(LVALUE *lval, int64_t value64)
{
    int32_t value = (int32_t)value64;
    if ( lval->val_type == KIND_LONGLONG ) {
        llpush();
        vllongconst(value64);
        zor(lval);
    } else if ( lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR || lval->val_type == KIND_ACCUM32 ) {
        if ( zor_handle_pow2(value) ) {
            return;
        } else if ( (value & 0xFFFFFF00) == 0 ) {
            ol("ld\ta,l");
            ot("or\t"); outdec((value & 0xff)); nl();
            ol("ld\tl,a");
        } else if ( ( value & 0xFFFF00FF) == 0 ) {
            ol("ld\ta,h");
            ot("or\t"); outdec((value & 0xff00) >> 8); nl();
            ol("ld\th,a");
       } else if ( ( value & 0xFF00FFFF) == 0 ) {
            ol("ld\ta,e");
            ot("or\t"); outdec((value & 0xff0000) >> 16); nl();
            ol("ld\te,a");
       } else if ( ( value & 0x00FFFFFF) == 0 ) {
            ol("ld\ta,d");
            ot("or\t"); outdec((value & 0xff000000) >> 24); nl();
            ol("ld\td,a");
        } else if ( value != 0 ) {
            lpush();
            vlongconst(value);
            zor(lval);
        }
    } else {
        if ( zor_handle_pow2(value % 65536) ) {
            return;
        } else if ( ((value % 65536) & 0xff00) == 0 ) {
            ol("ld\ta,l");
            ot("or\t"); outdec(value & 0xff); nl();
            ol("ld\tl,a");
        } else if ( ((value % 65536) & 0x00ff) == 0 ) {
            ol("ld\ta,h");
            ot("or\t"); outdec((value & 0xff00) >> 8); nl();
            ol("ld\th,a");
        } else if ( value != 0 ) {
            const2(value & 0xffff);
            zor(lval);
        }
    }
}

/* Exclusive 'or' the primary and secondary */
/*      (results in primary) */
void zxor(LVALUE *lval)
{
    switch (lval->val_type) {
    case KIND_LONGLONG:
        callrts("l_i64_xor");
        Zsp += 8;
        break;
    case KIND_LONG:
    case KIND_CPTR:
        callrts("l_long_xor");
        Zsp += 4;
        break;
    case KIND_CHAR:
        if (lval->ltype && lval->ltype->isunsigned) {
            uchar_bitwise("xor");
            break;
        }
        callrts("l_xor");
        break;
    default:
        callrts("l_xor");
    }
}

void zxor_const(LVALUE *lval, int64_t value64)
{
    int32_t value = (int32_t)value64;
    if ( lval->val_type == KIND_LONGLONG ) {
        llpush();
        vllongconst(value64);
        zxor(lval);
    } else if ( lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR || lval->val_type == KIND_ACCUM32) {
        if ( (value & 0xFFFFFF00) == 0 ) {
            ol("ld\ta,l");
            ot("xor\t"); outdec(value % 256); nl();
            ol("ld\tl,a");
        } else if ( ( value & 0xFFFF00FF) == 0 ) {
            ol("ld\ta,h");
            ot("xor\t"); outdec((value & 0xff00) >> 8); nl();
            ol("ld\th,a");
       } else if ( ( value & 0xFF00FFFF) == 0 ) {
            ol("ld\ta,e");
            ot("xor\t"); outdec((value & 0xff0000) >> 16); nl();
            ol("ld\te,a");
       } else if ( ( value & 0x00FFFFFF) == 0 ) {
            ol("ld\ta,d");
            ot("xor\t"); outdec((value & 0xff000000) >> 24); nl();
            ol("ld\td,a");
        } else if ( ( value & 0xffffffff) == 0xffffffff ) {
            com(lval);
        } else if ( value != 0 ) {
            lpush();
            vlongconst(value);
            zxor(lval);
        }
    } else {
        if ( ((value % 65536) & 0xff00) == 0 ) {
            ol("ld\ta,l");
            ot("xor\t"); outdec(value & 0xff); nl();
            ol("ld\tl,a");
        } else if ( ((value % 65536) & 0x00ff) == 0 ) {
            ol("ld\ta,h");
            ot("xor\t"); outdec((value & 0xff00) >> 8); nl();
            ol("ld\th,a");
        } else if ( ( value & 0xffff) == 0xffff ) {
            com(lval);
        } else if ( value != 0 ) {
            const2(value & 0xffff);
            zxor(lval);
        }
    }
}


/* A mask whose every byte is 0x00 or 0xff clears those bytes in
   place. A mixed byte is left to the bit tests below. Returns 1
   when this mask was handled. */
static int and_whole_bytes(int bytes, uint32_t mask)
{
    unsigned b[4];
    int i;

    for (i = 0; i < bytes; i++) {
        b[i] = (mask >> (8 * i)) & 0xff;
        if (b[i] != 0 && b[i] != 0xff)
            return 0;
    }
    if (bytes == 2) {
        if (b[0] == 0 && b[1] == 0)
            vconst(0);
        else if (b[0] == 0)
            ol("ld\tl,0");
        else if (b[1] == 0)
            ol("ld\th,0");
        return 1;
    }
    if (b[0] == 0 && b[1] == 0 && b[2] == 0 && b[3] == 0) {
        vlongconst(0);
        return 1;
    }
    if (b[0] == 0 && b[1] == 0)
        vconst(0);
    else {
        if (b[0] == 0)
            ol("ld\tl,0");
        if (b[1] == 0)
            ol("ld\th,0");
    }
    if (b[2] == 0 && b[3] == 0)
        const2(0);
    else {
        if (b[2] == 0)
            ol("ld\te,0");
        if (b[3] == 0)
            ol("ld\td,0");
    }
    return 1;
}

/* 'And' the primary and secondary */
/*      (results in primary) */
void zand(LVALUE* lval)
{
    switch (lval->val_type) {
    case KIND_LONGLONG:
        callrts("l_i64_and");
        Zsp += 8;
        break;
    case KIND_LONG:
    case KIND_CPTR:
        callrts("l_long_and");
        Zsp += 4;
        break;
    case KIND_CHAR:
        if (lval->ltype && lval->ltype->isunsigned) {
            uchar_bitwise("and");
            break;
        }
        callrts("l_and");
        break;
    default:
        callrts("l_and");
    }
}

void zand_const(LVALUE *lval, int64_t value64)
{
    int32_t value = (int32_t)value64;
    if ( lval->val_type == KIND_LONGLONG ) {
        llpush();
        vllongconst(value64);
        zand(lval);
    } else if ( lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR || lval->val_type == KIND_ACCUM32) {
        if ( and_whole_bytes(4, (uint32_t)value) )
            return;
        if ( value == 0 ) {
            vlongconst(0);
        } else if ( value == 0xff ) {  // 5
            ol("ld\th,0");
            const2(0);
        } else if ( value >= 0 && value < 256 ) { // 9 bytes
            ol("ld\ta,l");
            ot("and\t"); outdec(value % 256); nl();
            ol("ld\tl,a");
            ol("ld\th,0");
            const2(0);
        } else if ( value == 0xffff ) { // 3 bytes
            const2(0);
        } else if ( value == 0xffffff ) { // 2 bytes
            ol("ld\td,0");
        } else if ( value == 0xffffffff ) {
            // Do nothing
        } else if ( (value & 0xffffff00) == 0xffffff00 ) {
           // Only the bottom 8 bits
           ol("ld\ta,l");
           outfmt("\tand\t%d\n",(value & 0xff));
           ol("ld\tl,a");
        } else if ( (value & 0xffff00ff) == 0xffff00ff  ) {
           // Only the bits 15-8
           ol("ld\ta,h");
           outfmt("\tand\t%d\n",(value & 0xff00)>>8);
           ol("ld\th,a");
        } else if ( (value & 0xff00ffff ) == 0xff00ffff) {
           // Only the bits 23-16
           ol("ld\ta,e");
           outfmt("\tand\t%d\n",(value & 0xff0000)>>16);
           ol("ld\te,a");
        } else if ( (value & 0x00ffffff) == 0x00ffffff ) {
           // Only the bits 32-23
           ol("ld\ta,d");
           outfmt("\tand\t%d\n",(value & 0xff000000) >> 24);
           ol("ld\td,a");
        } else if ( (value & 0xffff0000) == 0x00000000 ) {
            LVALUE tval = {0};

            tval.val_type = KIND_INT;
            tval.ltype = type_int;
            zand_const(&tval, value % 65536);
            const2(0);
        } else { // 13 bytes
            lpush(); // 4
            vlongconst(value); // 6
            zand(lval); // 3
        }
    } else {
        uint16_t val = value;
        if ( and_whole_bytes(2, val) )
            return;
        if ( val == 0 ) {
            vconst(0);
        } else if ( (value % 65536) == 0xff ) {
            ol("ld\th,0");
        } else if ( value >= 0 && value < 256 ) {
            // 6 bytes, library call is 6 bytes, this is faster
            ol("ld\ta,l");
            outfmt("\tand\t%d\n",value % 256);
            ol("ld\tl,a");
            ol("ld\th,0");
        } else if ( value % 256 == 0 ) {
            ol("ld\ta,h");
            outfmt("\tand\t%d\n",(value & 0xff00) >> 8);
            ol("ld\th,a");
            ol("ld\tl,0");
        } else if ( value == (uint16_t)0xffff ) {
            // Do nothing
        } else if ( val == 0xfffe ) {
            if ( IS_808x() ) {
                ol("ld\ta,l");
                ol("and\t254");
                ol("ld\tl,a");
            } else {
                ol("res\t0,l");
            }
        } else {
            const2(value & 0xffff);
            zand(lval);
        }
    }
}

/* Arithmetic shift right the secondary register number of */
/*      times in primary (results in primary) */
void asr(LVALUE* lval)
{
    switch (lval->val_type) {
    case KIND_LONGLONG:
        if (ulvalue(lval))
            callrts("l_i64_asr_u");
        else
            callrts("l_i64_asr");
        Zsp += 8;
        break;
    case KIND_LONG:
    case KIND_CPTR:
        if (ulvalue(lval))
            callrts("l_long_asr_u");
        else
            callrts("l_long_asr");
        Zsp += 4;
        break;
    default:
        if (ulvalue(lval))
            callrts("l_asr_u");
        else
            callrts("l_asr");
    }
}

void asr_const(LVALUE *lval, int64_t value64)
{
    int32_t value = (int32_t)value64;
    if ( lval->val_type == KIND_CHAR && ulvalue(lval) ) {
        int i;
        if ( value == 0 ) {
            return;
        } else if ( value >= 5 ) {
            int rotate_count = 8 - value;
            ol("ld\ta,l");
            if ( value == 5 && (IS_GBZ80() || IS_Z80N()) ) {
                rotate_count -= 4;
                if ( IS_GBZ80() ) ol("swap\ta"); else ol("swapnib");
            }
            for ( i = rotate_count; i < 0; i++ ) {
                ol("rrca");
            }
            for ( i = 0; i < rotate_count; i++ ) {
                ol("rlca");
            }
            outfmt("\tand\t%d\n", ( ((1 << (8-value)) - 1)));
            ol("ld\tl,a");
            return;
        } else if  (value < 8 ) {
            int rotate_count = value;
            ol("ld\ta,l");
            if ( value >= 4 && (IS_GBZ80() || IS_Z80N()) ) {
                rotate_count -= 4;
                if ( IS_GBZ80() ) ol("swap\ta"); else ol("swapnib");
            }
            for ( i = 0; i <rotate_count; i++ ) {
                ol("rrca");
            }
            outfmt("\tand\t%d\n", ( ((1 << (8-value)) - 1)));
            ol("ld\tl,a");
            return;
        }
    }

    if  (lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR || lval->val_type == KIND_ACCUM32 ) {
        /* The library saturates a count at or above the width. Masking
           it first turns `x >> 32` into `x >> 0`. */
        if ( value64 >= 32 ) {
            warningfmt("overflow","Right shifting by more than the size of the object");
            if ( ulvalue(lval) ) {
                vconst(0);
                const2(0);
            } else {
                ol("ld\ta,d");
                ol("rlca");
                ol("sbc\ta");
                ol("ld\td,a");
                ol("ld\te,a");
                ol("ld\th,a");
                ol("ld\tl,a");
            }
            return;
        }
        if ( value == 1 && !IS_808x() ) {
            if ( ulvalue(lval) ) { /* 8 bytes, 8 + 8 + 8 + 8 + 8 = 40T */
                ol("srl\td");
            } else {
                ol("sra\td");
            }
            ol("rr\te");
            ol("rr\th");
            ol("rr\tl");
        } else if ( value == 8 ) {
            if ( ulvalue(lval) ) {  /* 5 bytes, 4 + 4 + 4 +7 = 19T */
                ol("ld\tl,h");
                ol("ld\th,e");
                ol("ld\te,d");
                ol("ld\td,0");
            } else {   /* 9 bytes, 28T */
                ol("ld\tl,h");
                ol("ld\th,e");
                ol("ld\te,d");
                ol("ld\ta,d");
                ol("rlca");
                ol("sbc\ta");
                ol("ld\td,a");
            }
        } else if ( value == 9 && ulvalue(lval) ) {
            ol("ld\tl,h");  /* 5 bytes, 4+ 4 +4 +7 */
            ol("ld\th,e");
            ol("ld\te,d");
            ol("ld\td,0");
            if ( IS_808x() ) {
                ol("and\ta");   // 16 bytes + 40T = 59T
                ol("ld\ta,e");
                ol("rra");
                ol("ld\te,a");
                ol("ld\ta,h");
                ol("rra");
                ol("ld\th,a");
                ol("ld\ta,l");
                ol("rra");
                ol("ld\tl,a");
            } else {  // z80  + 8 +8 + 8 = 43T, 11 bytes
                ol("srl\te");
                ol("rr\th");
                ol("rr\tl");
            }
        } else if ( value == 10 && ulvalue(lval) && (c_speed_optimisation & OPT_RSHIFT32) && !IS_808x()  )  {
            ol("ld\tl,h"); /* 17 bytes, 19 + 48 = 67T */
            ol("ld\th,e");
            ol("ld\te,d");
            ol("ld\td,0");
            ol("srl\te");
            ol("rr\th");
            ol("rr\tl");
            ol("srl\te");
            ol("rr\th");
            ol("rr\tl");
        } else if ( (value == 11 || value == 12 || value == 13  || value == 14 ) && ulvalue(lval) ) {
            ol("ld\tl,h"); /* 12 bytes - shift by 8 initially */
            ol("ld\th,e");
            ol("ld\te,d");
            ol("ld\td,0");
            ot("ld\tc,"); outdec(value -8); nl();
            callrts("l_long_asr_uo");
        } else if ( value == 15 && ulvalue(lval) && !IS_808x() ) {
            if ( IS_GBZ80() ) {
                ol("rl\th");
                ol("ld\ta,e");
                ol("adc\te");
                ol("ld\tl,a");
                ol("ld\ta,d");
                ol("adc\td");
                ol("ld\th,a");
            } else {
                ol("ex\tde,hl"); /* 10 bytes, 45T */
                ol("rl\td");                // Lowest bit
                ol("adc\thl,hl");
            }
            ol("ld\tde,0");
            ol("rl\te");
        } else if ( value == 16 ) {
            if ( ulvalue(lval)) {
                ol("ex\tde,hl"); /* 4 bytes 14T */
                ol("ld\tde,0");
            } else {
                ol("ex\tde,hl"); /* 6 bytes 20T */
                ol("ld\ta,h");
                ol("rlca");
                ol("sbc\ta");
                ol("ld\td,a");
                ol("ld\te,a");
            }
        } else if ( value == 17 && ulvalue(lval)) {
            if ( IS_808x()) {
                ol("and\ta");  // 10 bytes, 38T
                ol("ld\ta,d");
                ol("rra");
                ol("ld\th,a");
                ol("ld\ta,e");
                ol("rra");
                ol("ld\tl,a");
            } else {
                ol("srl\td"); /* 8 bytes 30T */
                ol("rr\te");
                if ( IS_GBZ80() ) {
                    ol("ld\th,d");
                    ol("ld\tl,e");
                } else {
                    ol("ex\tde,hl");
                }
            }
            ol("ld\tde,0");
        } else if ( value == 18 && ulvalue(lval) && !IS_808x()) {
            if ( IS_GBZ80() ) {
                ol("ld\th,d");
                ol("ld\tl,e");
                ol("ld\tde,0");
            } else {
                ol("ld\thl,0"); /* 12 bytes, 46T */
                ol("ex\tde,hl");
            }
            ol("srl\th");
            ol("rr\tl");
            ol("srl\th");
            ol("rr\tl");
        } else if ( value == 20 && ulvalue(lval) && (c_speed_optimisation & OPT_RSHIFT32) && !IS_808x() ) {
            if ( IS_GBZ80() ) {
                ol("ld\th,d");
                ol("ld\tl,e");
            } else {
                ol("ex\tde,hl"); /* 20 bytes, 78T */
            }
            ol("ld\tde,0");
            ol("srl\th");
            ol("rr\tl");
            ol("srl\th");
            ol("rr\tl");
            ol("srl\th");
            ol("rr\tl");
            ol("srl\th");
            ol("rr\tl");
        } else if ( value == 23 && ulvalue(lval) && !IS_808x()) {
            ol("ld\tl,d"); /* 12 bytes, 37T */
            ol("rl\te");
            ol("rl\tl");
            ol("ld\th,0");
            ol("rl\th");
            ol("ld\tde,0");
        } else if ( value == 24 ) {
            if ( ulvalue(lval) ) {
                ol("ld\tl,d"); /* 6 bytes , 21T */
                ol("ld\th,0");
                ol("ld\tde,0");
            } else {
                ol("ld\tl,d"); /* 7 bytes , 28T */
                ol("ld\ta,d");
                ol("rlca");
                ol("sbc\ta");
                ol("ld\td,a");
                ol("ld\te,a");
                ol("ld\th,a");
            }
        } else if ( value == 25 && ulvalue(lval) && !IS_8080_CLASS() ) {
            ol("ld\tl,d"); /* 8 bytes, 29T */
            ol("ld\th,0");
            if ( IS_8085() ) ol("sra\thl"); else ol("srl\tl");
            ol("ld\tde,0");
        } else if ( value == 27 && ulvalue(lval)  && !IS_8080_CLASS()) {
            ol("ld\tl,d"); /* 12 bytes, 47T */
            ol("ld\th,0");
            if ( IS_8085() ) ol("sra\thl"); else ol("srl\tl");
            if ( IS_8085() ) ol("sra\thl"); else ol("srl\tl");
            if ( IS_8085() ) ol("sra\thl"); else ol("srl\tl");
            ol("ld\tde,0");
        } else if ( value == 30 && ulvalue(lval) && (c_speed_optimisation & OPT_RSHIFT32)  && !IS_808x() ) {
            ol("ld\tl,0"); /* 15 bytes, 51T */
            ol("rl\td");
            ol("rl\tl");
            ol("rl\td");
            ol("rl\tl");
            ol("ld\th,0");
            ol("ld\tde,0");
        } else if  ( value == 31 && ulvalue(lval)  && !IS_808x() ) {
            ol("ld\tl,0"); /* 12 bytes, 40T */
            ol("rl\td");
            ol("rl\tl");
            ol("ld\th,0");
            ol("ld\tde,0");
        } else if ( value != 0 ) {
            value &= 31;
            if ( value >= 16 && ulvalue(lval)) {  /* 7 bytes */
                ot("ld\thl,");outdec( value - 16); nl(); /* We don't want it marked as const otherwise it gets optimised away */
                callrts("l_asr_u");
                ol("inc\te");
            } else {
                lpush();  /* 11 bytes, optimised to 5 */
                vlongconst(value);
                asr(lval);
            }
        }
    } else if ( lval->val_type == KIND_LONGLONG ) {
        /* Same as the 32-bit arm: a masked count of 64 is a shift by 0. */
        if ( value64 >= 64 ) {
            warningfmt("overflow","Right shifting by more than the size of the object");
            value = 64;
        } else
            value &= 63;
        llpush();
        loada(value);
        if (ulvalue(lval)) {
            callrts("l_i64_asr_uo");
        } else {
            callrts("l_i64_asro");
        }
        Zsp += 8;
    } else {
        if ( value == 1 && IS_8085() ) {
            /* sra hl sign-fills. An unsigned shift clears the new top bit. */
            ol("sra\thl");
            if ( ulvalue(lval) ) {
                ol("ld\ta,127");
                ol("and\th");
                ol("ld\th,a");
            }
        } else if ( value == 1 && IS_808x() && ulvalue(lval) ) {
            ol("xor\ta");
            ol("ld\ta,h");
            ol("rra");
            ol("ld\th,a");
            ol("ld\ta,l");
            ol("rra");
            ol("ld\tl,a");
        } else if ( value == 1  && !IS_808x() ) { /* 4 bytes, 16T */
            if ( ulvalue(lval) ) {
                ol("srl\th");
            } else {
                ol("sra\th");
            }
            ol("rr\tl");
        } else if ( value == 8 ) {
            if ( ulvalue(lval) ) { /* 3 bytes, 11T */
                ol("ld\tl,h");
                ol("ld\th,0");
            } else { /* 5 bytes, 20 T */
                ol("ld\tl,h");
                ol("ld\ta,h");
                ol("rlca");
                ol("sbc\ta");
                ol("ld\th,a");
            }
        } else if ( value == 15 && ulvalue(lval) && (c_cpu != CPU_Z80N && !IS_808x()) ) {
            ol("rl\th");   /* 7 bytes, 26T */
            vconst(0);
            ol("rl\tl");
        } else if ( value == 2 ) { /* 8 bytes, 32T */
            asr_const(lval, 1);
            asr_const(lval, 1);
        } else if ( value >= 9 && value <= 14 && ulvalue(lval) && c_cpu != CPU_Z80N ) {
            /* >> 8 is three bytes. H is then zero, so the rest is logical. */
            int extra;

            ol("ld\tl,h");
            ol("ld\th,0");
            for ( extra = 8; extra < value; extra++ ) {
                if ( IS_8085() )
                    ol("sra\thl");
                else if ( IS_8080_CLASS() ) {
                    ol("ld\ta,l");
                    ol("and\ta");
                    ol("rra");
                    ol("ld\tl,a");
                } else
                    ol("srl\tl");
            }
        } else if ( value != 0 ) {
            if ( c_cpu == CPU_Z80N ) {   // 6 bytes, 22T
                ol("ex\tde,hl");   // 1, 4T
                outfmt("\tld\tb,%d\n", value & 15); // 2, 7T
                if ( ulvalue(lval) ) {   // 2, 8T
                    ol("bsrl\tde,b");
                } else {
                    ol("bsra\tde,b");
                }
                ol("ex\tde,hl");   // 1, 4T
            } else {
                const2(value & 0xffff);  /* 6 bytes */
                if ( ulvalue(lval))
                    callrts("l_asr_u_hl_by_e");
                else
                    callrts("l_asr_hl_by_e");
            }
        }
    }
}


/* Arithmetic left shift the secondary register number of */
/*      times in primary (results in primary) */
void asl(LVALUE* lval)
{
    switch (lval->val_type) {
    case KIND_LONGLONG:
        callrts("l_i64_asl");
        Zsp += 8;
        break;
    case KIND_LONG:
    case KIND_CPTR:
        callrts("l_long_asl");
        Zsp += 4;
        break;
    default:
        callrts("l_asl");
    }
}

/* Z80N bsla of HL by a constant 1..15. Same bytes as the open-coded form. */
static void emit_z80n_bsla_const(int n)
{
    ol("ex\tde,hl");
    outfmt("\tld\tb,%d\n", n);
    ol("bsla\tde,b");
    ol("ex\tde,hl");
}

void asl_16bit_const(int value)
{
    switch ( value ) {
        case 0:
            return;
        case 10:  // 7 bytes, 8 + 8 + 4 + 7 = 27T
            if ( c_cpu == CPU_Z80N ) {  // 6 bytes, 23T
                emit_z80n_bsla_const(10);
            } else if ( !IS_808x()) {
                ol("sla\tl");
                ol("sla\tl");
                ol("ld\th,l");
                ol("ld\tl,0");
            } else {
                ol("ld\ta,l");
                ol("rlca");
                ol("rlca");
                ol("and\t252");
                ol("ld\th,a");
                ol("ld\tl,0");
            }
            break;
        case 9: // 6 bytes, 8 + 4 + 7 = 19T
            if ( IS_808x()) {
                ol("ld\ta,l");
                ol("and\ta");
                ol("rla");
                ol("ld\th,a");
                ol("ld\tl,0");
            } else {
                ol("sla\tl");
                ol("ld\th,l");
                ol("ld\tl,0");
            }
            break;
        case 8: // 3 bytes, 4 + 7 = 11T
            ol("ld\th,l");
            ol("ld\tl,0");
            break;
        case 7:
            if ( c_cpu == CPU_Z80N ) {  // 6 bytes, 23T
                emit_z80n_bsla_const(7);
                break;
            } else if ( c_speed_optimisation & OPT_LSHIFT32  && !IS_808x() ) {
                ol("rr\th");  // 9 bytes, 8 + 4  + 8 + 7 + 8 = 35T
                ol("ld\th,l");
                ol("rr\th");
                ol("ld\tl,0");
                ol("rr\tl");
                break;
            }
            ol("add\thl,hl");  // 77T
        case 6:
            if ( c_cpu == CPU_Z80N ) {  // 6 bytes, 23T
                emit_z80n_bsla_const(6);
                break;
            }
            ol("add\thl,hl");  // 66T
            // Fall through
        case 5:  // 5 bytes, 55T
            if ( c_cpu == CPU_Z80N ) {  // 6 bytes, 23T
                emit_z80n_bsla_const(5);
                break;
            }
            ol("add\thl,hl");  // 55T
        case 4:   // 4 bytes, 44T
            if ( c_cpu == CPU_Z80N ) {  // 6 bytes, 23T
                emit_z80n_bsla_const(4);
                break;
            }
            ol("add\thl,hl"); // 44T
        case 3:
            ol("add\thl,hl"); // 33T
        case 2:
            ol("add\thl,hl"); // 22T
        case 1:
            ol("add\thl,hl"); // 11T
            break;
        default: // 7 bytes
            if ( value >= 16 ) {
                warningfmt("overflow","Left shifting by more than the size of the object");
                vconst(0);
            } else if ( c_cpu == CPU_Z80N ) {  // 6 bytes, 23T
                emit_z80n_bsla_const(value & 15);
            } else {
                const2(value & 0xffff);
                swap();
                callrts("l_asl");
            }
            break;
    }
}

void asl_const(LVALUE *lval, int64_t value64)
{
    int32_t value = (int32_t)value64;
    if ( lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR  ) {
        if ( value64 >= 32 ) {
            warningfmt("overflow","Left shifting by more than the size of the object");
            vconst(0);
            const2(0);
            return;
        }
        switch ( value ) {
        case 0:
            return;
        case 24: // 6 bytes, 4 + 7 + 10 = 21T
            ol("ld\td,l");
            ol("ld\te,0");
            vconst(0);
            break;
        case 18: // 6 btes
            ol("add\thl,hl");
        case 17: // 5 bytes
            ol("add\thl,hl");  // 5 bytes, 11 + 4 + 10 = 25T
            // Fall through
        case 16: // 4 bytes
            swap();
            vconst(0);
            break;
        case 8: // 5 bytes, 4 + 4 + 4 +7 = 19T
            ol("ld\td,e");
            ol("ld\te,h");
            ol("ld\th,l");
            ol("ld\tl,0");
            break;
        case 1: /* 5 bytes, 11 + 8 + 8 = 27T */
            emit_asl_dehl();
            break;
        case 7:
            loada( value );
            callrts("l_long_aslo");
            break;
        case 9:
        case 10:
        case 11:
        case 12:
        case 13:
        case 14:
            // Shift by 8, 10 bytes, 4 + 4 + 4+ 7 = 19T +
            ol("ld\td,e");
            ol("ld\te,h");
            ol("ld\th,l");
            ol("ld\tl,0");
            loada( value - 8 );
            callrts("l_long_aslo");
            break;
        default: //  5 bytes
            value &= 31;
            if (  value >= 16 ) {
                asl_16bit_const(value - 16);
                swap();
                ot("ld\thl,"); outdec(0); nl();
            } else {
                loada( value );
                callrts("l_long_aslo");
            }
            break;
        }
    } else if ( lval->val_type == KIND_LONGLONG ) {
        if ( value64 >= 64 ) {
            warningfmt("overflow","Left shifting by more than the size of the object");
            vllongconst_exact(0);
        } else {
            llpush();
            loada(value & 63);
            callrts("l_i64_aslo");
            Zsp += 8;
        }
    } else {
        asl_16bit_const(value);
    }
}


static void set_carry(LVALUE *lval)
{
    lval->val_type = KIND_CARRY;
    lval->ltype = type_carry;
}

static void set_int(LVALUE *lval)
{
    lval->val_type = KIND_INT;
    lval->ltype = type_int;
}

/* Form logical negation of primary register */
void lneg(LVALUE* lval)
{
    switch (lval->val_type) {
    case KIND_LONGLONG:
        callrts("l_i64_lneg");
        lval->val_type = KIND_INT;
        lval->ltype = type_int;
        break;
    case KIND_ACCUM32:
    case KIND_LONG:
    case KIND_CPTR:
        lval->val_type = KIND_INT;
        lval->ltype = type_int;
        callrts("l_long_lneg");
        break;
    case KIND_CARRY:
        set_carry(lval);
        ol("ccf");
        break;
    case KIND_DOUBLE:
    case KIND_FLOAT16:
        gen_conv_to_bool_decimal(lval->val_type);
        /* fall through */
    default:
        set_int(lval);
        callrts("l_lneg");
    }
}

/* Form two's complement of primary register */
void neg(LVALUE* lval)
{
    switch (lval->val_type) {
    case KIND_LONGLONG:
        callrts("l_i64_neg");
        break;
    case KIND_LONG:
    case KIND_CPTR:
        callrts("l_long_neg");
        break;
    case KIND_FLOAT16:
        ol("ld\ta,h");
        ol("xor\t128");
        ol("ld\th,a");
        break;
    case KIND_ACCUM32:
        dcallrts("fnegate", KIND_ACCUM32);
        break;
    case KIND_ACCUM16:
        dcallrts("fnegate", KIND_ACCUM16);
        break;
    case KIND_DOUBLE:
        switch ( c_maths_mode ) {
        case MATHS_IEEE:
           ol("ld\ta,d");
           ol("xor\t128");
           ol("ld\td,a");
           break;
        case MATHS_MBFS:
           ol("ld\ta,e");
           ol("xor\t128");
           ol("ld\te,a");
           break;
        default:
            dcallrts("fnegate",KIND_DOUBLE);
        }
        break;
    default:
        callrts("l_neg");
    }
}

/* Form one's complement of primary register */
void com(LVALUE* lval)
{
    switch (lval->val_type) {
    case KIND_LONGLONG:
        callrts("l_i64_com");
        break;
    case KIND_LONG:
    case KIND_CPTR:
        callrts("l_long_com");
        break;
    default:
        callrts("l_com");
    }
}


/*
 * Increment value held in main register
 */

void inc(LVALUE* lval)
{
    switch (lval->val_type) {
    case KIND_DOUBLE:
        // FA = value to be incremented
        gen_push_float(lval->val_type);
        switch ( c_maths_mode ) {
        case MATHS_IEEE:
            vlongconst(0x3f800000); // +1.0
            break;
        case MATHS_MBFS:
            vlongconst(0x81000000); // +1.0
            break;
        case MATHS_AM9511:
            vlongconst(0x01800000); // +1.0
            break;
        default:
            gen_load_constant_as_float(1, KIND_DOUBLE, 1);
        }
        dcallrts("fadd",KIND_DOUBLE);
        Zsp += c_fp_size;
        break;
    case KIND_FLOAT16:
        gen_push_float(lval->val_type);
        vconst(0x3c00); // +1.0
        dcallrts("fadd",KIND_FLOAT16);
        Zsp += 2;
        break;
    case KIND_LONGLONG:
        callrts("l_i64_inc");
        break;
    case KIND_LONG:
    case KIND_CPTR:
        callrts("l_inclong");
        break;
    case KIND_ACCUM16:
        ol("inc\th");
        break;
    case KIND_ACCUM32:
        ol("inc\tde");
        break;
    default:
        ol("inc\thl");
    }
}

/*
 * Decrement value held in main register
 */

void dec(LVALUE* lval)
{
    switch (lval->val_type) {
    case KIND_DOUBLE:
        // FA = value to be incremented
        gen_push_float(lval->val_type);
        switch ( c_maths_mode ) {
        case MATHS_IEEE:
            vlongconst(0xbf800000); // -1.0
            break;
        case MATHS_MBFS:
            vlongconst(0x81800000); // -1.0
            break;
        case MATHS_AM9511:
            vlongconst(0x81800000); // -1.0
            break;
        default:
            gen_load_constant_as_float(-1,KIND_DOUBLE, 0);
        }
        callrts("fadd");
        Zsp += c_fp_size;
        break;
    case KIND_FLOAT16:
        gen_push_float(lval->val_type);
        vconst(0xbc00); // -1.0
        dcallrts("fadd",KIND_FLOAT16);
        Zsp += 2;
        break;
    case KIND_LONGLONG:
        callrts("l_i64_dec");
        break;
    case KIND_LONG:
    case KIND_CPTR:
        callrts("l_declong");
        break;
    case KIND_ACCUM16:
        ol("dec\th");
        break;
    case KIND_ACCUM32:
        ol("dec\tde");
        break;
    default:
        ol("dec\thl");
    }
}

/* Following are the conditional operators */
/* They compare the secondary register against the primary */
/* and put a literal 1 in the primary if the condition is */
/* true, otherwise they clear the primary register */

void dummy(LVALUE *lval)
{
    /* Dummy function to allows us to check for c/nc at end of if clause */
}

/* test for equal to zero */
void eq0(LVALUE* lval, int label)
{
    check_lastop_was_comparison(lval);
    switch (lval->val_type) {
    case KIND_LONGLONG:
        callrts("l_i64_eq0");
        break;
    case KIND_DOUBLE:
    case KIND_FLOAT16:
        float_to_test(lval);
        ol("ld\ta,h");
        ol("or\tl");
        break;
    case KIND_ACCUM32:
    case KIND_LONG:
        ol("ld\ta,h");
        ol("or\tl");
        ol("or\td");
        ol("or\te");
        break;
    case KIND_CPTR:
        ol("ld\ta,e");
        ol("or\th");
        ol("or\tl");
        break;
    default:
        ol("ld\ta,h");
        ol("or\tl");
    }
    opjump("nz,", label, 0);
}



void zeq_const(LVALUE *lval, int64_t value64)
{
    int32_t value = (int32_t)value64;
    if ( lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR) {
        if ( value == 0 ) {
            if ( lval->val_type == KIND_CPTR) {
                ol("ld\ta,e");
            } else {
                ol("ld\ta,d");
                ol("or\te");
            }
            ol("or\th");
            ol("or\tl");
            if ( IS_808x() ) {
                ol("jp\tnz,ASMPC+4");
            } else {
                ol("jr\tnz,ASMPC+3"); // 2, 12/7
            }
            ol("scf");
            set_carry(lval);
        } else if ( c_speed_optimisation & OPT_LONG_COMPARE && !IS_8080_CLASS() && !IS_GBZ80() ) {
            constbc((uint32_t)value % 65536);
            if ( IS_8085() ) {                  // 17 bytes or 14 with zero top word
                if ( (uint32_t)value / 65536 == 0 ) {
                    ol("sub\thl,bc");
                    ol("jp\tnz,ASMPC+9");
                    ol("ld\ta,d");
                    ol("or\te");
                    ol("scf");
                    ol("jp\tz,ASMPC+4");
                    ol("and\ta");               // reset carry
                } else {
                    ol("sub\thl,bc");
                    ol("jp\tnz,ASMPC+12");
                    // Carry should still be reset if zero
                    ol("ex\tde,hl");
                    constbc((uint32_t)value / 65536);
                    ol("sub\thl,bc");
                    ol("scf");
                    ol("jp\tz,ASMPC+4");
                    ol("and\ta");               // reset carry
                }
            } else {                            // 18 bytes or 14 with zero top word
                if ( (uint32_t)value / 65536 == 0 ) {
                    ol("and\ta");
                    ol("sbc\thl,bc");
                    ol("jr\tnz,ASMPC+7");
                    ol("ld\ta,d");
                    ol("or\te");
                    ol("scf");
                    ol("jr\tz,ASMPC+3");
                    ol("and\ta");               // reset carry
                } else {
                    ol("and\ta");
                    ol("sbc\thl,bc");
                    ol("jr\tnz,ASMPC+11");
                    // Carry should still be reset if zero
                    ol("ex\tde,hl");
                    constbc((uint32_t)value / 65536);
                    ol("sbc\thl,bc");
                    ol("scf");
                    ol("jr\tz,ASMPC+3");
                    ol("and\ta");               // reset carry
                }
            }
            set_carry(lval);
        } else {
            lpush();  // 11 bytes
            vlongconst(value);
            zeq(lval);
        }
    } else if ( lval->val_type == KIND_CHAR ) {
        if ( value == 0 ) {
            ol("ld\ta,l");  // 5 bytes
            ol("and\ta");
            if ( IS_808x() ) {
                ol("jp\tnz,ASMPC+4");
            } else {
                ol("jr\tnz,ASMPC+3");
            }
            ol("scf");
        } else {
            ol("ld\ta,l");  // 7 bytes
            outfmt("\tcp\t%d\n", (value % 256));
            ol("scf");
            if ( IS_808x() ) {
                ol("jp\tz,ASMPC+4");
            } else {
                ol("jr\tz,ASMPC+3");
            }
            ol("ccf");
        }
        set_carry(lval);
    } else if ( lval->val_type == KIND_LONGLONG) {
        llpush();
        vllongconst(value64);
        zeq(lval);
    } else {
        if ( value == 0 ) {
            ol("ld\ta,h");
            ol("or\tl");
            if ( IS_808x() ) {
                ol("jp\tnz,ASMPC+4");
            } else {
                ol("jr\tnz,ASMPC+3");
            }
            ol("scf");
            set_carry(lval);
        } else if ( IS_808x() || IS_GBZ80() ) {
            const2(value & 0xffff);
            set_int(lval);
            callrts("l_eq");
        } else {
            const2(value & 0xffff);  // 10 bytes
            ol("and\ta");
            ol("sbc\thl,de");
            ol("scf");
            ol("jr\tz,ASMPC+3");
            ol("ccf");
            set_carry(lval);
        }
    }
}

/* Test for equal */
void zeq(LVALUE* lval)
{
    lval->ptr_type = KIND_NONE;
    switch (lval->val_type) {
    case KIND_LONGLONG:
        callrts("l_i64_eq");
        Zsp += 8;
        set_int(lval);
        break;
    case KIND_LONG:
    case KIND_CPTR:
    case KIND_ACCUM32:
        set_int(lval);
        callrts("l_long_eq");
        Zsp += 4;
        break;
    case KIND_FLOAT16:
        dcallrts("feq",lval->val_type);
        set_int(lval);
        Zsp += 2;
        break;
    case KIND_DOUBLE:
        set_int(lval);
        dcallrts("feq",lval->val_type);
        Zsp += c_fp_size;
        break;
    case KIND_CHAR:
        if (c_speed_optimisation & OPT_CHAR_COMPARE ) {
            set_carry(lval);
            ol("ld\ta,l");
            ol("sub\te");
            ol("and\ta");
            if ( IS_808x() ) {
                ol("jp\tnz,ASMPC+4");
            } else {
                ol("jr\tnz,ASMPC+3");
            }
            ol("scf");
            break;
        };
    default:
        if ( lval->val_type == KIND_ACCUM16 ) zpop();
        if ( c_speed_optimisation & OPT_INT_COMPARE && !IS_808x() && !IS_GBZ80() && lval->val_type != KIND_ACCUM16 ) {
            ol("and\ta");
            ol("sbc\thl,de");
            ol("scf");
            ol("jr\tz,ASMPC+3");
            ol("ccf");
            set_carry(lval);
        } else {
            set_int(lval);
            callrts("l_eq");
        }
    }
}

void zne_const(LVALUE *lval, int64_t value64)
{
    int32_t value = (int32_t)value64;
    if ( lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR) {
        if ( value == 0 ) {
            if ( lval->val_type == KIND_CPTR) {
                ol("ld\ta,e");
            } else {
                ol("ld\ta,d");
                ol("or\te");
            }
            ol("or\th");
            ol("or\tl");
            if ( IS_808x() ) {
                ol("jp\tz,ASMPC+4");
            } else {
                ol("jr\tz,ASMPC+3");
            }
            ol("scf");
            set_carry(lval);
        } else {
            if ( c_speed_optimisation & OPT_LONG_COMPARE && !IS_8080_CLASS() && !IS_GBZ80() ) {
                constbc((uint32_t)value % 65536);
                if ( IS_8085() ) {              // 17 bytes, 14 bytes if zero top word
                    if ( (uint32_t)value / 65536 == 0 ) {
                        ol("sub\thl,bc");
                        ol("jp\tnz,ASMPC+5");   // into scf
                        ol("ld\ta,d");
                        ol("or\te");
                        ol("scf");
                        ol("jp\tnz,ASMPC+4");
                        ol("and\ta");           // reset carry
                    } else {
                        ol("sub\thl,bc");
                        ol("jp\tnz,ASMPC+8");   // into scf
                        // Carry should still be reset if zero
                        ol("ex\tde,hl");
                        constbc((uint32_t)value / 65536);
                        ol("sub\thl,bc");
                        ol("scf");
                        ol("jp\tnz,ASMPC+4");   // into scf
                        ol("and\ta");           // reset carry
                    }
                } else {                        // 18 bytes, 14 bytes if zero top word
                    if ( (uint32_t)value / 65536 == 0 ) {
                        ol("and\ta");
                        ol("sbc\thl,bc");
                        ol("jr\tnz,ASMPC+4");   // into scf
                        ol("ld\ta,d");
                        ol("or\te");
                        ol("scf");
                        ol("jr\tnz,ASMPC+3");
                        ol("and\ta");           // reset carry
                    } else {
                        ol("and\ta");
                        ol("sbc\thl,bc");
                        ol("jr\tnz,ASMPC+8");   // into scf
                        // Carry should still be reset if zero
                        ol("ex\tde,hl");
                        constbc((uint32_t)value / 65536);
                        ol("sbc\thl,bc");
                        ol("scf");
                        ol("jr\tnz,ASMPC+3");   // into scf
                        ol("and\ta");           // reset carry
                    }
                }
                set_carry(lval);
            } else {
                lpush();  // 11 bytes
                vlongconst(value);
                zne(lval);
            }
        }
    } else if ( lval->val_type == KIND_CHAR ) {
         if ( value == 0 ) {
            ol("ld\ta,l");  // 5 bytes
            ol("and\ta");
            if ( IS_808x() ) {
                ol("jp\tz,ASMPC+4");
            } else {
                ol("jr\tz,ASMPC+3");
            }
            ol("scf");
        } else {
            ol("ld\ta,l");  // 6 bytes
            outfmt("\tcp\t%d\n", (value % 256));  /* z = 1, c = 0 */
            if ( IS_808x() ) {
                ol("jp\tz,ASMPC+4");
            } else {
                ol("jr\tz,ASMPC+3");
            }
            ol("scf");
        }
        set_carry(lval);
    } else if ( lval->val_type == KIND_LONGLONG) {
        llpush();
        vllongconst(value64);
        zne(lval);
    } else {
        if ( value == 0 ) {
            ol("ld\ta,h");
            ol("or\tl");
            if ( IS_808x() ) {
                ol("jp\tz,ASMPC+4");
            } else {
                ol("jr\tz,ASMPC+3");
            }
            ol("scf");
        } else if ( IS_808x() || IS_GBZ80() ) {
            const2(value & 0xffff);
            set_int(lval);
            callrts("l_ne");
        } else {
            const2(value & 0xffff);  // 10 bytes
            ol("and\ta");
            ol("sbc\thl,de");
            ol("scf");
            ol("jr\tnz,ASMPC+3");
            ol("ccf");
        }
        set_carry(lval);
    }
}

/* Test for not equal */
void zne(LVALUE* lval)
{
    lval->ptr_type = KIND_NONE;
    switch (lval->val_type) {
    case KIND_LONGLONG:
        callrts("l_i64_ne");
        Zsp += 8;
        set_int(lval);
        break;
    case KIND_LONG:
    case KIND_CPTR:
    case KIND_ACCUM32:
        set_int(lval);
        callrts("l_long_ne");
        Zsp += 4;
        break;
    case KIND_FLOAT16:
        dcallrts("fne",lval->val_type);
        set_int(lval);
        Zsp += 2;
        break;
    case KIND_DOUBLE:
        dcallrts("fne",lval->val_type);
        set_int(lval);
        Zsp += c_fp_size;
        break;
    case KIND_CHAR:
        if (c_speed_optimisation & OPT_CHAR_COMPARE ) {
            set_carry(lval);
            ol("ld\ta,l");
            ol("sub\te");
            ol("and\ta");
            if ( IS_808x() ) {
                ol("jp\tz,ASMPC+4");
            } else {
                ol("jr\tz,ASMPC+3");
            }
            ol("scf");
            break;
        }
    default:
        if ( lval->val_type == KIND_ACCUM16 ) zpop();
        if ( c_speed_optimisation & OPT_INT_COMPARE && !IS_808x() && !IS_GBZ80() && lval->val_type != KIND_ACCUM16 ) {
            ol("and\ta"); // 7 bytes
            ol("sbc\thl,de");
            ol("scf");
            ol("jr\tnz,ASMPC+3");
            ol("ccf");
            set_carry(lval);
        } else {
            set_int(lval);
            callrts("l_ne");
        }
    }
}


/* Carry means signed HL < value. The rotates bias H by 0x8000. */
static void cmp_signed_lt(uint32_t value)
{
    ol("ld\ta,l");
    outfmt("\tsub\t%d\n", ((uint32_t)value % 256) & 0xff);
    ol("ld\ta,h");
    ol("rla");
    ol("ccf");
    ol("rra");
    outfmt("\tsbc\t%d\n", (0x80 + ((uint32_t)value / 256)) & 0xff);
}

/* Carry means signed HL > value. H is biased, then subtracted from
   the biased constant. */
static void cmp_signed_gt(uint32_t value)
{
    unsigned hi = (0x80 + ((value >> 8) & 0xff)) & 0xff;

    ol("ld\ta,h");
    ol("xor\t128");
    ol("ld\th,a");
    outfmt("\tld\ta,%d\n", value & 0xff);
    ol("sub\tl");
    /* ld a,0 is rewritten to xor a, which clears the borrow from sub. */
    if ( hi == 0 )
        ol("ld\ta,0\t;carry");
    else
        outfmt("\tld\ta,%d\n", hi);
    ol("sbc\th");
}

/* Carry means signed L > value. */
static void cmp_schar_gt(uint32_t value)
{
    ol("ld\ta,l");
    ol("xor\t128");
    ol("ld\tl,a");
    outfmt("\tld\ta,%d\n", (0x80 + (value % 256)) % 256);
    ol("sub\tl");
}

/* Signed HL <= 0. rlca leaves the sign in carry. Both jumps land on
   the label after scf, so a following ccf inverts the test and
   ld hl,0 / rl l turns the carry into 0 or 1. A counted skip into
   that conversion is moved by the peephole. */
static void cmp_signed_le0(void)
{
    int done = getlabel();

    ol("ld\ta,h");
    ol("rlca");
    opjumpr("c,", done);
    ol("or\tl");
    opjumpr("nz,", done);
    ol("scf");
    postlabel(done);
}

void zlt_const(LVALUE *lval, int64_t value64)
{
    uint32_t value = (uint32_t)value64;
    if ( lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR) {
        if ( value == 0 ) {
            if ( ulvalue(lval) ) {
                ol("and\ta");
            } else {
                ol("ld\ta,d");
                ol("rla");
            }
            set_carry(lval);
        } else if ( !IS_808x() ) {
            ol("ld\ta,l");  // 12 bytes (unsigned), 15 bytes (signed) vs 11 bytes + call
            outfmt("\tsub\t%d\n", (value % 65536) % 256);
            ol("ld\ta,h");
            outfmt("\tsbc\t%d\n", (value % 65536) / 256);
            ol("ld\ta,e");
            outfmt("\tsbc\t%d\n", (value / 65536) % 256);
            ol("ld\ta,d");
            if ( ulvalue(lval)) {
                outfmt("\tsbc\t%d\n", (value / 65536) / 256);
            } else {
                ol("rla");
                ol("ccf");
                ol("rra");
                outfmt("\tsbc\t%d\n", (0x80 + ((uint32_t)(value /65536) / 256)) & 0xff);
            }
            set_carry(lval);
        } else {
            /* No inline 32-bit compare on 8080/8085. l_long_lt is signed. */
            lpush();
            vlongconst(value);
            if (ulvalue(lval))
                callrts("l_long_ult");
            else
                callrts("l_long_lt");
            set_int(lval);
            Zsp += 4;
        }
    } else if ( lval->val_type == KIND_CHAR && ulvalue(lval)) {
        if ( value == 0 ) {
            ol("and\ta");
        } else {
            ol("ld\ta,l");
            outfmt("\tsub\t%d\n", (value % 256));
        }
        set_carry(lval);
    } else if ( lval->val_type == KIND_CHAR) {
        // We're signed here
        if ( value == 0 ) {
            ol("ld\ta,l");
            ol("rla");
        } else {
            ol("ld\ta,l");
            ol("xor\t128");
            outfmt("\tsub\t%d\n", (0x80 + (value % 256)) % 256);
        }
        set_carry(lval);
    } else if ( lval->val_type == KIND_INT || lval->val_type == KIND_PTR ) {
        if ( value == 0 ) {
            if ( ulvalue(lval) ) {
                ol("and\ta");
                set_carry(lval);
            } else {
                ol("ld\ta,h");
                ol("rla");
                set_carry(lval);
            }
        } else {
            if ( ulvalue(lval)) {
                if ( IS_808x() || IS_GBZ80() ) {
                    ol("ld\ta,l");  // 6 bytes
                    outfmt("\tsub\t%d\n", ((uint32_t)value % 256) & 0xff);
                    ol("ld\ta,h");
                    outfmt("\tsbc\t%d\n", ((uint32_t)value / 256) & 0xff);
                    set_carry(lval);
                } else {
                    const2(value & 0xffff);  // 6 bytes
                    ol("and\ta");
                    ol("sbc\thl,de");
                    set_carry(lval);
                }
            } else {
                ol("ld\ta,l"); // 9 bytesz
                outfmt("\tsub\t%d\n", ((uint32_t)value % 256) & 0xff);
                ol("ld\ta,h");
                ol("rla");
                ol("ccf");
                ol("rra");
                outfmt("\tsbc\t%d\n", (0x80 +  ((uint32_t)value / 256)) & 0xff);
                set_carry(lval);
            }
        }
    } else if ( lval->val_type == KIND_LONGLONG) {
        llpush();
        vllongconst(value64);
        zlt(lval);
    } else {
        const2(value & 0xffff);  // 7 bytes
        swap();
        zlt(lval);
    }
}

/* Test for less than*/
void zlt(LVALUE* lval)
{
    lval->ptr_type = KIND_NONE;
    switch (lval->val_type) {
    case KIND_LONGLONG:
        if (ulvalue(lval))
            callrts("l_i64_ult");
        else
            callrts("l_i64_lt");
        set_int(lval);
        Zsp += 8;
        break;
    case KIND_LONG:
    case KIND_CPTR:
    case KIND_ACCUM32:
        if (ulvalue(lval))
            callrts("l_long_ult");
        else
            callrts("l_long_lt");
        Zsp += 4;
        set_int(lval);
        break;
    case KIND_FLOAT16:
        dcallrts("flt",lval->val_type);
        set_int(lval);
        Zsp += 2;
        break;
    case KIND_DOUBLE:
        dcallrts("flt",lval->val_type);
        set_int(lval);
        Zsp += c_fp_size;
        break;
    case KIND_CHAR:
        if (c_speed_optimisation & OPT_CHAR_COMPARE ) {
            if (ulvalue(lval)) {
                ol("ld\ta,e");
                ol("sub\tl");
            } else {
                ol("ld\ta,e");
                ol("sub\tl");
                ol("rra");
                ol("xor\te");
                ol("xor\tl");
                ol("rlca");
            }
            set_carry(lval);
            break;
        }
    default:
        if ( lval->val_type == KIND_ACCUM16 ) zpop();
        if (ulvalue(lval)) {
            if ( IS_808x() || IS_GBZ80() ) {
                ol("ld\ta,e");
                ol("sub\tl");
                ol("ld\ta,d");
                ol("sbc\th");
                set_carry(lval);
            } else {
           // callrts("l_ult");
            // de = lhs, hl = rhs
                swap();
                ol("and\ta");
                ol("sbc\thl,de");
                set_carry(lval);
            }
        } else {
            callrts("l_lt");
            set_int(lval);
        }
    }
}



void zle_const(LVALUE *lval, int64_t value64)
{
    uint32_t value = (uint32_t)value64;
    if ( lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR) {
       if ( value ==  0 && !IS_808x() ) {
            int done = 0;

            if ( lval->val_type == KIND_CPTR) {
                ol("ld\ta,e");
            } else {
                ol("ld\ta,d");
                if ( !ulvalue(lval)) {
                    /* Same landing point as the int test: the skip must
                       not be a byte count into the 0/1 conversion. */
                    done = getlabel();
                    ol("rlca");
                    opjumpr("c,", done);
                }
                ol("or\te"); // We know MSBit was 0, so no point shifting it back in
            }
            ol("or\th");
            ol("or\tl");
            if (done)
                opjumpr("nz,", done);
            else
                ol("jr\tnz,ASMPC+3");
            ol("scf");
            if (done)
                postlabel(done);
            set_carry(lval);
       } else {
            lpush();  // 11 bytes
            vlongconst(value);
            zle(lval);
       }
    } else if ( lval->val_type == KIND_CHAR && ulvalue(lval)) {
        outfmt("\tld\ta,%d\n", (value % 256));
        ol("sub\tl");
        ol("ccf");
        set_carry(lval);
    } else if ( lval->val_type == KIND_LONGLONG) {
        llpush();
        vllongconst(value64);
        zle(lval);
    } else if ( lval->val_type == KIND_CHAR ) {
        cmp_schar_gt(value);
        ol("ccf");
        set_carry(lval);
    } else if ( value == 0 && !ulvalue(lval) &&
                ( !IS_808x() || lval->val_type == KIND_INT ) ) {
        cmp_signed_le0();
        set_carry(lval);
    } else if ( value == 0 && ulvalue(lval) ) {
        /* Unsigned <= 0 is == 0. The sign test mis-reads a set top bit. */
        ol("ld\ta,h");
        ol("or\tl");
        if ( IS_808x() ) {
            ol("jp\tnz,ASMPC+4");
        } else {
            ol("jr\tnz,ASMPC+3");
        }
        ol("scf");
        set_carry(lval);
    } else if ( !ulvalue(lval) && lval->val_type == KIND_INT ) {
        cmp_signed_gt(value);
        ol("ccf");
        set_carry(lval);
    } else {
        const2(value & 0xffff);  // 7 bytes
        swap();
        zle(lval);
    }
}

/* Test for less than or equal to (signed/unsigned) */
void zle(LVALUE* lval)
{
    lval->ptr_type = KIND_NONE;
    switch (lval->val_type) {
    case KIND_LONGLONG:
        if (ulvalue(lval))
            callrts("l_i64_ule");
        else
            callrts("l_i64_le");
        set_int(lval);
        Zsp += 8;
        break;
    case KIND_LONG:
    case KIND_CPTR:
    case KIND_ACCUM32:
        if (ulvalue(lval))
            callrts("l_long_ule");
        else
            callrts("l_long_le");
        set_int(lval);
        Zsp += 4;
        break;
    case KIND_FLOAT16:
        dcallrts("fle",lval->val_type);
        set_int(lval);
        Zsp += 2;
        break;
    case KIND_DOUBLE:
        dcallrts("fle",lval->val_type);
        set_int(lval);
        Zsp += c_fp_size;
        break;
    case KIND_CHAR:
        if (c_speed_optimisation & OPT_CHAR_COMPARE && !IS_808x()) {
            if (ulvalue(lval)) { /* unsigned */
                ol("ld\ta,e");
                ol("sub\tl"); /* If l < e then carry clear */
                ol("jr\tnz,ASMPC+3"); /* If zero, then set carry */
                ol("scf");
            } else {
                int label = getlabel();
                ol("ld\ta,e");
                ol("sub\tl");
                ol("rra");
                ol("scf");
                opjumpr("z,", label);
                ol("xor\te");
                ol("xor\tl");
                ol("rlca");
                postlabel(label);
            }
            set_carry(lval);
            break;
        }
    default:
        if ( lval->val_type == KIND_ACCUM16 ) zpop();
        if (ulvalue(lval)) {
            if ( IS_808x() || IS_GBZ80() ) {
                ol("ld\ta,l");
                ol("sub\te");
                ol("ld\ta,h");
                ol("sbc\td");
                ol("ccf");
                set_carry(lval);
            } else {
                // de = lhs, hl = rhs
                ol("and\ta");
                ol("sbc\thl,de");
                ol("ccf");
                set_carry(lval);
            }
           // callrts("l_ule");
        } else {
            callrts("l_le");
            set_int(lval);
        }
    }
}

void zgt_const(LVALUE *lval, int64_t value64)
{
    uint32_t value = (uint32_t)value64;
    if ( lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR) {
        if ( value == 0 && ulvalue(lval) ) {
            if ( lval->val_type == KIND_CPTR ) {
                ol("ld\ta,e");
            } else {
                ol("ld\ta,d");
                ol("or\te");
            }
            ol("or\th");
            ol("or\tl");
            if ( IS_808x() ) {
                ol("jp\tz,ASMPC+4");
            } else {
                ol("jr\tz,ASMPC+3");
            }
            ol("scf");
            set_carry(lval);
        } else {
            lpush();
            vlongconst(value);
            zgt(lval);
        }
    } else if ( lval->val_type == KIND_CHAR && ulvalue(lval)) {
        outfmt("\tld\ta,%d\n", (value % 256));
        ol("sub\tl");
        set_carry(lval);
    } else if ( lval->val_type == KIND_CHAR ) {
        cmp_schar_gt(value);
        set_carry(lval);
    } else if ( value == 0 && lval->val_type == KIND_INT && ulvalue(lval)) {
        ol("ld\ta,h");
        ol("or\tl");
        if ( IS_808x() ) {
            ol("jp\tz,ASMPC+4");
        } else {
            ol("jr\tz,ASMPC+3");
        }
        ol("scf");
        set_carry(lval);
    } else if ( value == 0 && lval->val_type == KIND_INT ) {
        cmp_signed_le0();
        ol("ccf");
        set_carry(lval);
    } else if ( lval->val_type == KIND_LONGLONG) {
        llpush();
        vllongconst(value64);
        zgt(lval);
    } else if ( !ulvalue(lval) && lval->val_type == KIND_INT ) {
        cmp_signed_gt(value);
        set_carry(lval);
    } else {
        const2(value & 0xffff);  // 7 bytes
        swap();
        zgt(lval);
    }
}

/* Test for greater than (signed/unsigned) */
void zgt(LVALUE* lval)
{
    lval->ptr_type = KIND_NONE;
    switch (lval->val_type) {
    case KIND_LONGLONG:
        if (ulvalue(lval))
            callrts("l_i64_ugt");
        else
            callrts("l_i64_gt");
        set_int(lval);
        Zsp += 8;
        break;
    case KIND_LONG:
    case KIND_CPTR:
    case KIND_ACCUM32:
        if (ulvalue(lval))
            callrts("l_long_ugt");
        else
            callrts("l_long_gt");
        set_int(lval);
        Zsp += 4;
        break;
    case KIND_FLOAT16:
        dcallrts("fgt",lval->val_type);
        set_int(lval);
        Zsp += 2;
        break;
    case KIND_DOUBLE:
        dcallrts("fgt",lval->val_type);
        Zsp += c_fp_size;
        set_int(lval);
        break;
    case KIND_CHAR:
        if (c_speed_optimisation & OPT_CHAR_COMPARE ) {
            if (ulvalue(lval)) {
                ol("ld\ta,l");
                ol("sub\te");
            } else {
                ol("ld\ta,l");
                ol("sub\te");
                ol("rra");
                ol("xor\te");
                ol("xor\tl");
                ol("rlca");
            }
            set_carry(lval);
            break;
        }
    default:
        if ( lval->val_type == KIND_ACCUM16 ) zpop();
        if (ulvalue(lval)) {
            if ( IS_808x() || IS_GBZ80() ) {
                outfmt("\tld\ta,e\n");
                ol("ld\ta,l");
                ol("sub\te");
                ol("ld\ta,h");
                ol("sbc\td");
                set_carry(lval);
            } else {
                ol("and\ta");
                ol("sbc\thl,de");
                set_carry(lval);
            }
//            callrts("l_ugt");
        } else {
            set_int(lval);
            callrts("l_gt");
        }
    }
}


void zge_const(LVALUE *lval, int64_t value64)
{
    uint32_t value = (uint32_t)value64;
    if ( lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR) {
        if ( value == 0 ) {
            if ( ulvalue(lval) ) {
                ol("scf");
            } else {
                ol("ld\ta,d");
                ol("rla");
                ol("ccf");
            }
            set_carry(lval);
            return;
        }
        lpush();
        vlongconst(value);
        zge(lval);
    } else if ( lval->val_type == KIND_CHAR ) {
        if ( ulvalue(lval) ) {
            ol("ld\ta,l");
            outfmt("\tsub\t%d\n", (value % 256));
            ol("ccf");
        } else {
            ol("ld\ta,l");
            ol("xor\t128");
            outfmt("\tsub\t%d\n", (0x80 + (value % 256)) % 256);
            ol("ccf");
        }
        set_carry(lval);
    } else if ( lval->val_type == KIND_LONGLONG) {
        llpush();
        vllongconst(value64);
        zge(lval);
    } else {
        if ( value == 0 ) {
            if ( ulvalue(lval) ) {
                ol("scf");
            } else {
                ol("ld\ta,h");
                ol("rla");
                ol("ccf");
            }
            set_carry(lval);
        } else if ( !ulvalue(lval) && lval->val_type == KIND_INT ) {
            cmp_signed_lt(value);
            ol("ccf");
            set_carry(lval);
        } else {
            const2(value & 0xffff);  // 7 bytes
            swap();
            zge(lval);
        }
    }
}

/* Test for greater than or equal to */
void zge(LVALUE* lval)
{
    lval->ptr_type = KIND_NONE;
    switch (lval->val_type) {
    case KIND_LONGLONG:
        if (ulvalue(lval))
            callrts("l_i64_uge");
        else
            callrts("l_i64_ge");
        set_int(lval);
        Zsp += 8;
        break;
    case KIND_LONG:
    case KIND_CPTR:
    case KIND_ACCUM32:
        if (ulvalue(lval))
            callrts("l_long_uge");
        else
            callrts("l_long_ge");
        Zsp += 4;
        set_int(lval);
        break;
    case KIND_FLOAT16:
        dcallrts("fge",lval->val_type);
        set_int(lval);
        Zsp += 2;
        break;
    case KIND_DOUBLE:
        dcallrts("fge",lval->val_type);
        set_int(lval);
        Zsp += c_fp_size;
        break;
    case KIND_CHAR:
        if (c_speed_optimisation & OPT_CHAR_COMPARE && !IS_808x()) {
            if (ulvalue(lval)) {
                ol("ld\ta,l");
                ol("sub\te"); /* If e (RHS) > l, carry set */
                ol("jr\tnz,ASMPC+3"); /* If l == e then we need to set carry */
                ol("scf");
            } else {
                int label = getlabel();
                ol("ld\ta,e");
                ol("sub\tl");
                ol("rra");
                ol("scf");
                opjumpr("z,", label);
                ol("xor\te");
                ol("xor\tl");
                ol("rlca");
                ol("ccf");
                postlabel(label);
            }
            set_carry(lval);
            break;
        }
    default:
        if ( lval->val_type == KIND_ACCUM16 ) zpop();
        if (ulvalue(lval)) {
            if ( c_speed_optimisation & OPT_INT_COMPARE && !IS_808x() && !IS_GBZ80() && lval->val_type != KIND_ACCUM16 ) {
                swap();
                ol("and\ta");
                ol("sbc\thl,de");
                ol("ccf");
                set_carry(lval);
            } else {
                callrts("l_uge");
                set_int(lval);
            }
        } else {
            callrts("l_ge");
            set_int(lval);
        }
    }
}


/*
 *      Routines for conversion between different types, kept in this
 *      file to aid conversion etc
 */


void gen_conv_carry2int(void)
{
    vconst(0);
    if ( !IS_808x() ) {
        ol("rl\tl");
    } else {
        ol("ld\ta,0\t;carry");
        ol("rla");
        ol("ld\tl,a");
    }
}

/* The low byte of ~ and unary - depends only on the operand's low byte.
   Replacing the call is valid only when that call is still the last staged
   line, because the next action discards the high byte. A shift, a divide,
   or a test leaves some other line there. 64-bit helpers keep the value in
   memory, not in L. inc a leaves carry alone, as l_neg does. */
int narrow_byte_unop = 1;

static int rewind_staged_call(const char *name)
{
    char line[48];
    size_t n;
    char *at;

    if (!narrow_byte_unop || stagenext == NULL || stagenext <= stage)
        return 0;
    n = (size_t)snprintf(line, sizeof(line), "\tcall\t%s\n", name);
    if (n >= sizeof(line) || (size_t)(stagenext - stage) < n)
        return 0;
    at = stagenext - n;
    if (memcmp(at, line, n) != 0)
        return 0;
    if (at != stage && at[-1] != '\n')
        return 0;
    clearstage(at, NULL);
    return 1;
}

static void narrow_byte_unop_tail(void)
{
    if (rewind_staged_call("l_com") || rewind_staged_call("l_long_com")) {
        ol("ld\ta,l");
        ol("cpl");
        ol("ld\tl,a");
    } else if (rewind_staged_call("l_neg") || rewind_staged_call("l_long_neg")) {
        ol("ld\ta,l");
        ol("cpl");
        ol("inc\ta");
        ol("ld\tl,a");
    }
}

void gen_conv_uint2char(void)
{
    narrow_byte_unop_tail();
    ol("ld\th,0");
}

void gen_conv_sint2char(void)
{
    narrow_byte_unop_tail();
    ol("ld\ta,l");
    callrts("l_sxt");
}

/* Z is set when the source is zero. ld hl does not change flags.
   inc l is one byte, so the skip matches the carry-flag materialisation. */
static void gen_conv_bool_from_z(void)
{
    ol("ld\thl,0");
    if (IS_808x())
        ol("jp\tz,ASMPC+4");
    else
        ol("jr\tz,ASMPC+3");
    ol("inc\tl");
}

void gen_conv_to_bool_int(void)
{
    ol("ld\ta,h");
    ol("or\tl");
    gen_conv_bool_from_z();
}

void gen_conv_to_bool_long(void)
{
    ol("ld\ta,d");
    ol("or\te");
    ol("or\th");
    ol("or\tl");
    gen_conv_bool_from_z();
}

/* A far pointer's high byte is not part of the value. eq0 tests E, H and L. */
void gen_conv_to_bool_cptr(void)
{
    ol("ld\ta,e");
    ol("or\th");
    ol("or\tl");
    gen_conv_bool_from_z();
}

void gen_conv_to_bool_llong(void)
{
    callrts("l_i64_eq0");
    gen_conv_bool_from_z();
}

/* Nonzero test. deq would leave HL set when the value is zero.
   Float16 0.0 is the same bits as integer 0, including -0.0 via l_f16_ne.
   An _Accum zero is the all-zero integer pattern, so it uses the HL test. */
void gen_conv_to_bool_decimal(Kind from)
{
    if (from == KIND_FLOAT16) {
        gen_push_float(KIND_FLOAT16);
        vconst(0);
        dcallrts("fne", KIND_FLOAT16);
        Zsp += 2;
        return;
    }
    gen_push_float(KIND_DOUBLE);
    vconst(0);
    zconvert_to_decimal(KIND_INT, KIND_DOUBLE, 1);
    dcallrts("fne", KIND_DOUBLE);
    Zsp += c_fp_size;
}

/* Unsigned int to long */
void gen_conv_uint2long(void)
{
    const2(0);
}

/* Signed int to long */
void gen_conv_sint2long(void)
{
    // ol("ld\ta,h");
    // ol("rla");
    // ol("sbc\ta");
    // ol("ld\te,a");
    // ol("ld\td,a");
    callrts("l_int2long_s");
}



/* Swap double positions on stack */
void gen_swap_float(Kind type)
{
    if (type == KIND_FLOAT16 || type == KIND_ACCUM16) {
        ex_sp_hl();
    } else {
        callrts("fswap");
    }
}

void vlongconst(zdouble val)
{
    uint32_t l = (uint32_t)(int64_t)val;
    vconst(l % 65536);
    const2(l / 65536);
}

void vlongconst_exact(uint32_t val)
{
    vconst(val & 0xffff);
    const2(val >> 16);
}

void vllongconst(zdouble val)
{
    load_llong_into_acc(val);
}

void vllongconst_exact(uint64_t val)
{
    load_llong_bits_into_acc_exact(val);
}


/* push bc leaves BC alone, so a repeated word is one ld bc. */
static void push_bc_words(const uint16_t *words, int count)
{
    int loaded = 0;
    uint16_t held = 0;
    int i;

    for ( i = 0; i < count; i++ ) {
        if ( loaded == 0 || held != words[i] ) {
            constbc(words[i]);
            held = words[i];
            loaded = 1;
        }
        push("bc");
    }
}

void vlongconst_tostack(zdouble val)
{
    uint32_t l = (uint32_t)(int64_t)val;
    uint16_t w[2];

    w[0] = (uint16_t)(l >> 16);
    w[1] = (uint16_t)l;
    push_bc_words(w, 2);
}

void vlongconst_tostack_exact(uint32_t val)
{
    uint16_t w[2];

    w[0] = (uint16_t)(val >> 16);
    w[1] = (uint16_t)val;
    push_bc_words(w, 2);
}

void vllongconst_tostack(zdouble val)
{
    uint64_t v;
    uint16_t w[4];

    v = val;
    w[0] = (uint16_t)(v >> 48);
    w[1] = (uint16_t)(v >> 32);
    w[2] = (uint16_t)(v >> 16);
    w[3] = (uint16_t)v;
    push_bc_words(w, 4);
}

void vllongconst_tostack_exact(uint64_t v)
{
    uint16_t w[4];

    w[0] = (uint16_t)(v >> 48);
    w[1] = (uint16_t)(v >> 32);
    w[2] = (uint16_t)(v >> 16);
    w[3] = (uint16_t)v;
    push_bc_words(w, 4);
}


/*
 * load constant into primary register
 */
void vconst(int64_t val)
{
    if (val < 0)
        val += 65536;
    immed();
    outdec(val % 65536);
    ot(";const\n");
}

/*
 * load constant into secondary register
 */
void const2(int32_t val)
{
    if (val < 0)
        val += 65536;
    immed2();
    outdec(val & 0xffff);
    nl();
}

void constbc(int32_t val)
{
    if (val < 0)
        val += 65536;
    ot("ld\tbc,");
    outdec(val);
    nl();
}

void addbchl(int val)
{
    ot("ld\tbc,");
    outdec(val);
    outstr("\n\tadd\thl,bc\n");
}



/*
 *      Print prefix for global defintion
 */

void GlobalPrefix(void)
{
    ot("GLOBAL\t");
}


/*
 *  Emit a LINE opcode for assembler
 *  error reporting
 */

void gen_emit_line(int line)
{
    char filen[FILENAME_LEN];
    char  *ptr;

    snprintf(filen, sizeof(filen),"%s", Filename[0] == '\"'? Filename + 1 : Filename);
    if ( (ptr = strrchr(filen,'\"')) != NULL ) {
        *ptr = 0;
    }

    if ( currfn ) {
        outfmt("\tC_LINE\t%d,\"%s::%s::%d::%d\"\n", line, filen,currfn->name,ncmp,current_block);
    } else {
        outfmt("\tC_LINE\t%d,\"%s\"\n", line, filen);
    }
}



/* Prefix for assembler */

void prefix(void)
{
    outbyte('.');
}

/* Print specified number as label */
void printlabel(int label)
{
    outfmt("i_%d", label);
}

/* One copy of each section name, which stays valid: a name can be in use after a #pragma has replaced it */
static char **section_names;
static int    n_section_names;

char *intern_section(const char *name)
{
    int i;

    for (i = 0; i < n_section_names; i++)
        if (strcmp(section_names[i], name) == 0)
            return section_names[i];
    section_names = REALLOC(section_names, (n_section_names + 1) * sizeof(*section_names));
    return section_names[n_section_names++] = STRDUP(name);
}

void free_section_names(void)
{
    while (n_section_names > 0)
        free(section_names[--n_section_names]);
    FREENULL(section_names);
}

void gen_switch_section(const char* section_name)
{
    /* If the same section don't do anything */
    if (strcmp(section_name, current_section) == 0) {
        return;
    }
    outfmt("\tSECTION\t%s\n", section_name);
    current_section = section_name;
}

void gen_push_frame(void)
{
    if ( (currfn->flags & NAKED) == 0) {
        if ( currfn->flags & SAVEFRAME ) {
            if ( !IS_808x() && !IS_GBZ80() ) {
                ol("push\tix");
            } else {
                ol("push\taf");
            }
        } else if (c_debug_entry_points) {
            callrts("l_debug_push_frame");
        }
    }
}

void gen_pop_frame(void)
{
    if ( (currfn->flags & NAKED) == 0) {
        if ( currfn->flags & SAVEFRAME ) {
            if ( !IS_808x() && !IS_GBZ80() ) {
                ol("pop\tix");
            } else {
                /* Guaranteed to be the AF gen_push_frame pushed. On the
                   VM1 that restores MF. An unknown word must not come here. */
                ol("pop\taf");
            }
        } else if (c_debug_entry_points) {
            callrts("l_debug_pop_frame");
        }
    }
}


void gen_builtin_strcpy(void)
{
    int label;
    // hl holds src on entry, on stack= dest
    ol("pop\tde");
    ol("push\tde");
    label = getlabel();
    if ( IS_GBZ80() ) {
        postlabel(label);
        ol("ld\ta,(hl+)");
        ol("ld\t(de),a");
        ol("inc\tde");
        ol("and\ta");
        outstr("\tjr\tnz,");
        printlabel(label);
        nl();
    } else {
        ol("xor\ta");
        postlabel(label);
        ol("cp\t(hl)");
        ol("ldi");
        outstr("\tjr\tnz,");
        printlabel(label);
        nl();
    }
    ol("pop\thl");
}


/* Character is in HL and the buffer is on the stack. Park the character in E. */
static void builtin_char_from_hl(void)
{
    if ( IS_GBZ80() ) {
        ol("ld\td,h");
        ol("ld\te,l");
    } else {
        ol("ex\tde,hl");
    }
    ol("pop\thl");
    Zsp += 2;
}

void gen_builtin_strchr(int32_t c)
{
    int startlabel, endlabel;
    if ( c == -1 ) {
        /* hl = c, stack = buffer */
        builtin_char_from_hl();
    } else {
        /* hl = buffer */
        outstr("\tld\te,"); outdec(c % 256); nl();
    }
    startlabel = getlabel();
    endlabel = getlabel();
    postlabel(startlabel);
    ol("ld\ta,(hl)");
    ol("cp\te");
    outstr("\tjr\tz,");
    printlabel(endlabel); nl();
    ol("and\ta");
    ol("inc\thl");
    outstr("\tjr\tnz,");
    printlabel(startlabel); nl();
    ol("ld\th,a");
    ol("ld\tl,h");
    postlabel(endlabel);
}

void gen_builtin_memset(int32_t c, int32_t s)
{
    if ( c == -1 ) {
        /* Entry hl = c, on stack = buffer */
        builtin_char_from_hl();
    } else {
        /* hl is buffer - data load happens a bit later*/
    }
    ol("push\thl");

    /* Now decide what to do about the count */
    if ( s < 4 ) {
        int i;
        for ( i = 0; i < s; i++ ) {
            if ( i  != 0 ) {
                ol("inc\thl");
            }
            if ( c != -1 ) {
                outstr("\tld\t(hl),"); outdec(c % 256); nl();
            } else {
                ol("ld\t(hl),e");
            }
        }
    } else if ( s <= 256 ) {
        int looplabel = getlabel();
        if ( c != -1 ) {
            outstr("\tld\te,"); outdec(c % 256); nl();
        }
        outstr("\tld\tb,"); outdec(s % 256); nl();
        postlabel(looplabel);
        ol("ld\t(hl),e");
        ol("inc\thl");
        outstr("\tdjnz\t"); printlabel(looplabel); nl();
    } else {
        if ( c != -1 ) {
            outstr("\tld\t(hl),"); outdec(c % 256); nl();
        } else {
            ol("ld\t(hl),e");
        }
        ol("ld\td,h");
        ol("ld\te,l");
        ol("inc\tde");
        outstr("\tld\tbc,"); outdec((s % 65536) - 1); nl();
        ol("ldir");
    }
    ol("pop\thl");
}

void gen_builtin_memcpy(int32_t src, int32_t n)
{
    if ( src == -1 ) {
        /* Entry hl = src, on stack = dst */
        ol("pop\tde");  /* dst */
        ol("push\tde");
        Zsp += 2;
        outstr("\tld\tbc,"); outdec(n % 65536); nl();
    ol("ldir");
    } else {
        /* hl is dst */
        ol("push\thl");
        ol("ex\tde,hl");
        outstr("\tld\thl,"); outdec(src % 65536); nl();
        outstr("\tld\tbc,"); outdec(n % 65536); nl();
    ol("ldir");
    }
    ol("pop\thl");
}


void copy_to_stack(char *label, int stack_offset,  int size)
{
    vconst(stack_offset);
    ol("add\thl,sp");
    ol("ex\tde,hl");
    outstr("\tld\thl,"); outname(label, 1); nl();
    outfmt("\tld\tbc,%d\n",size);
    ol("ldir");
}

void copy_to_extern(const char *src, const char *dest, int size)
{
    if ( size == 1 ) {
        outfmt("\tld\ta,(_%s)\n",src);  // 6 bytes
        outfmt("\tld\t(_%s),a\n",dest);
    } else if ( size == 2 ) {
        outfmt("\tld\thl,(_%s)\n",src);  // 6 bytes
        outfmt("\tld\t(_%s),hl\n",dest);
    } else {
        outfmt("\tld\thl,_%s\n",src);  // 11 bytes
        outfmt("\tld\tde,_%s\n",dest);
        outfmt("\tld\tbc,%d\n",size);
        outfmt("\tldir\n",src);
    }
}


/* Rabbit I/O space selector. Both spaces address 16 bits and carry a byte, so
   the only thing that varies is the prefix: plain `__sfr` is internal (ioi,
   where the on-chip peripheral registers live, and what inp()/outp() use),
   `__sfr __banked` is external (ioe). */
static const char *rabbit_io_prefix(SYMBOL *sym)
{
    return sym->type == KIND_PORT16 ? "\tioe" : "\tioi";
}

void gen_intrinsic_in(SYMBOL *sym)
{
    if ( c_cpu & CPU_RABBIT ) {
        /* The prefix binds to the instruction and must share its line; a lone
           `ioi` is a syntax error. Byte-wide: `ld hl,(N)` would read the
           adjacent port N+1 as the high half. */
        outstr(rabbit_io_prefix(sym)); outstr("\tld\ta,("); outname(sym->name, 1); outstr(")"); nl();
        if ( c_cpu == CPU_R2KA ) {
            ol("nop"); // Rabbit bug workaround
        }
        ol("ld\tl,a");
        ol("ld\th,0");
        return;
    } else if ( IS_GBZ80() ) {
        outstr("\tldh\ta,("); outname(sym->name, 1); outstr(")"); nl();
        ol("ld\tl,a");
        ol("ld\th,0");
        return;
    }
    if (sym->type == KIND_PORT8 ) {
        if ( c_cpu == CPU_Z180 || IS_EZ80() ) {
            outstr("\tin0\tl,("); outname(sym->name, 1); outstr(")"); nl();
        } else {
            outstr("\tin\ta,("); outname(sym->name, 1); outstr(")"); nl();
            ol("ld\tl,a");
        }
        ol("ld\th,0");
    } else {
        outstr("\tld\ta,");  outname(sym->name, 1); outstr(" / 256"); nl();
        outstr("\tin\ta,("); outname(sym->name, 1); outstr(" % 256)"); nl();
        ol("ld\tl,a");
        ol("ld\th,0");
    }
}

void gen_intrinsic_out(SYMBOL *sym)
{
    if ( c_cpu & CPU_RABBIT ) {
        ol("ld\ta,l");
        outstr(rabbit_io_prefix(sym)); outstr("\tld\t("); outname(sym->name, 1); outstr("),a"); nl();
        if ( c_cpu == CPU_R2KA ) {
            ol("nop"); // Rabbit bug workaround
        }
        return;
    } else if ( IS_GBZ80() ) {
        ol("ld\ta,l");
        outstr("\tldh\t("); outname(sym->name, 1); outstr("),a"); nl();
        return;
    }
    if (sym->type == KIND_PORT8 ) {
        if ( c_cpu == CPU_Z180 || IS_EZ80() ) {
            outstr("\tout0\t("); outname(sym->name, 1); outstr("),l"); nl();
        } else {
            ol("ld\ta,l");
            outstr("\tout\t("); outname(sym->name, 1); outstr("),a"); nl();
        }
    } else {
        ol("ld\ta,l");
        outstr("\tld\tbc,"); outname(sym->name, 1);  nl();
        ol("out\t(c),a");
    }
}


int zinterruptoffset(void)
{
    if ( IS_808x() || IS_GBZ80() ) {
        return 8;
    }
    return 12;
}

void gen_interrupt_enter(SYMBOL *func)
{
    // __critical __interrupt(0) -> push
    // __interrupt -> ei push
    // __critical __interrupt -> push
    if ( (func->ctype->flags & CRITICAL) == 0 && func->ctype->funcattrs.interrupt < 0 ) {
        if ( c_cpu & CPU_RABBIT ) ol("ipres");
        else ol("ei");
    }

    ol("push\taf");
    ol("push\tbc");
    ol("push\tde");
    ol("push\thl");
    if ( !IS_808x() && !IS_GBZ80() ) {
        ol("push\tix");
        ol("push\tiy");
    }

}
void gen_interrupt_leave(SYMBOL *func)
{
    if ( !IS_808x() && !IS_GBZ80() ) {
        ol("pop\tiy");
        ol("pop\tix");
    }
    ol("pop\thl");
    ol("pop\tde");
    ol("pop\tbc");
    ol("pop\taf");

    // __critical __interrupt -> retn
    // Rabbit, 808x and gbz80 -> ret
    // __interrupt -> reti
    // 808x -> ret
    // __interrupt(n) -> ei, reti
    // Rabbit -> ipres, reti
    // 808x -> ei, ret

    if ( (func->ctype->flags & CRITICAL) == CRITICAL && func->ctype->funcattrs.interrupt < 0 ) {
        if ( (c_cpu & CPU_RABBIT) || IS_808x() || IS_GBZ80() ) ol("ret");
        else ol("retn");
    } else if ( (func->ctype->flags & CRITICAL) == 0 && func->ctype->funcattrs.interrupt < 0 ) {
        if ( IS_808x() ) ol("ret");
        else ol("reti");
    } else {
        if ( c_cpu & CPU_RABBIT ) ol("ipres");
        else ol("ei");
        if ( IS_808x() ) ol("ret");
        else ol("reti");
    }
    nl();
    nl();
}



void gen_critical_reset(void)
{
    critical_marks = 0;
}

int gen_critical_marks(void)
{
    return critical_marks;
}

void gen_critical_marks_set(int n)
{
    critical_marks = n;
}

int gen_critical_mark_at(int depth)
{
    if (depth <= 0 || depth > critical_marks)
        return 0;
    return critical_mark[depth - 1];
}

void gen_critical_enter(void)
{
    if ( c_cpu & CPU_RABBIT ) {
        ol("ipset\t3");
    } else if ( !CPU_KEEPS_INT_STATE() ) {
        ol("di");
    } else {
        callrts("l_push_di");
        Zsp -= 2;
    }
    /* docritical() rejects a nested block. A silent drop here
       would leave a word that no return can pop. */
    if ( critical_marks >= CRITICAL_MARKS ) {
        errorfmt("Too many nested __critical sections", 1);
    } else {
        critical_mark[critical_marks++] = Zsp;
    }
}

void gen_critical_leave(void)
{
    if ( c_cpu & CPU_RABBIT ) {
        ol("ipres");
    } else if ( !CPU_KEEPS_INT_STATE() ) {
        ol("ei");
    } else {
        callrts("l_pop_ei");
        Zsp += 2;
    }
    if ( critical_marks > 0 )
        critical_marks--;
}

void gen_critical_state(int *marks, int *mark_out)
{
    int i;

    *marks = critical_marks;
    for ( i = 0; i < CRITICAL_MARKS; i++ )
        mark_out[i] = critical_mark[i];
}

/* The other block pops the enable word at target_mark. Copy it there
   when this block entered at a different SP. Flagless and Rabbit push
   no word. modstk keeps HL: a short adjust uses BC, and a long adjust
   parks HL. */
static void gen_critical_align_mark(int target_marks, int target_mark)
{
    int src;
    int off;

    if ( !CPU_KEEPS_INT_STATE() )
        return;
    if ( critical_marks <= 0 || critical_marks != target_marks )
        return;
    src = critical_mark[critical_marks - 1];
    if ( src == target_mark )
        return;
    off = src - Zsp;
    if ( off < 0 )
        return;
    if ( off == 0 ) {
        pop("hl");
    } else {
        vconst(off);
        ol("add\thl,sp");
        ol("ld\ta,(hl)");
        ol("inc\thl");
        ol("ld\th,(hl)");
        ol("ld\tl,a");
    }
    Zsp = modstk(target_mark + 2, KIND_INT, NO, YES);
    push("hl");
}

/* Pop each open level above target_marks, then adjust to target_sp.
   The caller saves and restores the straight-line depth. */
static void gen_critical_drain(int target_marks, int target_sp, int target_mark)
{
    if ( target_marks > critical_marks ) {
        errorfmt("goto into __critical", 0);
        modstk(target_sp, KIND_NONE, NO, YES);
        return;
    }
    while ( critical_marks > target_marks ) {
        Zsp = modstk(critical_mark[critical_marks - 1], KIND_NONE, NO, YES);
        gen_critical_leave();
    }
    gen_critical_align_mark(target_marks, target_mark);
    modstk(target_sp, KIND_NONE, NO, YES);
}

/* Leave levels above target_marks, then set SP to target_sp.
   Parsing continues at the depth from before the jump. */
static void gen_critical_transfer(int from_marks, int from_sp, const int *from_mark,
                                  int target_marks, int target_sp, int target_mark)
{
    int saved_marks;
    int saved_zsp;
    int saved_mark[CRITICAL_MARKS];
    int i;

    saved_marks = critical_marks;
    saved_zsp = Zsp;
    for ( i = 0; i < CRITICAL_MARKS; i++ )
        saved_mark[i] = critical_mark[i];
    critical_marks = from_marks;
    Zsp = from_sp;
    if ( from_mark ) {
        for ( i = 0; i < CRITICAL_MARKS; i++ )
            critical_mark[i] = from_mark[i];
    }
    gen_critical_drain(target_marks, target_sp, target_mark);
    critical_marks = saved_marks;
    Zsp = saved_zsp;
    for ( i = 0; i < CRITICAL_MARKS; i++ )
        critical_mark[i] = saved_mark[i];
}

void gen_critical_jump(int target_marks, int target_sp, int target_mark)
{
    gen_critical_transfer(critical_marks, Zsp, NULL, target_marks, target_sp, target_mark);
}

void gen_critical_jump_from(int from_marks, int from_sp, const int *from_mark,
                            int target_marks, int target_sp, int target_mark)
{
    gen_critical_transfer(from_marks, from_sp, from_mark, target_marks, target_sp, target_mark);
}



void zconvert_from_decimal(Kind from, Kind to, unsigned char isunsigned)
{
    if ( to == KIND_LONGLONG ) {
        if ( isunsigned ) dcallrts("f2ullong",from);
        else dcallrts("f2sllong",from);
    } else if ( to == KIND_LONG || to == KIND_CPTR ) {
        if ( isunsigned ) dcallrts("f2ulong",from);
        else dcallrts("f2slong",from);
    } else if ( isunsigned ) {
        dcallrts("f2uint",from);
    } else {
        dcallrts("f2sint",from);
    }
}

void gen_load_constant_as_float(double val, Kind to, unsigned char isunsigned)
{
    unsigned char  fa[8] = {0};
    LVALUE lval = {0};

    if ( to == KIND_FLOAT16 ) {
        lval.const_val = val;
        lval.val_type = KIND_FLOAT16;
        load_double_into_fa(&lval);
    } else if ( c_fp_size == 4 ) {
        dofloat(c_maths_mode,val, fa);
        vconst((fa[1] << 8) | fa[0]);
        const2((fa[3] << 8) | fa[2]);
    } else {
        // Long doubles, for integer values we can load an int constant and convert, this
        // is shorter but slower than loading the floating constant directly
        isunsigned = val >= 0;
        if ( val >= INT16_MIN && val <= UINT16_MAX &&
            (c_speed_optimisation & OPT_DOUBLE_CONST) == 0 && fmod(val,1) == 0.0 ) {
            vconst(val);
            zconvert_to_decimal(KIND_INT,to, isunsigned);
        } else if ( val >= INT32_MIN && val <= UINT32_MAX &&
            (c_speed_optimisation & OPT_DOUBLE_CONST) == 0 && fmod(val,1) == 0.0) {
            vlongconst(val);
            zconvert_to_decimal(KIND_LONG,to, isunsigned);
        } else {
            lval.val_type = to;
            lval.const_val = val;
            load_double_into_fa(&lval);
        }
    }
}

// Convert the value that's on the stack to a double and restore stack to appropriate state
// We have a float in the primary register
void zconvert_stacked_to_decimal(Kind stacked_kind, Kind float_kind, unsigned char isunsigned, int operator_is_commutative)
{
    if ( float_kind == KIND_FLOAT16 || float_kind == KIND_ACCUM16) {
        if ( stacked_kind == KIND_LONG ) {
            pop("de");      // LSW
            ex_sp_hl();  // hl = MSW, stack = float
            swap();
            zconvert_to_decimal(stacked_kind, float_kind, isunsigned);
            if (!operator_is_commutative) ex_sp_hl();
        } else if ( stacked_kind == KIND_LONGLONG) {
            /* Pop the longlong into the accumulator */
            ol("exx");
            callrts("l_i64_pop");  // Preserves
            ol("exx");
            Zsp += 8;
            /* Push the float */
            push("hl");
            /* And convert */
            zconvert_to_decimal(stacked_kind, float_kind, isunsigned);
            if (!operator_is_commutative)  ex_sp_hl();
        } else {
            // 2 bytes on stack
            ex_sp_hl();
            zconvert_to_decimal(stacked_kind, float_kind, isunsigned);
            if (!operator_is_commutative)  ex_sp_hl();
        }
    } else if ( stacked_kind == KIND_LONGLONG ) {
        /* Pop the longlong into the accumulator
         * If we're using 4 byte longs, then they are held in dehl, so we need to preserve the register
         * If bigger, then they are held in FA or in alt registers, so we can trash the main set
         */
        if ( c_fp_size < 6 ) ol("exx");
        callrts("l_i64_pop");  // Preserves
        if ( c_fp_size < 6 ) ol("exx");
        Zsp += 8;
        /* Push the float */
        gen_push_float(float_kind);
        /* And convert the long */
        zconvert_to_decimal(stacked_kind, float_kind, isunsigned);
        if (!operator_is_commutative) gen_swap_float(float_kind);
    } else {
        dpush_under(stacked_kind);
        pop("hl");
        if (stacked_kind == KIND_LONG)
            zpop();
        zconvert_to_decimal(stacked_kind, float_kind, isunsigned);
        if (!operator_is_commutative) gen_swap_float(float_kind);
    }
}


void zconvert_to_decimal(Kind from, Kind to, unsigned char isunsigned)
{
   if ( from == to ) {
       return;
   } else if ( from == KIND_LONGLONG ) {
       if ( isunsigned ) dcallrts("ullong2f",to);
       else dcallrts("sllong2f",to);
       return;
   } else if ( from == KIND_LONG || from == KIND_CPTR ) {
       if ( isunsigned ) dcallrts("ulong2f",to);
       else dcallrts("slong2f",to);
       return;
   } else if ( from == KIND_CHAR ) {
       if ( isunsigned ) dcallrts("uchar2f",to);
       else dcallrts("schar2f",to);
       return;
   } else if ( from == KIND_CARRY ) {
       gen_conv_carry2int();
       isunsigned = 1;
   } else if ( from == KIND_FLOAT16 ) {
       dcallrts("f16tof",to);
       return;
   } else if ( from == KIND_DOUBLE ) {
       switch ( to ) {
       case KIND_ACCUM16:
           if (isunsigned) dcallrts("ftofix16u", from);
           else dcallrts("ftofix16s", from);
           break;
       case KIND_ACCUM32:
           if (isunsigned) dcallrts("ftofix32u", from);
           else dcallrts("ftofix32s", from);
           break;
       default:
           dcallrts("ftof16", from);
           break;
       }
       return;
   } else if ( from == KIND_ACCUM16) {
        dcallrts("fix16tof", to);
       return;
   } else if ( from == KIND_ACCUM32) {
        // TODO: Fix16 to f16
        dcallrts("fix32tof", to);
       return;
   }
   if ( isunsigned ) dcallrts("uint2f",to);
   else dcallrts("sint2f",to);
}

void zconvert_to_llong(Kind from, unsigned char fromunsigned) {
    /* A far pointer occupies DEHL. Widening HL alone drops the high byte. */
    if (fromunsigned == NO) {
        if (from == KIND_LONG || from == KIND_CPTR) callrts("l_i64_slong2i64");
        else callrts("l_i64_sint2i64");
    } else {
        if (from == KIND_LONG || from == KIND_CPTR) callrts("l_i64_ulong2i64");
        else callrts("l_i64_uint2i64");
    }
}

void zwiden_stack_to_llong(LVALUE *lval)
{
    // The RHS is in __i64_acc; the LHS is on the stack with its low word on
    // top. Push the extension words first so that the value stays little
    // endian (low word at the lowest address), as l_i64_push expects.
    int islong = ( lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR );
    pop("de");
    if ( islong ) {
        pop("bc");
    }
    if ( lval->ltype->isunsigned ) {
        vconst(0);
    } else {
        ol(islong ? "ld\ta,b" : "ld\ta,d");
        ol("rlca");
        ol("sbc\ta");
        ol("ld\tl,a");
        ol("ld\th,a");
    }
    push("hl");
    push("hl");
    if ( islong ) {
        push("bc");
    } else {
        push("hl");
    }
    push("de");
}

void zconvert_to_long(Kind from, unsigned char fromunsigned) {
    if ( from == KIND_LONGLONG ) {
        if (fromunsigned) {
            callrts("l_i64_u64_toi32");
        } else {
            callrts("l_i64_s64_toi32");
        }
        return;
    }
    if (fromunsigned) {
        gen_conv_uint2long();
    } else {
        gen_conv_sint2long();
    }
}

void zwiden_stack_to_long(LVALUE *lval)
{
    if ( IS_GBZ80() ) {
        /* Park DEHL, widen the stacked int, restore DEHL.
         * `ex (sp),hl` would be call __z80asm__ex_sp_hl (148c each). */
        push("de");
        push("hl");
        ol("ld\thl,sp+4");
        ol("ld\ta,(hl+)");
        ol("ld\th,(hl)");
        ol("ld\tl,a");
        if ( lval->ltype->isunsigned ) {
            ol("ld\tde,0");
        } else {
            ol("ld\ta,h");
            ol("rlca");
            ol("sbc\ta");
            ol("ld\te,a");
            ol("ld\td,a");
        }
        ol("ld\tb,h");
        ol("ld\tc,l");
        ol("ld\thl,sp+4");
        ol("ld\ta,e");
        ol("ld\t(hl+),a");
        ol("ld\ta,d");
        ol("ld\t(hl),a");
        pop("hl");
        pop("de");
        push("bc");
    } else if ( IS_808x() ) {
        // We have a value in dehl that we must preserve
        ol("ld\tb,h");
        ol("ld\tc,l");
        ol("ld\thl,0");
        ol("ex\t(sp),hl");
        if ( lval->ltype->isunsigned == 0 ) {
            int label = getlabel();
            ol("ld\ta,h");
            ol("rlca");
            opjumpr("nc,",label);
            ol("ex\t(sp),hl");
            ol("dec\thl");
            ol("ex\t(sp),hl");
            postlabel(label);
        }
        push("hl");
        ol("ld\th,b");
        ol("ld\tl,c");
    } else {
        ol("exx"); /* Preserve other operator */
        pop("hl");
        force(KIND_LONG, lval->val_type, lval->ltype->isunsigned, lval->ltype->isunsigned, 0, 0);
        lpush(); /* Put the new expansion on stk*/
        ol("exx"); /* Get it back again */
    }
}

/* H nonzero is outside 0..255, including a sign-extended negative.
   The following char chain compares L only. */
void gen_switch_byte_guard(int label)
{
    ol("ld\ta,h");
    ol("or\ta");
    opjump("nz,", label, 0);
}

void gen_switch_preamble(Kind kind)
{
    if ( kind == KIND_CHAR ) {
        ol("ld\ta,l");
    } else if (kind == KIND_LONGLONG) {
        callrts("l_i64_case");
    } else if (kind == KIND_LONG || kind == KIND_CPTR) {
        callrts("l_long_case");
    } else {
        callrts("l_case");
    }
}

void gen_switch_case(Kind kind, int64_t value, int label)
{
    if ( kind == KIND_CHAR ) {
        if ( value == 0 ) {
            ol("and\ta");
        } else {
            ot("cp\t+(");
            outdec(value);
            outstr("% 256)\n");
        }
        opjump("z,", label, 0);
    } else {
        defword();
        printlabel(label); /* case label */
        nl();
        if ( kind == KIND_LONGLONG ) {
            uint64_t l;
            l = value & 0xffffffff;
            outfmt("\tdefb\t$%02x,$%02x,$%02x,$%02x\n", (l % 65536 ) % 256, (l % 65536 ) / 256, (l / 65536) % 256, (l / 65536) / 256 );
            l = (value >> 32) & 0xffffffff;
            outfmt("\tdefb\t$%02x,$%02x,$%02x,$%02x\n", (l % 65536 ) % 256, (l % 65536 ) / 256, (l / 65536) % 256, (l / 65536) / 256 );
        } else {
            if ( kind == KIND_LONG || kind == KIND_CPTR) {
                deflong();
            } else {
                defword();
            }
            outdec(value); /* case value */
            nl();
        }
    }
}

void gen_switch_postamble(Kind kind)
{
    // Table terminator

    if ( kind != KIND_CHAR ) {
        defword();
        outdec(0);
        nl();
    }
}

/*
 * Local Variables:
 *  indent-tabs-mode:nil
 *  require-final-newline:t
 *  c-basic-offset: 4
 *  eval: (c-set-offset 'case-label 0)
 *  eval: (c-set-offset 'substatement-open 0)
 *  eval: (c-set-offset 'access-label 0)
 *  eval: (c-set-offset 'class-open 4)
 *  eval: (c-set-offset 'class-close 4)
 * End:
 */
