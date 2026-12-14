/* A struct pointer dereferenced around a plain (smallc-ABI) function-pointer
   call: the pointer can ride the spare index register (IY in fp mode, IX in
   sp mode) because a smallc indirect call dispatches through HL/l_jphl and
   does not touch the index register. The fastcall/sc1 dispatch still uses
   idx2 and must keep blocking the home (see fnptr_fastcall.c).
   The asm check pins the sp-mode z80 build: it must home `s` in IX. */
#include "test.h"

struct dec {
    unsigned char (*input)(void);
    unsigned char buffer;
    unsigned char bit;
    unsigned char lo;
    unsigned char hi;
    unsigned char limit;
    unsigned char current;
    unsigned char root;
};

static unsigned char seed;
static unsigned char src_next(void)
{
    seed = (unsigned char)(seed * 13u + 7u);
    return seed;
}

#define NI __attribute__((noinline))

NI static unsigned char step_indirect(struct dec *s)
{
    unsigned char ret;
    s->buffer >>= 1;
    if (s->bit == 8) {
        s->buffer = s->input();
        s->bit = 0;
    }
    s->bit++;
    if (!(s->buffer & 1u)) {
        if (s->current >= s->lo && s->current < s->hi) {
            ret = (unsigned char)(s->current ^ 0x5Au);
            s->current = s->root;
        } else {
            s->current = (unsigned char)(s->current + 3u);
            ret = (unsigned char)(s->bit + 1u);
        }
    } else {
        if (s->current >= s->limit) {
            ret = (unsigned char)(s->current + s->root);
            s->current = s->root;
        } else {
            s->current = (unsigned char)(s->current + 5u);
            ret = (unsigned char)(s->lo ^ s->hi);
        }
    }
    return ret;
}

NI static unsigned char step_direct(struct dec *s)
{
    unsigned char ret;
    s->buffer >>= 1;
    if (s->bit == 8) {
        s->buffer = src_next();
        s->bit = 0;
    }
    s->bit++;
    if (!(s->buffer & 1u)) {
        if (s->current >= s->lo && s->current < s->hi) {
            ret = (unsigned char)(s->current ^ 0x5Au);
            s->current = s->root;
        } else {
            s->current = (unsigned char)(s->current + 3u);
            ret = (unsigned char)(s->bit + 1u);
        }
    } else {
        if (s->current >= s->limit) {
            ret = (unsigned char)(s->current + s->root);
            s->current = s->root;
        } else {
            s->current = (unsigned char)(s->current + 5u);
            ret = (unsigned char)(s->lo ^ s->hi);
        }
    }
    return ret;
}

static void check(void)
{
    struct dec a, b;
    unsigned int i;
    a.input = src_next;
    a.buffer = 0xC3; a.bit = 3; a.lo = 4; a.hi = 40; a.limit = 31; a.current = 9; a.root = 11;
    b = a;
    for (i = 0; i < 64; i++) {
        unsigned char ra, rb;
        seed = (unsigned char)(0x40u + i);
        ra = step_indirect(&a);
        seed = (unsigned char)(0x40u + i);
        rb = step_direct(&b);
        assertEqual(ra, rb);
        assertEqual(a.buffer, b.buffer);
        assertEqual(a.bit, b.bit);
        assertEqual(a.current, b.current);
    }
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("index-home across a smallc function-pointer call");
    suite_add_test(check);
    return suite_run();
}
