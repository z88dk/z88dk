/* The long form of i64clrlsb.c: x & (x - 1) is l_long_clrlsb. Every result is checked against
   the same expression through volatile copies, which is not matched. longclrlsb_asm.ok checks the
   text. */
#include "test.h"

#define NI __attribute__((noinline))

typedef unsigned long u64;
typedef long s64;

static u64 g;
static volatile u64 v1, v2;

NI static u64 ref(u64 x) { v1 = x; v2 = x - 1; return v1 & v2; }
NI static u64 right(u64 x) { return x & (x - 1); }
NI static u64 left(u64 x) { return (x - 1ul) & x; }
NI static u64 addm1(u64 x) { return x & (x + -1); }
NI static void deref(u64 *p) { *p &= *p - 1; }
NI static u64 glob(void) { g = g & (g - 1); return g; }
NI static int ispow2(u64 x) { return x && !(x & (x - 1)); }
NI static unsigned int popcount(u64 u) { unsigned int n = 0; while (u) { u &= u - 1; n++; } return n; }
NI static s64 sclr(s64 x) { return x & (x - 1); }
NI static u64 other(u64 x, u64 y) { return x & (y - 1); }
NI static u64 by2(u64 x) { return x & (x - 2); }
NI static u64 widened(unsigned int x) { return (u64)x & ((u64)x - 1); }

static const u64 vals[] = {
    0, 1, 2, 3, 0x80, 0x100, 0xff00, 0x10000, 0x1000000, 0x80000000UL, 0x80000001UL,
    0xffffffffUL, 0x12345678UL, 0x00ff0000UL
};

static void test_longclrlsb(void)
{
    unsigned char i;

    for (i = 0; i < sizeof vals / sizeof vals[0]; i++) {
        u64 x = vals[i], want = ref(x), t = x;

        Assert(right(x) == want, "x & (x - 1)");
        Assert(left(x) == want, "(x - 1) & x");
        Assert(addm1(x) == want, "x & (x + -1)");
        deref(&t);
        Assert(t == want, "*p &= *p - 1");
        g = x;
        Assert(glob() == want && g == want, "global");
        Assert((u64)sclr((s64)x) == want, "signed");
    }
    Assert(ispow2(0x00010000UL) && !ispow2(0x00010001UL) && !ispow2(0), "ispow2");
    Assert(popcount(0xfffffffeUL) == 31 && popcount(0x81818181UL) == 8, "popcount");
    Assert(other(0xffUL, 0x10UL) == 0x0fUL, "x & (y - 1) is not matched");
    Assert(by2(0xffUL) == 0xfdUL, "x & (x - 2) is not matched");
    Assert(widened(0x8000u) == 0 && widened(6u) == 4, "widened operand");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Long clear lowest set bit");
    suite_add_test(test_longclrlsb);
    return suite_run();
}
