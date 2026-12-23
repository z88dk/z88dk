/* The functions have external linkage so they stay out of line for the asm check.
   `x /= K` and `x %= K` with a byte constant K on an unsigned 16-bit value call l_divu_16_16x8, as the
   plain `x / K` already did, instead of the generic l_div_u. The results must match a division
   through a volatile divisor for every dividend. divbytecompound_asm.ok checks the helper chosen. */
#include "test.h"

typedef unsigned int u16;

static volatile u16 k3 = 3, k7 = 7, k100 = 100, k255 = 255;

u16 d3(u16 x)   { x /= 3;   return x; }
u16 m3(u16 x)   { x %= 3;   return x; }
u16 d7(u16 x)   { x /= 7;   return x; }
u16 m7(u16 x)   { x %= 7;   return x; }
u16 d100(u16 x) { x /= 100; return x; }
u16 m100(u16 x) { x %= 100; return x; }
u16 d255(u16 x) { x /= 255; return x; }
u16 m255(u16 x) { x %= 255; return x; }

static void test_divbytecompound(void)
{
    u16 x = 0;
    u16 bad3 = 0, bad7 = 0, bad100 = 0, bad255 = 0;

    do {
        if (d3(x) != x / k3 || m3(x) != x % k3) bad3++;
        if (d7(x) != x / k7 || m7(x) != x % k7) bad7++;
        if (d100(x) != x / k100 || m100(x) != x % k100) bad100++;
        if (d255(x) != x / k255 || m255(x) != x % k255) bad255++;
        x++;
    } while (x != 0);

    Assert(bad3 == 0, "x /= 3, x %= 3");
    Assert(bad7 == 0, "x /= 7, x %= 7");
    Assert(bad100 == 0, "x /= 100, x %= 100");
    Assert(bad255 == 0, "x /= 255, x %= 255");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Compound divide and modulo by a byte constant");
    suite_add_test(test_divbytecompound);
    return suite_run();
}
