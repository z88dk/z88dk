/* [trunc-push] A near pointer only uses the low 16 bits of its index, so the compiler
   computes `p + (wide ring arithmetic)` in 16 bits. Every shape below is checked against
   the address built from the same index held in a volatile 32-bit value, which stays wide.
   Operands are chosen so the 32-bit sum, product or shift exceeds 16 bits, and the
   negative and sign-extended cases cut differently if the narrowing is wrong. */
#include "test.h"

#define NI __attribute__((noinline))

typedef unsigned long u32;
typedef struct { char a, b, c; } S3;           /* a 3-byte element: scale by a multiply */

static volatile u32 vu;
static volatile long vs;
static unsigned fails;

static void chk(unsigned got, unsigned want, unsigned n)
{
    if (got != want) fails |= 1u << n;
}

static char *const base = (char *)0x4000;

NI static void shapes(u32 i, u32 j, u32 N, long si, signed char sc, short ss)
{
    unsigned want;

    /* i*N + j, byte / int / long / struct pointer */
    vu = i * N + j;
    want = (unsigned)vu;
    chk((unsigned)(base + (i * N + j)), 0x4000u + want, 0);
    chk((unsigned)((int *)base + (i * N + j)), 0x4000u + (unsigned)(vu * 2), 1);
    chk((unsigned)((long *)base + (i * N + j)), 0x4000u + (unsigned)(vu * 4), 2);
    chk((unsigned)((S3 *)base + (i * N + j)), 0x4000u + (unsigned)(vu * 3), 3);

    /* integer on the left of the pointer, and subtraction */
    chk((unsigned)((i * N + j) + base), 0x4000u + want, 4);
    chk((unsigned)(base - (i * N - j)), 0x4000u - (unsigned)(i * N - j), 5);

    /* AND / OR / XOR, negation, complement, left shift of a wide value */
    vu = (i ^ j) & 0xFFFF0F0Ful;
    chk((unsigned)(base + ((i ^ j) & 0xFFFF0F0Ful)), 0x4000u + (unsigned)vu, 6);
    vu = (i | j) << 9;
    chk((unsigned)(base + ((i | j) << 9)), 0x4000u + (unsigned)vu, 7);
    vu = -(i * 3ul);
    chk((unsigned)(base + -(i * 3ul)), 0x4000u + (unsigned)vu, 8);
    vu = ~(i + j);
    chk((unsigned)(base + ~(i + j)), 0x4000u + (unsigned)vu, 9);

    /* signed 32-bit, signed char and short operands (sign extension) */
    vs = si * 5L + sc - ss;
    chk((unsigned)(base + (si * 5L + sc - ss)), 0x4000u + (unsigned)vs, 10);
    vs = (long)sc * 70000L + ss;
    chk((unsigned)(base + ((long)sc * 70000L + ss)), 0x4000u + (unsigned)vs, 11);

    /* an explicit cast to a 16-bit integer */
    vu = i * N + j * 77ul;
    chk((unsigned)(unsigned short)(i * N + j * 77ul), (unsigned)(vu & 0xFFFFu), 12);
    vs = si * 9L - 3L;
    chk((unsigned)(short)(si * 9L - 3L), (unsigned)(vs & 0xFFFFl), 13);
}

/* The asm check (truncpush_asm.ok) requires no 32-bit multiply here. */
NI char pick(const char *p, u32 i, u32 N, u32 j) { return p[i * N + j]; }

NI static unsigned compound(u32 i, u32 j, u32 N)
{
    static unsigned char buf[40];
    unsigned char *p = buf;
    unsigned k = 0;

    /* p[wide] op= v reuses the address expression; a side effect inside it runs once */
    p[(i * N + j) & 7ul] += 3;
    p[(i * N + j) & 7ul] += 4;
    p[8 + (u32)k++ * 3ul] = 9;
    p[8 + (u32)k++ * 3ul] = 7;
    return p[(i * N + j) & 7ul] + (p[8] << 4) + (p[11] << 8) + (k << 12);
}

static void test_truncpush(void)
{
    static const char tab[12] = "abcdefghijk";

    shapes(3, 5, 7, 11, 13, 17);
    Assert(fails == 0, "small operands");
    shapes(70001ul, 65537ul, 1301ul, -5, -3, -2);
    Assert(fails == 0, "operands past 16 bits, negative signed ones");
    shapes(0xFFFFFFFFul, 0x80000001ul, 0x10001ul, -2000000000L, -128, -32768);
    Assert(fails == 0, "extreme operands");
    shapes(0, 0, 0, 0, 0, 0);
    Assert(fails == 0, "zero operands");
    Assert(pick(tab, 2, 4, 2) == 'k' && pick(tab, 1, 5, 2) == 'h', "pick");
    Assert(compound(2, 1, 3) == (7 + (9 << 4) + (7 << 8) + (2 << 12)), "compound assignment, side effects");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Truncation pushed through index arithmetic");
    suite_add_test(test_truncpush);
    return suite_run();
}
