/*
 *      Small C+ Compiler
 *
 *      Various compiler file i/o routines
 *
 *      $Id: io.c,v 1.9 2013-05-10 07:19:37 stefano Exp $
 */

#include "ccdefs.h"
#include "tokeniser.h"
#include <stdarg.h>

/*
 * get integer of length len bytes from address addr
 */
int getint(unsigned char *addr, int len)
{
    int i;

    i = *(addr + --len); /* high order byte sign extended */
    while (len--)
        i = (i << 8) | (*(addr + len) & 255);
    return i;
}

/*
 * put integer of length len bytes into address addr
 * (low byte first)
 */
void putint(int i, unsigned char *addr, int len)
{
    while (len--) {
        *addr++ = i;
        i >>= 8;
    }
}

/*
 * Copy the next identifier into sname. The symbol field holds NAMESIZE
 * bytes including the NUL. A longer token is refused whole: a prefix
 * would make two different names one symbol.
 */
int symname(char* sname)
{
    blanks();
    int pos = tk_current_line_start(current_tokeniser) + lptr;
    tk_align_to_buf_pos(current_tokeniser, pos);
    Token *tok = tk_peek(current_tokeniser, 0);
    if (!tok || (tok->kind != TK_IDENT && tok->kind != TK_KEYWORD)
            || !tok->text)
        return (*sname = 0);

    const char *src = tok->text;
    if (strlen(src) >= (size_t)NAMESIZE) {
        errorfmt("a symbol name is too long", 1);
        return 0;
    }
    int k = 0;
    while (src[k]) {
        sname[k] = src[k];
        k++;
    }
    sname[k] = 0;
    int span = tok->source_end - tok->source_start;
    lptr += span;
    tk_consume(current_tokeniser);
    return 1;
}

/* Return next avail internal label number */
int getlabel(void)
{
    return (++nxtlab);
}

/* Print a queue label/reference */

void queuelabel(int label)
{
    outstr("i_");
    outdec(label);
}

/* print label with colon and newline */
void postlabel(int label)
{
    prefix();
    printlabel(label);
    col();
    nl();
}

/* Test if given character is alpha */
int alpha(char c)
{
    return isalpha((unsigned char)c) || c == '_' || (unsigned char)c >= 0x80;
}

/* Test if given character is numeric */
int numeric(char c)
{
    return isdigit((unsigned char)c);
}

/* Test if given character is alphanumeric */
int an(char c)
{
    return alpha(c) || numeric(c);
}

/* Print a carriage return and a string only to console */
void pl(char* str)
{
    putchar('\n');
    while (*str)
        putchar(*str++);
}

void fabort(void)
{
    closeout();
    errorfmt("Output file error", 1);
}

/* direct output to console */
void toconsole(void)
{
    saveout = output;
    output = 0;
}

/* direct output back to file */
void tofile(void)
{
    if (saveout)
        output = saveout;
    saveout = 0;
}

/* Output capture: while a capture is open, outbyte() appends to its buffer
   instead of the asm file. Initialisers use this to emit elements in
   offset order when a designated initialiser names them out of order. */
struct OutCapture {
    char       *buf;
    size_t      len, cap;
    OutCapture *prev;
};
static OutCapture *capture_top;

OutCapture *outcapture_start(void)
{
    OutCapture *c = calloc(1, sizeof(*c));
    c->prev = capture_top;
    capture_top = c;
    return c;
}

size_t outcapture_len(OutCapture *c)
{
    return c->len;
}

/* Close the capture; returns the text (NUL terminated, caller frees) */
char *outcapture_finish(OutCapture *c, size_t *len)
{
    char *s;
    capture_top = c->prev;
    if (c->buf == NULL) c->buf = calloc(1, 1);
    c->buf[c->len] = 0;
    s = c->buf;
    if (len) *len = c->len;
    free(c);
    return s;
}

/* Write bytes to the current sink (an enclosing capture, or the asm file) */
void outbytes(const char *s, size_t len)
{
    while (len--)
        outbyte(*s++);
}

int outbyte(char c)
{
    if (c && capture_top != NULL) {
        OutCapture *cap = capture_top;
        if (cap->len + 2 > cap->cap) {
            cap->cap = cap->cap ? cap->cap * 2 : 256;
            cap->buf = realloc(cap->buf, cap->cap);
        }
        cap->buf[cap->len++] = c;
        return c;
    }
    if (c) {
        if (output != NULL) {
            if ((putc(c, output)) == EOF)
                fabort();
        } else
            putchar(c);
    }
    return c;
}

void outstr(const char *ptr)
{
    const char *loc;
    {
        loc = ptr;
        while (   (loc = strstr(loc,"ld\thl,i_")) != NULL ) {
            int lab;
            loc += strlen("ld\thl,i_");
            lab = atoi(loc);
            indicate_constant_written(lab);
        }
    }
    while (outbyte(*ptr++))
        ;
}

void outfmt(const char* fmt, ...)
{
    char buf[32768];
    va_list ap;

    va_start(ap, fmt);

    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    outstr(buf);
}

void nl(void)
{
    outbyte('\n');
}

void tab(void)
{
    outbyte('\t');
}

void bell(void)
{
    outbyte(7);
}

void ol(char* ptr)
{
    ot(ptr);
    nl();
}

void ot(char* ptr)
{
    tab();
    outstr(ptr);
}

void blanks(void)
{
    while (1) {
        while (ch() == 0) {
            preprocess();
            if (c_eof)
                break;
        }
        if (ch() == ' ')
            gch();
        else if (ch() == 9)
            gch();
        else
            return;
    }
}

/* Signed negation of LONG_MIN is undefined, and the digit loop then
   prints "-0". The magnitude is an unsigned long. */
void outdec(long number)
{
    unsigned long magnitude;

    if (number < 0) {
        outbyte('-');
        magnitude = 0UL - (unsigned long)number;
    } else {
        magnitude = (unsigned long)number;
    }
    outd2(magnitude);
}

void outd2(unsigned long n)
{
    if (n > 9) {
        outd2(n / 10);
        n %= 10;
    }
    outbyte('0' + (int)n);
}

/* convert lower case to upper */

