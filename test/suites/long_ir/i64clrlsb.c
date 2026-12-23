/* A long long x & (x - 1) clears the lowest set bit: l_i64_clrlsb, in either operand order and as
   x &= x - 1. Every result is checked against the same expression through volatile copies, which is
   not matched. i64clrlsb_asm.ok checks the text. */
#include "test.h"

#define NI __attribute__((noinline))

typedef unsigned long long u64;
typedef long long s64;

static u64 g;
static volatile u64 v1, v2;

NI static u64 ref(u64 x) { v1 = x; v2 = x - 1; return v1 & v2; }
NI static u64 right(u64 x) { return x & (x - 1); }
NI static u64 left(u64 x) { return (x - 1ull) & x; }
NI static u64 addm1(u64 x) { return x & (x + -1); }
NI static void deref(u64 *p) { *p &= *p - 1; }
NI static u64 glob(void) { g = g & (g - 1); return g; }
NI static int ispow2(u64 x) { return x && !(x & (x - 1)); }
NI static unsigned int popcount(u64 u) { unsigned int n = 0; while (u) { u &= u - 1; n++; } return n; }
NI static s64 sclr(s64 x) { return x & (x - 1); }
NI static u64 other(u64 x, u64 y) { return x & (y - 1); }
NI static u64 by2(u64 x) { return x & (x - 2); }
NI static u64 widened(unsigned long x) { return (u64)x & ((u64)x - 1); }

static const u64 vals[] = {
    0, 1, 2, 3, 0x80, 0x100, 0xff00, 0x10000, 0x100000000ULL, 0x0001000000000000ULL,
    0x8000000000000000ULL, 0x8000000000000001ULL, 0xffffffffffffffffULL, 0x123456789abcdef0ULL
};

static void test_i64clrlsb(void)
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
    Assert(ispow2(0x0000010000000000ULL) && !ispow2(0x0000010000000001ULL) && !ispow2(0), "ispow2");
    Assert(popcount(0xfffffffffffffffeULL) == 63 && popcount(0x8181818181818181ULL) == 16, "popcount");
    Assert(other(0xffULL, 0x10ULL) == 0x0fULL, "x & (y - 1) is not matched");
    Assert(by2(0xffULL) == 0xfdULL, "x & (x - 2) is not matched");
    Assert(widened(0x80000000UL) == 0 && widened(6UL) == 4, "widened operand");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Long long clear lowest set bit");
    suite_add_test(test_i64clrlsb);
    return suite_run();
}
