/* Constant long shifts: the byte part is register moves and, on the 8080 in
 * speed mode, up to 3 left / 2 right residual bits inside a loop are done in place
 * instead of calling l_lsl_dehl / l_lsr_dehl. Every count 1..31 is checked
 * against the same shift with the count held in a volatile.
 */
#include "test.h"

static unsigned long vals[] = { 0UL, 1UL, 0x80000000UL, 0xFFFFFFFFUL,
                                0x12345678UL, 0x89ABCDEFUL, 0x00FF00FFUL,
                                0x7FFFFFFFUL, 0x0001FFFFUL };

static void check(unsigned long v)
{
    volatile unsigned char c;
    Assert((v << 1) == (v << (c = 1)), "shl1");
    Assert((v >> 1) == (v >> c), "shr1");
    Assert((v << 2) == (v << (c = 2)), "shl2");
    Assert((v >> 2) == (v >> c), "shr2");
    Assert((v << 3) == (v << (c = 3)), "shl3");
    Assert((v >> 3) == (v >> c), "shr3");
    Assert((v << 4) == (v << (c = 4)), "shl4");
    Assert((v >> 4) == (v >> c), "shr4");
    Assert((v << 5) == (v << (c = 5)), "shl5");
    Assert((v >> 5) == (v >> c), "shr5");
    Assert((v << 6) == (v << (c = 6)), "shl6");
    Assert((v >> 6) == (v >> c), "shr6");
    Assert((v << 7) == (v << (c = 7)), "shl7");
    Assert((v >> 7) == (v >> c), "shr7");
    Assert((v << 8) == (v << (c = 8)), "shl8");
    Assert((v >> 8) == (v >> c), "shr8");
    Assert((v << 9) == (v << (c = 9)), "shl9");
    Assert((v >> 9) == (v >> c), "shr9");
    Assert((v << 10) == (v << (c = 10)), "shl10");
    Assert((v >> 10) == (v >> c), "shr10");
    Assert((v << 11) == (v << (c = 11)), "shl11");
    Assert((v >> 11) == (v >> c), "shr11");
    Assert((v << 12) == (v << (c = 12)), "shl12");
    Assert((v >> 12) == (v >> c), "shr12");
    Assert((v << 13) == (v << (c = 13)), "shl13");
    Assert((v >> 13) == (v >> c), "shr13");
    Assert((v << 14) == (v << (c = 14)), "shl14");
    Assert((v >> 14) == (v >> c), "shr14");
    Assert((v << 15) == (v << (c = 15)), "shl15");
    Assert((v >> 15) == (v >> c), "shr15");
    Assert((v << 16) == (v << (c = 16)), "shl16");
    Assert((v >> 16) == (v >> c), "shr16");
    Assert((v << 17) == (v << (c = 17)), "shl17");
    Assert((v >> 17) == (v >> c), "shr17");
    Assert((v << 18) == (v << (c = 18)), "shl18");
    Assert((v >> 18) == (v >> c), "shr18");
    Assert((v << 19) == (v << (c = 19)), "shl19");
    Assert((v >> 19) == (v >> c), "shr19");
    Assert((v << 20) == (v << (c = 20)), "shl20");
    Assert((v >> 20) == (v >> c), "shr20");
    Assert((v << 21) == (v << (c = 21)), "shl21");
    Assert((v >> 21) == (v >> c), "shr21");
    Assert((v << 22) == (v << (c = 22)), "shl22");
    Assert((v >> 22) == (v >> c), "shr22");
    Assert((v << 23) == (v << (c = 23)), "shl23");
    Assert((v >> 23) == (v >> c), "shr23");
    Assert((v << 24) == (v << (c = 24)), "shl24");
    Assert((v >> 24) == (v >> c), "shr24");
    Assert((v << 25) == (v << (c = 25)), "shl25");
    Assert((v >> 25) == (v >> c), "shr25");
    Assert((v << 26) == (v << (c = 26)), "shl26");
    Assert((v >> 26) == (v >> c), "shr26");
    Assert((v << 27) == (v << (c = 27)), "shl27");
    Assert((v >> 27) == (v >> c), "shr27");
    Assert((v << 28) == (v << (c = 28)), "shl28");
    Assert((v >> 28) == (v >> c), "shr28");
    Assert((v << 29) == (v << (c = 29)), "shl29");
    Assert((v >> 29) == (v >> c), "shr29");
    Assert((v << 30) == (v << (c = 30)), "shl30");
    Assert((v >> 30) == (v >> c), "shr30");
    Assert((v << 31) == (v << (c = 31)), "shl31");
    Assert((v >> 31) == (v >> c), "shr31");
}

/* The same small counts inside a loop, where the 8080 does them in place. */
static void check_loop(unsigned long v)
{
    volatile unsigned char c;
    unsigned char i;
    for (i = 0; i < 3; i++) {
        unsigned long a = v + i;
        Assert((a << 1) == (a << (c = 1)), "loop shl1");
        Assert((a << 2) == (a << (c = 2)), "loop shl2");
        Assert((a << 3) == (a << (c = 3)), "loop shl3");
        Assert((a >> 1) == (a >> (c = 1)), "loop shr1");
        Assert((a >> 2) == (a >> (c = 2)), "loop shr2");
        Assert((a >> 9) == (a >> (c = 9)), "loop shr9");
        Assert((a << 10) == (a << (c = 10)), "loop shl10");
    }
}

static void test_shift(void)
{
    unsigned i;
    for (i = 0; i < sizeof vals / sizeof vals[0]; i++) { check(vals[i]); check_loop(vals[i]); }
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("constant long shifts");
    suite_add_test(test_shift);
    return suite_run();
}
