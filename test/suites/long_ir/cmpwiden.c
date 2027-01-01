/* Signed lhs converted to a wider unsigned type. Expected masks are
   literals so a wrong fold cannot agree with itself. */
#include "test.h"

static signed char sc_load(int v) { return (signed char)v; }
static int si_load(int v) { return v; }
static long sl_load(long v) { return v; }
static unsigned char uc_load(int v) { return (unsigned char)v; }
static unsigned int ui_load(unsigned int v) { return v; }
static int id_n(int x) { return x; }

static int hits;

static int tick(void)
{
    hits++;
    return 1;
}

#define M6(v, c) ( \
    (((v) <  (c)) ? 1 : 0) | (((v) <= (c)) ? 2 : 0) | \
    (((v) >  (c)) ? 4 : 0) | (((v) >= (c)) ? 8 : 0) | \
    (((v) == (c)) ? 16 : 0) | (((v) != (c)) ? 32 : 0))

static void check(void)
{
    volatile signed char vs;
    volatile int vi;
    volatile long vl;
    signed char sc;
    int si;
    long sl;
    unsigned char uc;
    unsigned int ui;
    int r;

    vs = -1;
    sc = sc_load(-1);
    assertEqual(M6(vs, 256u), 0x2c);
    assertEqual(M6(sc, 256u), 0x2c);
    assertEqual(M6(vs, 300u), 0x2c);
    assertEqual(M6(sc, 300u), 0x2c);
    assertEqual(M6(vs, 65535u), 0x1a);
    assertEqual(M6(sc, 65535u), 0x1a);
    assertEqual(M6(vs, 4294967295UL), 0x1a);
    assertEqual(M6(sc, 4294967295UL), 0x1a);
    assertEqual(M6(sc, 65536UL), 0x2c);
    assertEqual((300u < sc), 1);
    assertEqual((65535u == sc), 1);

    vs = 0;
    sc = sc_load(0);
    assertEqual(M6(vs, 300u), 0x23);
    assertEqual(M6(sc, 300u), 0x23);
    assertEqual(M6(vs, 65535u), 0x23);
    assertEqual(M6(sc, 65535u), 0x23);

    vs = 1;
    sc = sc_load(1);
    assertEqual(M6(vs, 256u), 0x23);
    assertEqual(M6(sc, 256u), 0x23);
    assertEqual(M6(vs, 300u), 0x23);

    sc = sc_load(-128);
    assertEqual(M6(sc, 256u), 0x2c);
    assertEqual(M6(sc, 300u), 0x2c);
    assertEqual(M6(sc, 65535u), 0x23);
    assertEqual(M6(sc, 4294967295UL), 0x23);
    sc = sc_load(127);
    assertEqual(M6(sc, 200), 0x23);

    vi = -1;
    si = si_load(-1);
    assertEqual(M6(vi, 256u), 0x2c);
    assertEqual(M6(si, 256u), 0x2c);
    assertEqual(M6(vi, 300u), 0x2c);
    assertEqual(M6(si, 300u), 0x2c);
    assertEqual(M6(vi, 65535u), 0x1a);
    assertEqual(M6(si, 65535u), 0x1a);
    assertEqual(M6(vi, 65536UL), 0x2c);
    assertEqual(M6(si, 65536UL), 0x2c);
    assertEqual(M6(vi, 4294967295UL), 0x1a);
    assertEqual(M6(si, 4294967295UL), 0x1a);
    assertEqual(M6(si, 100000UL), 0x2c);
    assertEqual(M6(si, 40000UL), 0x2c);
    assertEqual(M6(si, 65536L), 0x23);
    assertEqual((65536UL < si), 1);
    assertEqual((4294967295UL == si), 1);
    assertEqual((70000L < si), 0);

    vi = 0;
    si = si_load(0);
    assertEqual(M6(vi, 4294967295UL), 0x23);
    assertEqual(M6(si, 65536UL), 0x23);

    vi = 1;
    si = si_load(1);
    assertEqual(M6(vi, 65536UL), 0x23);
    assertEqual(M6(si, 100000UL), 0x23);

    si = si_load((int)-32768);
    assertEqual(M6(si, 256u), 0x2c);
    assertEqual(M6(si, 65535u), 0x23);
    assertEqual(M6(si, 65536UL), 0x2c);
    assertEqual(M6(si, 4294967295UL), 0x23);

    vl = -1;
    sl = sl_load(-1);
    assertEqual(M6(vl, 300u), 0x23);
    assertEqual(M6(sl, 300u), 0x23);
    assertEqual(M6(vl, 4294967295UL), 0x1a);
    assertEqual(M6(sl, 4294967295UL), 0x1a);
    assertEqual(M6(vl, 70000UL), 0x2c);
    assertEqual(M6(sl, 70000UL), 0x2c);

    vl = 0;
    sl = sl_load(0);
    assertEqual(M6(vl, 4294967295UL), 0x23);
    assertEqual(M6(sl, 65536UL), 0x23);

    vl = 1;
    sl = sl_load(1);
    assertEqual(M6(vl, 4294967295UL), 0x23);
    assertEqual(M6(sl, 70000UL), 0x23);

    uc = uc_load(255);
    assertEqual(M6(uc, 300u), 0x23);
    assertEqual(M6(uc, 255), 0x1a);

    ui = ui_load(0);
    assertEqual((ui < (int)-32768), 1);
    ui = ui_load(32768u);
    assertEqual((ui == (int)-32768), 1);
    ui = ui_load(65535u);
    assertEqual((ui >= 65535u), 1);
    assertEqual((ui > 65535u), 0);

    /* 70000L is outside every int, so the fold would drop the call.
       The call is not side-effect-free and must still run. */
    hits = 0;
    r = tick() < 70000L;
    assertEqual(r, 1);
    assertEqual(hits, 1);

    uc = uc_load(0);
    r = (uc < 300u);
    assertEqual(r, 1);
    assertEqual(id_n(42), 42);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("signed widen compare");
    suite_add_test(check);
    return suite_run();
}
