/* [mult-unsigned] A 16-bit product has the same low 16 bits whatever the signs of its
   operands, so every int multiply calls l_mult_u (the Z80 l_mult is a signed wrapper of
   absolute values and a negate around that routine). Signed, unsigned and mixed products
   and the *= form are checked against the same product on volatile 32-bit values. */
#include "test.h"

#define NI __attribute__((noinline))

static volatile long va, vb;
static unsigned fails;

static void chk(unsigned got, unsigned want, unsigned n)
{
    if (got != want) fails |= 1u << n;
}

NI static int smul(int a, int b) { return a * b; }
NI static unsigned umul(unsigned a, unsigned b) { return a * b; }
NI static int mixed(int a, unsigned b) { return (int)(a * b); }
NI static int times_eq(int a, int b) { a *= b; return a; }

static void test_multu(void)
{
    static const int v[] = { 0, 1, -1, 2, -2, 15, 127, -128, 255, 256, 12345, -12345, 32767, -32768, 181, -182 };
    unsigned i, j;

    fails = 0;
    for (i = 0; i < sizeof v / sizeof v[0]; i++)
        for (j = 0; j < sizeof v / sizeof v[0]; j++) {
            unsigned want;
            va = v[i]; vb = v[j];
            want = (unsigned)(va * vb);
            chk((unsigned)smul(v[i], v[j]), want, 0);
            chk(umul((unsigned)v[i], (unsigned)v[j]), want, 1);
            chk((unsigned)mixed(v[i], (unsigned)v[j]), want, 2);
            chk((unsigned)times_eq(v[i], v[j]), want, 3);
        }
    Assert(fails == 0, "16-bit products");
    Assert(smul(-3, 5) == -15, "negative product");
    Assert(umul(255, 255) == 65025u, "255 * 255");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("16-bit product, signed and unsigned");
    suite_add_test(test_multu);
    return suite_run();
}
