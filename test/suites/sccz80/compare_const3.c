#include "test.h"
#include <stdio.h>
#include <stdlib.h>

/* Range-widen compares from compare_const.c. Separate from
   compare_const2.c so the rc2014 CODE image at 0x9000 fits in 64K. */

/* Masks are literals. Recomputing the same compare would hide a fold
   that is wrong on both sides. */
static signed char sc_load(int v) { return (signed char)v; }
static int si_load(int v) { return v; }
static long sl_load(long v) { return v; }
static unsigned char uc_load(int v) { return (unsigned char)v; }
static unsigned int ui_load(unsigned int v) { return v; }
static int id_n(int x) { return x; }

#define M6(tag, expect, v, c) do { \
        int got_ = (((v) <  (c)) ? 1 : 0) \
                 | (((v) <= (c)) ? 2 : 0) \
                 | (((v) >  (c)) ? 4 : 0) \
                 | (((v) >= (c)) ? 8 : 0) \
                 | (((v) == (c)) ? 16 : 0) \
                 | (((v) != (c)) ? 32 : 0); \
        Assert(got_ == (expect), tag); \
    } while (0)

/* Signed lhs converted to a wider unsigned type. A negative value
   sign-extends into the top of that unsigned range, so a constant above
   the signed maximum is not "always less". */
