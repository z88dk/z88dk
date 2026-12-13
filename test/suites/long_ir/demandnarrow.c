/* [demand-narrow] A long local whose every read is `(unsigned short)tmp` (what a
   masked product leaves: `((tmp >> 2) & 15) * ((tmp >> 5) & 127)`) needs only the low 16 bits
   of its value, so `tmp = a * b` is a 16x16 multiply. Where tmp is also read at full width,
   or its address is taken, or an assignment's value is used, it must stay a 32-bit value.
   Results are checked against volatile 32-bit values, which stay wide. */
#include "test.h"

#define NI __attribute__((noinline))

typedef unsigned long u32;

static volatile long va, vb;
static unsigned fails;

static void chk(u32 got, u32 want, unsigned n)
{
    if (got != want) fails |= 1u << n;
}

/* CoreMark's matrix_mul_matrix_bitextract inner step */
NI static u32 narrowed(short a, short b)
{
    long tmp = (long)a * (long)b;
    return ((tmp >> 2) & 15) * ((tmp >> 5) & 127);
}

/* a later statement-level assignment is narrowed as well */
NI static u32 reassigned(short a, short b, short c)
{
    long tmp = (long)a * (long)b;
    u32 r = ((tmp >> 2) & 15) * ((tmp >> 5) & 127);
    tmp = (long)b * (long)c;
    return r + ((tmp >> 3) & 15) * ((tmp >> 6) & 63);
}

/* tmp is read at full width too: it must keep all 32 bits */
NI static u32 wide_read(short a, short b)
{
    long tmp = (long)a * (long)b;
    u32 r = ((tmp >> 2) & 15) * ((tmp >> 5) & 127);
    return r + (u32)tmp;
}

/* the assignment's value is used */
NI static u32 value_used(short a, short b)
{
    long tmp;
    long keep = (tmp = (long)a * (long)b);
    return (((tmp >> 2) & 15) * ((tmp >> 5) & 127)) + (u32)keep;
}

/* the address escapes: a callee may read all 32 bits */
static volatile long *esc;
NI static u32 escaped(short a, short b)
{
    long tmp = (long)a * (long)b;
    esc = &tmp;
    return (((tmp >> 2) & 15) * ((tmp >> 5) & 127)) + (u32)*esc;
}

static void test_demandnarrow(void)
{
    short a, b, c;
    long t;
    unsigned i;

    fails = 0;
    for (i = 0; i < 60; i++) {
        a = (short)(0x1B3Du * (i + 1) ^ 0x5A5Au);
        b = (short)(0x2F41u * (i + 3) + 0x1234u);
        c = (short)(0x6D29u * (i + 5));
        va = a; vb = b;
        t = va * vb;
        chk(narrowed(a, b), ((t >> 2) & 15) * ((t >> 5) & 127), 0);
        chk(reassigned(a, b, c),
            ((t >> 2) & 15) * ((t >> 5) & 127)
            + ((((long)vb * c) >> 3) & 15) * ((((long)vb * c) >> 6) & 63), 1);
        chk(wide_read(a, b), ((t >> 2) & 15) * ((t >> 5) & 127) + (u32)t, 2);
        chk(value_used(a, b), ((t >> 2) & 15) * ((t >> 5) & 127) + (u32)t, 3);
        chk(escaped(a, b), ((t >> 2) & 15) * ((t >> 5) & 127) + (u32)t, 4);
    }
    Assert(fails == 0, "narrowed locals");
    Assert(narrowed(-3, 5) == 12ul * 127ul, "negative factor");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Low-16-bit use of a long local");
    suite_add_test(test_demandnarrow);
    return suite_run();
}
