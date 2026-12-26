/*
 *      Small C Compiler
 *
 *      Errors and other such misfitting routines
 *
 *      $Id: error.c,v 1.4 2004-03-26 22:06:09 denniz Exp $
 */

#include "ccdefs.h"
#include <stdarg.h>


static int     c_warning_all = 0;
static int     c_warning_categories_num = 0;
static char  **c_warning_categories = NULL;

static char   *c_default_categories[] = { 
    "incompatible-function-types",
    "incompatible-pointer-types",
    "conversion",
    "void",
    "unreachable",
    "parser",
    "overlong-initialization",
    "incorrect-function-declspec",
    "invalid-value",
    "invalid-function-definition",
    "limited-range",
    "implicit-function-definition",
    "unsupported-feature",
    "division-by-zero"
};
static int     c_default_categories_num = sizeof(c_default_categories) / sizeof(c_default_categories[0]);

void parse_warning_option(const char *value) {
    if ( strcmp(value, "all") == 0 ) {
        c_warning_all = 1;
    } else {
        int i = c_warning_categories_num++;
        c_warning_categories = REALLOC(c_warning_categories, c_warning_categories_num * sizeof(c_warning_categories[0]));
        c_warning_categories[i] = STRDUP(value);
    }
} 

/*
 *      Now some code!
 */

int endst(void)
{
    blanks();
    return (ch() == ';' || ch() == 0);
}

void illname(char* sname)
{
    errorfmt("Illegal symbol name: %s", 1, sname);
    junk();
}

void multidef(const char *sname)
{
    errorfmt("Symbol %s is already defined", 1 ,sname);
}

void needtoken(char* str)
{
    if (match(str) == 0) {
        errorfmt("Missing token: %s", 0, str);
    }
}

void needchar(char c)
{
    if (cmatch(c) == 0) {
        errorfmt("Missing token, expecting %c got %c", 0, c, (line[lptr] >= 32 && line[lptr] < 127 ? line[lptr] : '?'));
    }
}

void needlval(void)
{
    errorfmt("Must be lvalue", 1 );
}

void debug(int num, char* str, ...)
{
    va_list ap;

    if (debuglevel != num && debuglevel != DBG_ALL)
        return;
    fprintf(stderr, "sccz80:%s L:%d Debug:#%d: ", Filename, lineno, num);
    va_start(ap, str);
    vfprintf(stderr, str, ap);
    va_end(ap);
    fprintf(stderr, "\n");
}

/* #line stores the name in quotes. An argv name is copied whole. */
static void diagnostic_filename(char *dest, size_t cap)
{
    const char *src = Filename;
    size_t n = strlen(src);

    if (n >= 2 && src[0] == '"' && src[n - 1] == '"') {
        src++;
        n -= 2;
    }
    if (n >= cap)
        n = cap - 1;
    memcpy(dest, src, n);
    dest[n] = '\0';
}

static void warningva(const char *category, const char *fmt, va_list ap)
{
    if ( c_old_diagnostic_fmt ) {
        fprintf(stderr, "sccz80:%s L:%d Warning:", Filename, lineno);
    } else {
        char filen[FILENAME_MAX+1];
        diagnostic_filename(filen, sizeof(filen));
        fprintf(stderr, "%s:%d:%d: warning: ", filen, lineno, lptr + 1);
    }
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, " [-W%s]\n", category);
}

/* The bytes match warningva / errorva. -1: the line does not fit,
   so the caller prints it immediately. */
static int format_diagnostic(char *dst, size_t cap, int warning, int fatal,
                             const char *category, const char *fmt, va_list ap)
{
    char msg[768];
    char filen[FILENAME_MAX + 1];
    int mn;
    int n;

    mn = vsnprintf(msg, sizeof msg, fmt, ap);
    if (mn < 0 || mn >= (int)sizeof msg)
        return -1;
    if (warning) {
        if (c_old_diagnostic_fmt)
            n = snprintf(dst, cap, "sccz80:%s L:%d Warning:%s [-W%s]\n",
                         Filename, lineno, msg, category);
        else {
            diagnostic_filename(filen, sizeof filen);
            n = snprintf(dst, cap, "%s:%d:%d: warning: %s [-W%s]\n",
                         filen, lineno, lptr + 1, msg, category);
        }
    } else if (c_old_diagnostic_fmt) {
        n = snprintf(dst, cap, "sccz80:%s L:%d Error:%s\n",
                     Filename, lineno, msg);
    } else {
        diagnostic_filename(filen, sizeof filen);
        n = snprintf(dst, cap, "%s:%d:%d: %s: %s\n",
                     filen, lineno, lptr + 1,
                     fatal ? "fatal error" : "error", msg);
    }
    if (n < 0 || n >= (int)cap)
        return -1;
    return n;
}


