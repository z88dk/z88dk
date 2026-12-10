/* [signed-widen-mul] `(long)s16 * (long)s16` calls l_80cc_muls_32_16x16 (absolute values,
   l_mulu_32_16x16, sign fix) rather than the 32x32 chain. Checked against the same product
   on volatile 32-bit values over the sign and range extremes. */
#include "test.h"

#define NI __attribute__((noinline))

static volatile long va, vb;
static unsigned fails;

static void chk(long got, long want, unsigned n)
{
    if (got != want) fails |= 1u << n;
}

NI static long wide(short a, short b) { return (long)a * (long)b; }
NI static long acc(long s, short a, short b) { return s + (long)a * b; }
NI static long mixed(short a, signed char c) { return (long)a * (long)c; }

static void test_smulwide(void)
{
    static const short v[] = { 0, 1, -1, 2, -2, 255, -256, 12345, -12345, 32767, -32768, -32767, 181, -182 };
    unsigned i, j;

    fails = 0;
    for (i = 0; i < sizeof v / sizeof v[0]; i++)
        for (j = 0; j < sizeof v / sizeof v[0]; j++) {
            va = v[i]; vb = v[j];
            chk(wide(v[i], v[j]), va * vb, 0);
            chk(acc(1000000L, v[i], v[j]), 1000000L + va * vb, 1);
            chk(mixed(v[i], (signed char)v[j]), va * (long)(signed char)v[j], 2);
        }
    Assert(fails == 0, "signed widening products");
    Assert(wide(-32768, -32768) == 0x40000000L, "min * min");
    Assert(wide(-32768, 32767) == -1073709056L, "min * max");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Signed 16x16 to 32 product");
    suite_add_test(test_smulwide);
    return suite_run();
}
