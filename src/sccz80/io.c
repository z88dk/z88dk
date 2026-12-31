/*
 *      Small C+ Compiler
 *
 *      Various compiler file i/o routines
 *
 *      $Id: io.c,v 1.9 2013-05-10 07:19:37 stefano Exp $
 */

#include "ccdefs.h"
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
 * Test if next input string is legal symbol name
 * if it is, truncate it and copy it to sname
 */
int symname(char* sname)
{
    int k;

    blanks();
    if (alpha(ch()) == 0)
        return (*sname = 0);
    k = 0;
    while (an(ch())) {
        if (k >= (NAMESIZE - 1)) {
            host_fatal("Symbol name is too long", 1);
        }
        sname[k++] = gch();
    }
    sname[k] = 0;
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
    nl();
}

/* Test if given character is alpha */
int alpha(char c)
{
    return isalpha(c) || c == '_';
}

/* Test if given character is numeric */
int numeric(char c)
{
    return isdigit(c);
}

/* Test if given character is alphanumeric */
int an(char c)
{
    return alpha(c) || numeric(c);
}

/* buffering code */

t_buffer* currentbuffer = NULL;

t_buffer* startbuffer(size_t blocks)
{
    t_buffer* buf = MALLOC(sizeof(t_buffer));
    size_t  size = blocks * STAGESIZE;
    buf->size = size;
    buf->start = MALLOC(size);
    /* The last byte stays free so clearbuffer can plant a NUL. */
    buf->end = buf->start + size - 1;
    buf->next = buf->start;
    buf->before = currentbuffer; /* <-- DON'T USE NULL HERE TO SUPPRESS WARNING !!  */
    currentbuffer = buf;
    return buf;
}

int bufferlen(t_buffer *buf) {
    return (int)(buf->next - buf->start);
}

void suspendbuffer(void)
{
    if (currentbuffer)
        currentbuffer = (t_buffer*)currentbuffer->before;
}

void clearbuffer(t_buffer* buf)
{
    if (!buf || !buf->start)
        return;
    if (currentbuffer == buf)
        currentbuffer = (t_buffer*)currentbuffer->before;
    *buf->next = '\0';
    outstr(buf->start);
    FREENULL(buf->start);
    buf->start = buf->next = 0;
    FREENULL(buf);
}

void discardbuffer(t_buffer* buf)
{
    if (!buf || !buf->start)
        return;
    if (currentbuffer == buf)
        currentbuffer = (t_buffer*)currentbuffer->before;
    *buf->next = '\0';
    FREENULL(buf->start);
    buf->start = buf->next = 0;
    FREENULL(buf);
}

int outbuffer(char c)
{
    if (currentbuffer->next == currentbuffer->end) {
        size_t size = currentbuffer->size * 2;
        size_t used = (size_t)(currentbuffer->next - currentbuffer->start);
        char* tmp = (char*)MALLOC(size);

        memcpy(tmp, currentbuffer->start, used);
        FREENULL(currentbuffer->start);
        currentbuffer->start = tmp;
        currentbuffer->next = tmp + used;
        currentbuffer->end = tmp + size - 1;
        currentbuffer->size = size;
    }
    return *(currentbuffer->next++) = c;
}

/* initialise staging buffer */

void setstage(char** before, char** start)
{
    if ((*before = stagenext) == 0)
        stagenext = stage;
    *start = stagenext;
}

/* The staged code that makes the value of a bit-field assignment, for a statement that does
   not use it. field_value_end is NULL if there is none. The code starts with the last line
   of the store, which copt must not fold with the lines before it: the value is read from
   the registers. field_store is that line as it is if there is no such use. */
static char *field_value_start, *field_value_end;
static const char *field_store;

void start_field_value(const char *store)
{
    field_value_start = stagenext;
    field_store = store;
    if (store) {
        tab();
        outstr(store);
        outstr("\t;value");
        nl();
    }
}

void end_field_value(void)
{
    field_value_end = stagenext;
}

/* Is the value of a bit-field assignment the last thing staged? */
int at_field_value_end(void)
{
    return stagenext && stagenext == field_value_end;
}

void drop_field_value(void)
{
    if (at_field_value_end()) {
        stagenext = field_value_start;
        if (field_store) {
            tab();
            outstr(field_store);
            nl();
        }
    }
    field_value_end = NULL;
}

/* flush or clear staging buffer */

void clearstage_info(const char *file, int line, char* before, char* start)
{
    *stagenext = 0;
    if (before == NULL || before < field_value_end)
        field_value_end = NULL;
    if ((stagenext = before)) {
        return;
    }
    if (start) {
        if (output != NULL) {
            outstr(start);
        } else {
            puts(start);
        }
    }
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

/* Nonzero while a volatile load is being emitted: copt must not fold
   the load away. A trailing comment makes the line fail its rules. */
int volatile_output;
static int volatile_line_started;

static int outbyte_raw(char c)
{
    if (c) {
        if (output != NULL) {
            if (stagenext) {
                return (outstage(c));
            } else {
                if (currentbuffer) {
                    return outbuffer(c);
                } else if ((putc(c, output)) == EOF)
                    fabort();
            }
        } else
            putchar(c);
    }
    return c;
}

int outbyte(char c)
{
    if (c) {
        if (c == '\n' && volatile_output && volatile_line_started)
            outstr("\t;volatile");
        if (c == '\n')
            volatile_line_started = 0;
        else if (c != ' ' && c != '\t' && c != '\r')
            volatile_line_started = 1;
    }
    return outbyte_raw(c);
}

/* output character to staging buffer */

int outstage(char c)
{
    if (stagenext == stagelast) {
        errorfmt("Staging buffer overflow", 1);
        return 0;
    }
    *stagenext++ = c;
    return c;
}

void outstr(const char *ptr)
{
    const char *loc;
    if ( stagenext == NULL && currentbuffer == NULL) {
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
            if (eof)
                break;
        }
        if (ch() == ' ')
            gch();
        else if (ch() == 9)
            gch();
        else {
            /* zcc strips comments. A direct run must say so, not parse '/' . */
            if (cmode && ch() == '/' && (nch() == '*' || nch() == '/'))
                errorfmt("Comments require the external preprocessor", 1);
            return;
        }
    }
}

/* A host long is 32 bits on Win64. Signed negation of that minimum
   is undefined, and the digit loop then prints "-0". */
void outdec(int64_t number)
{
    uint64_t magnitude;

    if (number < 0) {
        outbyte('-');
        magnitude = (uint64_t)0 - (uint64_t)number;
    } else {
        magnitude = (uint64_t)number;
    }
    outd2(magnitude);
}

void outd2(uint64_t n)
{
    if (n > 9) {
        outd2(n / 10);
        n %= 10;
    }
    outbyte('0' + (int)n);
}
