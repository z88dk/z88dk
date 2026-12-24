/* A 16-bit `>>` by a constant is inline on the 8080 and VM1 (shr-inline-808x): every count, both
   signs, with the result returned, kept in a register across other work, and updated in place in
   a loop. The expected value is a division, so it does not use the shift. shrinline_asm.ok checks
   the 8080 text has no call to a shift helper. */
#include "test.h"

static const unsigned int vals[] = {
    0, 1, 2, 0x7f, 0x80, 0xff, 0x100, 0x1234, 0x5a5a, 0x7fff, 0x8000, 0x8001, 0xa5c3, 0xff00, 0xff7f, 0xffff
};
#define NVALS (sizeof(vals) / sizeof(vals[0]))

/* 32-bit reference: floor(v / 2^n) */
static __attribute__((noinline)) unsigned int ref_u(unsigned int v, unsigned int d) { return v / d; }
static __attribute__((noinline)) int ref_s(int v, unsigned int d)
{
    if (v >= 0) return (int)((unsigned int)v / d);
    return (int)~((unsigned int)~v / d);
}

#define EACH(M) M(1) M(2) M(3) M(4) M(5) M(6) M(7) M(8) M(9) M(10) M(11) M(12) M(13) M(14) M(15)

#define DEFS(N) \
    __attribute__((noinline)) unsigned int u##N(unsigned int v) { return v >> N; } \
    __attribute__((noinline)) int s##N(int v) { return v >> N; } \
    __attribute__((noinline)) unsigned int um##N(unsigned int *p, unsigned int k) { unsigned int t = *p >> N; *p = t + k; return t ^ k; } \
    __attribute__((noinline)) int sm##N(int *p, int k) { int t = *p >> N; *p = t + k; return t ^ k; } \
    __attribute__((noinline)) int mid##N(int a, int b, int c) { int m = (a + b) >> N; int q = c >> N; return m * 3 + q + a; }
EACH(DEFS)

#define CHECK(N) \
    for (i = 0; i < NVALS; i++) { \
        unsigned int v = vals[i], w = v, eu = ref_u(v, 1u << N); \
        int sv = (int)v, sw = sv, es = ref_s(sv, 1u << N); \
        Assert(u##N(v) == eu, "unsigned >> " #N); \
        Assert(s##N(sv) == es, "signed >> " #N); \
        Assert(um##N(&w, 0x1357) == (eu ^ 0x1357) && w == eu + 0x1357, "unsigned memory >> " #N); \
        Assert(sm##N(&sw, 0x1357) == (es ^ 0x1357) && sw == (int)((unsigned int)es + 0x1357), "signed memory >> " #N); \
        Assert(mid##N(sv, 0, 0x4321) == (int)((unsigned int)es * 3u + ref_u(0x4321, 1u << N) + v), "two shifts " #N); \
    }

static void test_low(void)  { unsigned char i; CHECK(1) CHECK(2) CHECK(3) CHECK(4) }
static void test_mid(void)  { unsigned char i; CHECK(5) CHECK(6) CHECK(7) CHECK(8) }
static void test_high(void) { unsigned char i; CHECK(9) CHECK(10) CHECK(11) CHECK(12) }
static void test_top(void)  { unsigned char i; CHECK(13) CHECK(14) CHECK(15) }

/* other values live across the shift, the shifted one stepped in place */
__attribute__((noinline)) unsigned int bits(unsigned int v) { unsigned int n = 0; while (v) { n += v & 1u; v >>= 1; } return n; }
__attribute__((noinline)) unsigned int nibbles(unsigned int v, unsigned int k)
{
    unsigned int n = 0;
    while (v) { n += (v & 15u) + k; v >>= 4; }
    return n + k;
}
__attribute__((noinline)) int halve(int v, int n) { int s = 0; while (n--) { s += v; v >>= 1; } return s; }
/* bisection: (lo + hi) >> 1 with both bounds live */
__attribute__((noinline)) int find(const int *t, int n, int key)
{
    int lo = 0, hi = n - 1;
    while (lo <= hi) {
        int m = (lo + hi) >> 1;
        if (t[m] == key) return m;
        if (t[m] < key) lo = m + 1; else hi = m - 1;
    }
    return -1;
}

static void test_loops(void)
{
    static int t[33];
    int i;
    Assert(bits(0xffff) == 16 && bits(0xa5c3) == 8 && bits(0) == 0 && bits(0x8000) == 1, "bits");
    Assert(nibbles(0xa5c3, 2) == 40 && nibbles(0x8000, 1) == 13, "nibbles");
    Assert(halve(1000, 4) == 1875 && halve(-1000, 4) == -1875 && halve(-1, 5) == -5, "halve");
    for (i = 0; i < 33; i++) t[i] = i * 5 - 40;
    for (i = 0; i < 33; i++) Assert(find(t, 33, i * 5 - 40) == i, "find");
    Assert(find(t, 33, 1) == -1, "find absent");
}

int main(void)
{
    suite_setup("Constant 16-bit right shift");
    suite_add_test(test_low);
    suite_add_test(test_mid);
    suite_add_test(test_high);
    suite_add_test(test_top);
    suite_add_test(test_loops);
    return suite_run();
}
