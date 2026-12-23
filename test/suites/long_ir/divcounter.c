/* A loop counter that stays in 0..255 is not narrowed to a byte when a signed
   divide reads it: the rounding bias (IR_BIASNEG) has a word form only. Being
   never negative, it needs no bias at all. */
#include "test.h"

static unsigned char cols[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
static unsigned char line[16];

__attribute__((noinline)) unsigned halves(void)
{
    int i;
    unsigned s = 0;
    for (i = 0; i < 16; ++i) s = s * 3 + cols[i / 2];
    return s;
}
__attribute__((noinline)) unsigned quarters(void)
{
    int i;
    unsigned s = 0;
    for (i = 0; i < 32; ++i) s = s * 3 + cols[i / 4];
    return s;
}
__attribute__((noinline)) void spread(void)
{
    int i;
    for (i = 0; i < 16; ++i) line[i] = cols[i / 2];
}

static void test_divided_counter(void)
{
    int i;
    unsigned h = 0, q = 0;
    volatile int two = 2, four = 4;
    for (i = 0; i < 16; ++i) h = h * 3 + cols[i / two];
    for (i = 0; i < 32; ++i) q = q * 3 + cols[i / four];
    Assert(halves() == h, "counter / 2");
    Assert(quarters() == q, "counter / 4");
    spread();
    Assert(line[0] == 1 && line[1] == 1 && line[15] == 8, "stored");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("divided loop counter");
    suite_add_test(test_divided_counter);
    return suite_run();
}
