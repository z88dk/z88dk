/*
 *      Small C+ Compiler
 *
 *      Perform a function call
 *
 *      $Id: callfunc.c,v 1.20 2016-07-08 06:57:04 dom Exp $
 */

#include "ccdefs.h"

#ifdef WIN32
#include <process.h>
#endif

/*
 * Local functions
 */

static int SetWatch(char* sym, int* isscanf);
static int SetMiniFunc(unsigned char* arg, uint64_t* format_option_ptr, int isscanf);


/*
 *      Perform a function call
 *
 * called from heirb, this routine will either call
 *      the named function, or if the supplied ptr is
 *      zero, will call the contents of HL
 */

/* True when the compiler clears the sign bit of an argument of this kind
   itself: float16, the 32-bit IEEE and MBF formats and the 64-bit MBF format
   have a fixed sign bit position. Every other format calls the library. */
int fabs_inline_ok(Kind kind, int half)
{
    if (c_disable_builtins || opt_disabled("fabs-inline")) return 0;
    if (half) return kind == KIND_FLOAT16;
    if (kind != KIND_DOUBLE) return 0;
    if (c_fp_size == 8) return 1;
    return c_fp_size == 4 && (c_maths_mode == MATHS_IEEE || c_maths_mode == MATHS_MBFS);
}

/* Sign bit of the 32-bit float formats whose signbit is done in
   line: IEEE single bit 31, MBF single bit 23. 0 for every other format. */
int64_t fp32_sign_mask(void)
{
    if (c_fp_size != 4) return 0;
    if (c_maths_mode == MATHS_IEEE) return 0x80000000LL;
    if (c_maths_mode == MATHS_MBFS) return 0x00800000LL;
    return 0;
}

