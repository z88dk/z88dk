/* A word held in BC compared with a byte constant, feeding a branch, is
 * compared where it is (`ld a,c; sub K; or b`) rather than copied to HL first
 * (bc-home-cmpk). The counter runs past 256 so that values sharing the low byte
 * of a constant (0x110 against 16, 0x190 against 144) must not match: the high
 * byte is still tested. Each result is checked against the same loop through
 * volatiles.
 */
#include "test.h"

#define NI __attribute__((noinline))

static unsigned char cell[600];

NI static unsigned int scan(unsigned char *p, unsigned int n)
{
    unsigned int i, hits = 0;
    for (i = 0; i < n; i++) {
        if (i == 16) hits += p[i];
        else if (i == 255) hits += 7;
        else if (i == 144) hits ^= 0x55;
        else if (i == 1) hits += 300;
    }
    return hits;
}

NI static unsigned int scan_ref(unsigned char *p, unsigned int n)
{
    volatile unsigned int vi, vhits = 0;
    for (vi = 0; vi < n; vi++) {
        if (vi == 16) vhits += p[vi];
        else if (vi == 255) vhits += 7;
        else if (vi == 144) vhits ^= 0x55;
        else if (vi == 1) vhits += 300;
    }
    return vhits;
}

static void test_scan(void)
{
    unsigned int i, n;
    for (i = 0; i < sizeof cell; i++) cell[i] = (unsigned char)(i * 7 + 3);
    for (n = 0; n < 600; n += 13)
        Assert(scan(cell, n) == scan_ref(cell, n), "scan");
    Assert(scan(cell, 600) == scan_ref(cell, 600), "scan 600");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("BC word compared with a byte constant");
    suite_add_test(test_scan);
    return suite_run();
}
