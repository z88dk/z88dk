/* Unsigned 16-bit divide and remainder by a constant 2..255 goes to
 * l_divu_16_16x8 (dividend in HL, divisor in E) instead of the general
 * l_div_u. Quotient and remainder are checked against the same division done
 * through a volatile divisor, which cannot be folded, over a spread of
 * dividends including the extremes.
 */
#include "test.h"

#define NI __attribute__((noinline))

#define DEF(K) \
    NI static unsigned q##K(unsigned x) { return x / K##u; } \
    NI static unsigned r##K(unsigned x) { return x % K##u; }

DEF(3) DEF(10) DEF(20) DEF(100) DEF(255)

/* the remainder used again after the quotient, with other values live */
NI static unsigned mix(unsigned x, unsigned y)
{
    unsigned a = x / 20u, b = x % 20u;
    return (unsigned)(a * 7u + b + y);
}

static unsigned vals[] = { 0, 1, 2, 19, 20, 21, 254, 255, 256, 257, 1000,
                           12345, 32767, 32768, 40000, 65534, 65535 };

static void test_div(void)
{
    unsigned i;
    volatile unsigned d;
    for (i = 0; i < sizeof vals / sizeof vals[0]; i++) {
        unsigned x = vals[i];
        d = 3;   Assert(q3(x) == x / d && r3(x) == x % d, "3");
        d = 10;  Assert(q10(x) == x / d && r10(x) == x % d, "10");
        d = 20;  Assert(q20(x) == x / d && r20(x) == x % d, "20");
        d = 100; Assert(q100(x) == x / d && r100(x) == x % d, "100");
        d = 255; Assert(q255(x) == x / d && r255(x) == x % d, "255");
        d = 20;  Assert(mix(x, 5) == (unsigned)((x / d) * 7u + x % d + 5), "mix");
    }
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("divide by byte constant");
    suite_add_test(test_div);
    return suite_run();
}