Node *callfunction(SYMBOL *ptr, Type *fnptr_type)
{
    int isscanf = 0;
    int vconst, argnumber;
    zdouble val;
    int watcharg = 0;       /* For watching printf etc */
    int minifunc = 0;       /* Call cut down version */
    int   function_pointer_call = ptr == NULL ? YES : NO;
    char   *funcname = "(unknown)";
    Type   *functype = ptr ? ptr->ctype: fnptr_type->ptr;
    array  *function_args = array_init(NULL);
    Node   *node;

    if ( functype->kind != KIND_FUNC ) {
        warningfmt("incompatible-pointer-types","Calling via non-function pointer");
        functype = default_function_with_type("(funcpointer)", functype);
    }

    int lit_before = 0;
    argnumber = 0;
    (void)minifunc; /* set by SetMiniFunc but its return value is unused
                       in AST-codegen mode; the side-effect on
                       printf_format_option / scanf_format_option is
                       what matters. */
    blanks(); /* already saw open paren */

    if (ptr && (strcmp(ptr->name, "asm") == 0 || strcmp(ptr->name,"__asm__") == 0) ) {
        /* We're calling asm("code") */
        return doasmfunc(NO);
    }

    if (ptr ) {
        funcname = ptr->name;
        watcharg = SetWatch(funcname, &isscanf);
    }
    /* Phase L3c-8g: tokeniser kind check — TK_RPAREN is its own
       distinct kind so the loop exits cleanly when the arg list
       is done. */
    while (tk_peek_kind_at_lptr() != TK_RPAREN) {
        Type *type;
        struct nodepair *pair;

        if (endst()) {
            break;
        }
        argnumber++;

        lit_before = litptr;
        pair = expression(&vconst, &val, &type);
        if (argnumber <= (int)array_len(functype->parameters)) {
            /* a bool parameter receives 0 or 1 */
            Type *ptype = array_get_byindex(functype->parameters, argnumber - 1);
            if (ptype && ptype->isbool && type && !type->isbool && pair->node)
                pair->node = ast_to_bool(pair->node);
            if (wide_string_mismatch(ptype, pair->node)) {
                UT_string *str;

                utstring_new(str);
                utstring_printf(str, "Converting type: ");
                type_describe(type, str);
                utstring_printf(str, " to ");
                type_describe(ptype, str);
                warningfmt("incompatible-pointer-types", "%s", utstring_body(str));
                utstring_free(str);
            }
        }
        array_add(function_args, pair->node);

        /* printf/scanf format-string watcher. SetWatch in the prologue
           sets `watcharg` to the format-string arg index for known
           variadic library calls; SetMiniFunc inspects the format
           string at `litq + val + 1` and ORs detected conversion
           specifiers into printf_format_option / scanf_format_option
           which main.c emits as `defc CRT_printf_format` etc. to
           drive the link-time printf/scanf variant selection. */
        /* Only a STRING-LITERAL format carries a compile-time-known format: its
           litq byte offset is the AST_STR_LIT node's `zval` (== val), so
           litq+val+1 is the format text. For a non-literal format (a `char *`
           variable) `val` is not a litq offset — the format is unknowable, so we
           skip it entirely and contribute nothing to the variant selection.
           (Scanning litq+val+1 on a non-literal would read uninitialised
           literal-queue memory and give nondeterministic codegen.) The conversions
           actually needed are almost always requested by the literal format
           strings elsewhere in the program, so the literals pick the right
           printf/scanf variant and the non-literal call rides it. */
        if (argnumber == watcharg
            && pair->node && pair->node->ast_type == AST_STR_LIT) {
            uint64_t format_option = 0;
            if (ptr)
                debug(DBG_ARG1, "Caughtarg!! %s", litq + (int)val + 1);
            minifunc = SetMiniFunc(litq + (int)val + 1, &format_option, isscanf);
            if (isscanf)
                scanf_format_option |= (uint32_t)format_option;
            else
                printf_format_option |= format_option;
        }

        if (cmatch(',') == 0)
            break;
    }
    needchar(')');
    reset_namespace();

    /* C23: () means (void), so an argument passed to a function still
       declared with () is a constraint violation. Only warned, as headers
       still forward-declare with () and the definition may follow. */
    if ( c_c23 && functype->funcattrs.oldstyle
         && array_len(functype->parameters) == 0 && argnumber > 0 ) {
        warningfmt("empty-parameter-list", "'%s' is declared with an empty parameter list (), which means (void) in C23, but is called with %d argument%s", ptr ? ptr->name : "(function pointer)", argnumber, argnumber == 1 ? "" : "s");
    }

    /* Arg-count validation (skipped for K&R-style oldstyle decls and
       relaxed for variadic prototypes). */
    if ( functype->funcattrs.oldstyle == 0
         && functype->funcattrs.hasva == 0
         && array_len(functype->parameters) < argnumber ) {
        errorfmt("Too many arguments to call to function '%s'", 1, functype->name);
    }
    if ( functype->funcattrs.oldstyle == 0
         && array_len(functype->parameters) > argnumber ) {
        if ( !(functype->funcattrs.hasva
               && argnumber == array_len(functype->parameters) - 1) )
            errorfmt("Too few arguments to call to function '%s'", 1, functype->name);
    }

    /* __builtin_expect(x, c) is x: the likelihood hint changes no code. */
    if (ptr && !function_pointer_call && argnumber == 2
        && strcmp(ptr->name, "__builtin_expect") == 0)
        return array_get_byindex(function_args, 0);

    /* __builtin_strlen_fastcall: the length of a string literal is a
       constant, and a literal that nothing else shares leaves the pool.
       Any other argument is a call to the library routine. */
    if (ptr && !function_pointer_call
        && strcmp(ptr->name, "__builtin_strlen_fastcall") == 0) {
        Node *a0 = argnumber ? array_get_byindex(function_args, 0) : NULL;
        if (argnumber == 1 && a0 && a0->ast_type == AST_STR_LIT && !c_disable_builtins
            && !opt_disabled("strlen-fold")) {
            int off = (int)a0->zval + 1;
            int len = (int)strnlen((const char *)litq + off, (size_t)(litptr - off));
            if (a0->zval == lit_before - 1 && litptr > lit_before)
                litptr = lit_before;
            return ast_literal_int(type_uint, (uint64_t)len);
        }
        SYMBOL *lib = findglb("strlen_fastcall");
        if (lib && lib->ctype && lib->ctype->kind == KIND_FUNC) {
            ptr = lib;
            functype = lib->ctype;
        }
    }

    /* __builtin_fabs / __builtin_fabsf16: the sign bit is cleared in line when
       the format allows it, otherwise the library routine is called. */
    if (ptr && !function_pointer_call
        && (strcmp(ptr->name, "__builtin_fabs") == 0
            || strcmp(ptr->name, "__builtin_fabsf16") == 0)) {
        int half = ptr->name[strlen(ptr->name) - 1] == '6';
        Node *a0 = argnumber == 1 ? array_get_byindex(function_args, 0) : NULL;
        if (!(a0 && a0->type && fabs_inline_ok(a0->type->kind, half))) {
            char fast[32];
            snprintf(fast, sizeof fast, "%s_fastcall", ptr->name + 10);
            SYMBOL *lib = findglb(fast);
            if (!lib) lib = findglb(ptr->name + 10);
            if (lib && lib->ctype && lib->ctype->kind == KIND_FUNC) {
                ptr = lib;
                functype = lib->ctype;
            }
        }
    }

    /* __builtin_signbit: done in line for the 32-bit IEEE and MBF formats; it
       has no library routine. */
    if (ptr && !function_pointer_call && strcmp(ptr->name, "__builtin_signbit") == 0) {
        Node *a0 = argnumber == 1 ? array_get_byindex(function_args, 0) : NULL;
        if (!(fp32_sign_mask() && a0
              && (!a0->type || a0->type->kind == KIND_DOUBLE || kind_is_integer(a0->type->kind))))
            errorfmt("signbit is not supported for this floating point format", 1);
    }

    node = ast_function_call(function_pointer_call ? AST_FUNCPTR_CALL : AST_FUNC_CALL, ptr, functype, function_args);

    /* Arg evaluation and the call itself are emitted by the walker
       (cg2_func_call). The args live on the AST_FUNC_CALL node and the
       walker reads them directly. */
    return node;
}