void test_compare_widen(void)
{
    volatile signed char vs;
    volatile int vi;
    volatile short vss;
    volatile long vl;
    signed char sc;
    int si;
    short ss;
    long sl;
    unsigned char uc;
    unsigned int ui;
    int r;
    int n;

    vs = -1;
    sc = sc_load(-1);
    M6("vol sc -1 ? 256u", 0x2c, vs, 256u);
    M6("sc -1 ? 256u", 0x2c, sc, 256u);
    M6("vol sc -1 ? 300u", 0x2c, vs, 300u);
    M6("sc -1 ? 300u", 0x2c, sc, 300u);
    M6("vol sc -1 ? 65535u", 0x1a, vs, 65535u);
    M6("sc -1 ? 65535u", 0x1a, sc, 65535u);
    M6("vol sc -1 ? umax", 0x1a, vs, 4294967295UL);
    M6("sc -1 ? umax", 0x1a, sc, 4294967295UL);
    M6("sc -1 ? 65536UL", 0x2c, sc, 65536UL);
    Assert((300u < sc) == 1, "300u < sc -1");
    Assert((65535u == sc) == 1, "65535u == sc -1");

    vs = 0;
    sc = sc_load(0);
    M6("vol sc 0 ? 300u", 0x23, vs, 300u);
    M6("sc 0 ? 300u", 0x23, sc, 300u);
    M6("vol sc 0 ? 65535u", 0x23, vs, 65535u);
    M6("sc 0 ? 65535u", 0x23, sc, 65535u);
    M6("sc 0 ? umax", 0x23, sc, 4294967295UL);

    vs = 1;
    sc = sc_load(1);
    M6("vol sc 1 ? 256u", 0x23, vs, 256u);
    M6("sc 1 ? 256u", 0x23, sc, 256u);
    M6("vol sc 1 ? 300u", 0x23, vs, 300u);
    M6("sc 1 ? 300u", 0x23, sc, 300u);

    vs = -128;
    sc = sc_load(-128);
    M6("vol sc -128 ? 256u", 0x2c, vs, 256u);
    M6("sc -128 ? 256u", 0x2c, sc, 256u);
    M6("sc -128 ? 300u", 0x2c, sc, 300u);
    M6("sc -128 ? 65535u", 0x23, sc, 65535u);
    M6("sc -128 ? umax", 0x23, sc, 4294967295UL);

    vs = 127;
    sc = sc_load(127);
    M6("sc 127 ? 256u", 0x23, sc, 256u);
    M6("sc 127 ? 200", 0x23, sc, 200);

    vi = -1;
    si = si_load(-1);
    M6("vol si -1 ? 256u", 0x2c, vi, 256u);
    M6("si -1 ? 256u", 0x2c, si, 256u);
    M6("vol si -1 ? 300u", 0x2c, vi, 300u);
    M6("si -1 ? 300u", 0x2c, si, 300u);
    M6("vol si -1 ? 65535u", 0x1a, vi, 65535u);
    M6("si -1 ? 65535u", 0x1a, si, 65535u);
    M6("vol si -1 ? 65536UL", 0x2c, vi, 65536UL);
    M6("si -1 ? 65536UL", 0x2c, si, 65536UL);
    M6("vol si -1 ? umax", 0x1a, vi, 4294967295UL);
    M6("si -1 ? umax", 0x1a, si, 4294967295UL);
    M6("si -1 ? 100000UL", 0x2c, si, 100000UL);
    M6("si -1 ? 40000UL", 0x2c, si, 40000UL);
    M6("si -1 ? 65536L", 0x23, si, 65536L);
    Assert((65536UL < si) == 1, "65536UL < si -1");
    Assert((4294967295UL == si) == 1, "umax == si -1");
    Assert((65536L < si) == 0, "65536L < si -1");

    vi = 0;
    si = si_load(0);
    M6("vol si 0 ? umax", 0x23, vi, 4294967295UL);
    M6("si 0 ? 65536UL", 0x23, si, 65536UL);
    M6("si 0 ? 100000UL", 0x23, si, 100000UL);

    vi = 1;
    si = si_load(1);
    M6("vol si 1 ? 65536UL", 0x23, vi, 65536UL);
    M6("si 1 ? 100000UL", 0x23, si, 100000UL);
    M6("si 1 ? 40000L", 0x23, si, 40000L);

    vi = (int)-32768;
    si = si_load((int)-32768);
    M6("si INT_MIN ? 256u", 0x2c, si, 256u);
    M6("si INT_MIN ? 300u", 0x2c, si, 300u);
    M6("si INT_MIN ? 65535u", 0x23, si, 65535u);
    M6("si INT_MIN ? umax", 0x23, si, 4294967295UL);
    M6("si INT_MIN ? 65536UL", 0x2c, si, 65536UL);
    M6("vol si INT_MIN ? 100000UL", 0x2c, vi, 100000UL);

    vi = 32767;
    si = si_load(32767);
    M6("si INT_MAX ? 256u", 0x2c, si, 256u);
    M6("si INT_MAX ? umax", 0x23, si, 4294967295UL);
    M6("si INT_MAX ? 65536UL", 0x23, si, 65536UL);

    vss = -1;
    ss = (short)si_load(-1);
    M6("vol ss -1 ? 300u", 0x2c, vss, 300u);
    M6("ss -1 ? 300u", 0x2c, ss, 300u);
    M6("ss -1 ? umax", 0x1a, ss, 4294967295UL);

    vl = -1;
    sl = sl_load(-1);
    M6("vol sl -1 ? 300u", 0x23, vl, 300u);
    M6("sl -1 ? 300u", 0x23, sl, 300u);
    M6("vol sl -1 ? umax", 0x1a, vl, 4294967295UL);
    M6("sl -1 ? umax", 0x1a, sl, 4294967295UL);
    M6("vol sl -1 ? 70000UL", 0x2c, vl, 70000UL);
    M6("sl -1 ? 70000UL", 0x2c, sl, 70000UL);
    M6("sl -1 ? 65536UL", 0x2c, sl, 65536UL);
    Assert((4294967295UL == sl) == 1, "umax == sl -1");

    vl = 0;
    sl = sl_load(0);
    M6("vol sl 0 ? umax", 0x23, vl, 4294967295UL);
    M6("sl 0 ? umax", 0x23, sl, 4294967295UL);
    M6("sl 0 ? 65536UL", 0x23, sl, 65536UL);

    vl = 1;
    sl = sl_load(1);
    M6("vol sl 1 ? umax", 0x23, vl, 4294967295UL);
    M6("sl 1 ? 70000UL", 0x23, sl, 70000UL);

    sl = sl_load(-2147483647L - 1);
    M6("sl LONG_MIN ? umax", 0x23, sl, 4294967295UL);
    M6("sl LONG_MIN ? 65536UL", 0x2c, sl, 65536UL);

    uc = uc_load(0);
    M6("uc 0 ? 300u", 0x23, uc, 300u);
    M6("uc 0 ? 255", 0x23, uc, 255);
    uc = uc_load(255);
    M6("uc 255 ? 300u", 0x23, uc, 300u);
    M6("uc 255 ? 255", 0x1a, uc, 255);
    M6("uc 255 ? 256", 0x23, uc, 256);

    /* Same rank: (int)INT_MIN converts to 32768u and must not fold. */
    ui = ui_load(0);
    Assert(ui < (int)-32768, "nv 0u < (int)INT_MIN");
    Assert((ui == (int)-32768) == 0, "nv 0u == (int)INT_MIN");
    ui = ui_load(32768u);
    Assert((ui < (int)-32768) == 0, "nv 32768u < (int)INT_MIN");
    Assert(ui == (int)-32768, "nv 32768u == (int)INT_MIN");
    ui = ui_load(0);
    Assert((ui < -32768) == 0, "nv 0u < -32768L");

    /* Folded compare must not leave a staged value for the next call. */
    uc = uc_load(0);
    r = (uc < 300u);
    n = id_n(42);
    Assert(r == 1, "uc < 300u");
    Assert(n == 42, "call after folded compare");
}

int suite_compare1()
{
    suite_setup("Compare1 Tests");
    suite_add_test(test_compare_widen);

    return suite_run();
}

int main(int argc, char *argv[])
{
    int  res = 0;

    res += suite_compare1();

    exit(res);
}