void warningfmt(const char *category, const char *fmt, ...)
{
    int pass = 0;

    if ( spec_quiet ) return;
    if ( c_fold_hold ) return;
    if ( buffer_fps_num ) return;

    if ( c_warning_all ) {
        pass = 1;
    } else {
        int i;
        for ( i = 0; i < c_warning_categories_num; i++ ) {
            if ( strncmp(c_warning_categories[i],"no-",3) == 0 &&
                 strcmp(c_warning_categories[i]+3,category) == 0 ) {
                return;
            }
            if ( strcmp(c_warning_categories[i],category) == 0 ) {
                pass = 1;
            }
        }
        for ( i = 0; i < c_default_categories_num; i++ ) {
            if ( strcmp(c_default_categories[i],category) == 0 ) {
                pass = 1;
            }
        }
    }

    if ( pass ) {
        va_list ap;
        va_list aq;
        char buf[1024];
        int held = 0;

        va_start(ap, fmt);
        va_copy(aq, ap);
        if (format_diagnostic(buf, sizeof buf, 1, 0, category, fmt, aq) >= 0)
            held = sx_diag_hold(buf, lptr, 0);
        else
            held = sx_diag_overflow();
        va_end(aq);
        /* A same-line overflow replays the parse. End the list first. */
        if (held == 0) {
            warningva(category, fmt, ap);
            va_end(ap);
        } else {
            va_end(ap);
            sx_diag_check();
        }
    }
}



void errorva(int fatal, const char *fmt, va_list ap)
{
    char buf[1024];
    int held = 0;

    /* A rejected type look-ahead is parsed again as an expression.
       Counting here, without errcnt, is how the caller drops the type. */
    if ( spec_quiet ) {
        spec_errs++;
        return;
    }
    if ( c_fold_hold ) return;
    if ( buffer_fps_num ) return;

    /* A speculative parse stores the line and counts it when that
       line is printed. Fatal and interactive errors still print now:
       the compile may stop before the parse is accepted or declined. */
    if (!fatal && !c_errstop) {
        va_list aq;

        va_copy(aq, ap);
        if (format_diagnostic(buf, sizeof buf, 0, 0, NULL, fmt, aq) >= 0)
            held = sx_diag_hold(buf, lptr, 1);
        else
            held = sx_diag_overflow();
        va_end(aq);
    }
    /* Counted when the line is printed. A hit drops the repeated
       operand, and that error must not stay in errcnt. A same-line
       overflow has ended this list in the caller before the replay. */
    if (held)
        return;
    if (fatal || c_errstop)
        sx_diag_flush();
    if ( c_old_diagnostic_fmt ) {
        fprintf(stderr, "sccz80:%s L:%d Error:", Filename, lineno);
    } else {
        char filen[FILENAME_MAX+1];
        diagnostic_filename(filen, sizeof(filen));
        fprintf(stderr, "%s:%d:%d: %s: ", filen, lineno, lptr + 1, fatal ? "fatal error" : "error");
    }
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    ++errcnt;
    if ( fatal ) {
        ccabort();
    }
    if (c_errstop) {
        fprintf(stderr, "Continue (Y\\N) ?\n");
        if ((toupper(getchar()) == 'N'))
            ccabort();
    }
    if (errcnt >= MAXERRORS) {
        fprintf(stderr, "\nMaximum (%d) number of errors reached, aborting!\n", MAXERRORS);
        ccabort();
    }

}

void errorfmt(const char *fmt, int fatal, ...)
{
    va_list ap;

    va_start(ap, fatal);
    errorva(fatal, fmt, ap);
    va_end(ap);
    sx_diag_check();
}