static int SetWatch(char* sym, int* type)
{
    *type = 0; // printf
    if (strcmp(sym, "printf") == 0)
        return 1;
    if (strcmp(sym, "printk") == 0)
        return 1;
    if (strcmp(sym, "fprintf") == 0)
        return 2;
    if (strcmp(sym, "sprintf") == 0)
        return 2;
    if (strcmp(sym, "vprintf") == 0)
        return 1;
    if (strcmp(sym, "vfprintf") == 0)
        return 2;
    if (strcmp(sym, "vsprintf") == 0)
        return 2;
    if (strcmp(sym, "snprintf") == 0)
        return 3;
    if (strcmp(sym, "vsnprintf") == 0)
        return 3;
    *type = 1; // scanf
    if (strcmp(sym, "scanf") == 0)
        return 1;
    if (strcmp(sym, "vscanf") == 0)
        return 1;
    if (strcmp(sym, "fscanf") == 0)
        return 2;
    if (strcmp(sym, "vfscanf") == 0)
        return 2;
    if (strcmp(sym, "sscanf") == 0)
        return 2;
    if (strcmp(sym, "vsscanf") == 0)
        return 2;
    return 0;
}

struct printf_format_s {
    char fmt;
    char complex;
    uint32_t val;
    uint32_t lval;
    uint32_t llval;     /* %ll<conv>: kept in the upper 32 bits of the mask */
} printf_formats[] = {
    { 'd', 1, 0x01, 0x1000, 0x01 },
    { 'u', 1, 0x02, 0x2000, 0x02 },
    { 'x', 2, 0x04, 0x4000, 0x04 },
    { 'X', 2, 0x08, 0x8000, 0x08 },
    { 'o', 2, 0x10, 0x10000, 0x10 },
    { 'n', 2, 0x20, 0x20000, 0 },
    { 'i', 2, 0x40, 0x40000, 0 },
    { 'p', 2, 0x80, 0x80000, 0 },
    { 'B', 2, 0x100, 0x100000, 0x100 },
    { 's', 1, 0x200, 0x0, 0 },
    { 'S', 3, 0x2000200, 0x00, 0 },
    { 'c', 1, 0x400, 0x0, 0 },
    { '[', 0, 0x200000, 0x0, 0 },
    { 'a', 0, 0x400000, 0x0, 0 },
    { 'A', 0, 0x800000, 0x0, 0 },
    { 'e', 3, 0x1000000, 0x1000000, 0 },
    { 'E', 3, 0x2000000, 0x2000000, 0 },
    { 'f', 3, 0x4000000, 0x4000000, 0 },
    { 'F', 3, 0x8000000, 0x8000000, 0 },
    { 'g', 3, 0x10000000, 0x10000000, 0 },
    { 'G', 3, 0x20000000, 0x20000000, 0 },
    { 0, 0, 0, 0, 0 }
};

static int SetMiniFunc(unsigned char* arg, uint64_t* format_option_ptr, int isscanf)
{
    char c;
    int complex, islong;
    uint64_t format_option = 0;
    struct printf_format_s* fmt;

    complex = 1; /* mini printf */
    while ((c = *arg++)) {
        if (c != '%')
            continue;

        if (*arg == '-' || *arg == '0' || *arg == '+' || *arg == ' ' || *arg == '*' || *arg == '.' || *arg == '#') {
            if (complex < 2)
                complex = 2; /* Switch to standard */
            format_option |= 0x40000000;
            while (!isalpha(*arg))
                arg++;
        } else if (isdigit(*arg)) {
            if (complex < 2)
                complex = 2; /* Switch to standard */
            format_option |= 0x40000000;
            while (isdigit(*arg) || *arg == '.') {
                arg++;
            }
        }

        islong = 0;
        if (*arg == 'l') {
            if (complex < 2)
                complex = 2;
            arg++;
            islong = 1;
            if (*arg == 'l') {
                arg++;
                islong = 2;     /* %ll: the 64-bit conversions */
            }
        } else if ( *arg == 'h' ) {
            arg++;
            if ( *arg == 'h' ) arg++;
        } else if ( *arg == 'z' ) {
            arg++; 
        }
        fmt = &printf_formats[0];
        while (fmt->fmt) {
            if (fmt->fmt == *arg) {
                if (complex < fmt->complex)
                    complex = fmt->complex;
                if (islong == 2) {
                    /* Printf keeps %ll in the high word (CRT_printf_format_2).
                       The scanf table is one 32-bit mask and selects the same
                       handler as the short conversion, so that low bit stays. */
                    format_option |= (uint64_t)fmt->llval << 32;
                    if (isscanf)
                        format_option |= fmt->val;
                } else
                    format_option |= islong ? fmt->lval : fmt->val;
                if ( *arg == '[') {
                    while (*arg && *arg != ']') arg++;
                }
                break;
            }
            fmt++;
        }
    }
    *format_option_ptr = format_option;
    return (complex);
}
