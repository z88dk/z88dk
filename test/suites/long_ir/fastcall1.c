/* __z88dk_fastcall(1): the last parameter in HL, the one before it in DE.
 *  - every combination of byte and word parameters;
 *  - a pointer parameter walked in a loop (it wants a register home), and
 *    parameters still needed after a call (they need a slot);
 *  - callers that load both arguments from memory (array elements: the 8085
 *    form once lost the `ex de,hl` that puts the first argument in DE) and a
 *    caller that keeps a word in BC across the call;
 *  - recursion;
 *  - calls whose two arguments both need computing (the first is pushed when
 *    built and popped into DE), nested in each other and in a pushed call;
 *  - both arguments homed in BC as tenants reloaded from their slots
 *    (callbench's compose): the entry must not claim either is in BC.
 * Each result is checked against the same computation through volatiles.
 */
#include "test.h"

#define NI __attribute__((noinline))

NI unsigned int ww(unsigned int a, unsigned int b) __z88dk_fastcall(1)
{
    return (unsigned int)(a * 3u - b);
}

NI unsigned int bw(unsigned char a, unsigned int b) __z88dk_fastcall(1)
{
    return (unsigned int)(b + a * 5u);
}

NI unsigned int wb(unsigned int a, unsigned char b) __z88dk_fastcall(1)
{
    return (unsigned int)(a ^ ((unsigned int)b << 4));
}

NI unsigned char bb(unsigned char a, unsigned char b) __z88dk_fastcall(1)
{
    return (unsigned char)(a - (b << 1));
}

/* The pointer is walked: a register home for the DE argument. */
NI unsigned char sum8(const unsigned char *p, unsigned int n) __z88dk_fastcall(1)
{
    unsigned char s = 0;
    while (n--) s = (unsigned char)(s + *p++);
    return s;
}

static unsigned int g_calls;
NI static unsigned int touch(unsigned int x) { g_calls++; return (unsigned int)(x + 1u); }

/* Both arguments read again after a call that clobbers every register. */
NI unsigned int after(unsigned int a, unsigned int b) __z88dk_fastcall(1)
{
    unsigned int t = touch(a);
    t = (unsigned int)(t + touch(b));
    return (unsigned int)(t + a - b);
}

NI unsigned int gcd(unsigned int a, unsigned int b) __z88dk_fastcall(1)
{
    return b ? gcd(b, a % b) : a;
}

/* Repeated subtraction: in fp mode `a` sits at the top of the frame and the
   quotient rides DE; the in-place `a -= m` must not stage m through DE. */
NI unsigned int divrep(unsigned int a, unsigned int m) __z88dk_fastcall(1)
{
    unsigned int q = 0;
    while (a >= m) { a -= m; ++q; }
    return q;
}

/* Call-free, but BC is reused after the argument is placed there: the
   argument is reloaded from its slot, which the entry must have written. */
static unsigned char cells[8];
static int g_idx;
NI void put2(int i, unsigned int v) __z88dk_fastcall(1)
{
    unsigned char *p = &cells[i & 7];
    p[0] = (unsigned char)(v >> 8);
    p[1] = (unsigned char)v;
}
NI void put1(unsigned int v) __z88dk_fastcall
{
    unsigned char *p = &cells[g_idx & 7];
    p[0] = (unsigned char)(v >> 8);
    p[1] = (unsigned char)v;
}

static unsigned int sig[8], coef[8];
static unsigned char bytes[16];

static void test_combos(void)
{
    volatile unsigned int a = 1234, b = 777;
    volatile unsigned char c = 200, d = 33;
    Assert(ww(a, b) == (unsigned int)(1234u * 3u - 777u), "ww");
    Assert(bw(c, b) == (unsigned int)(777u + 200u * 5u), "bw");
    Assert(wb(a, d) == (unsigned int)(1234u ^ (33u << 4)), "wb");
    Assert(bb(c, d) == (unsigned char)(200u - 66u), "bb");
    Assert(ww(7, 3) == 18u, "ww const");
}

static void test_pointer(void)
{
    volatile unsigned int s = 0;
    unsigned int i;
    for (i = 0; i < sizeof bytes; i++) { bytes[i] = (unsigned char)(i * 37 + 1); s += bytes[i]; }
    Assert(sum8(bytes, sizeof bytes) == (unsigned char)s, "sum8");
    Assert(sum8(bytes + 3, 5) == (unsigned char)(bytes[3] + bytes[4] + bytes[5] + bytes[6] + bytes[7]), "sum8 part");
}

static void test_after(void)
{
    volatile unsigned int a = 500, b = 120;
    g_calls = 0;
    Assert(after(a, b) == (unsigned int)(501u + 121u + 500u - 120u), "after");
    Assert(g_calls == 2u, "after calls");
}

static void test_arrays(void)
{
    unsigned int i, acc = 0;
    volatile unsigned int ref = 0;
    unsigned int keep = 0x5a5au;            /* lives across the calls */
    for (i = 0; i < 8; i++) { sig[i] = (unsigned int)(i * 1000u + 7u); coef[i] = (unsigned int)(i * 3u + 1u); }
    for (i = 0; i < 8; i++) {
        acc = (unsigned int)(acc + ww(sig[i], coef[i]));
        keep = (unsigned int)(keep + i);
    }
    for (i = 0; i < 8; i++) ref = (unsigned int)(ref + sig[i] * 3u - coef[i]);
    Assert(acc == ref, "arrays");
    Assert(keep == 0x5a5au + 28u, "keep");
}

static void test_regressions(void)
{
    volatile unsigned int a = 1000, m = 7;
    Assert(divrep(a, m) == 142u, "divrep");
    Assert(divrep(m, a) == 0u, "divrep 0");
    put2(3, 0xbeef);
    put2(14, 0x1234);
    Assert(cells[3] == 0xbe && cells[4] == 0xef, "put2 a");
    Assert(cells[6] == 0x12 && cells[7] == 0x34, "put2 b");
    g_idx = 1;
    put1(0xcafe);
    Assert(cells[1] == 0xca && cells[2] == 0xfe, "put1");
}

static void test_recursion(void)
{
    volatile unsigned int a = 1071, b = 462;
    Assert(gcd(a, b) == 21u, "gcd");
    Assert(gcd(b, a) == 21u, "gcd swapped");
}

/* Both arguments computed: the first is pushed when built and popped into DE. */
NI unsigned char bsh(unsigned char v, int n) __z88dk_fastcall(1)
{
    return (unsigned char)((unsigned char)(v << n) ^ (unsigned char)(v >> n));
}
NI unsigned int upd(unsigned int crc, unsigned char c) __z88dk_fastcall(1)
{
    return (unsigned int)((crc << 3) ^ (crc >> 13) ^ c);
}
NI static unsigned int three(unsigned int a, unsigned int b, unsigned int c)
{
    return (unsigned int)(a + 2u * b + 4u * c);
}

static void test_pushed(void)
{
    volatile unsigned int va = 1000, vb = 37;
    unsigned int s = 0x1234u, acc = 0, ref = 0, i;
    for (i = 0; i < 8; i++) {
        s = (unsigned int)(s * 75u + 74u);              /* lives across the call */
        acc = (unsigned int)(acc + bsh((unsigned char)(s >> 5), (int)(s & 7)));
        ref = (unsigned int)(ref + (unsigned char)((unsigned char)((unsigned char)(s >> 5) << (s & 7))
                                                   ^ (unsigned char)((unsigned char)(s >> 5) >> (s & 7))));
    }
    Assert(acc == ref, "byte pushed");
    Assert(ww(va + 1u, vb * 2u) == (unsigned int)(1001u * 3u - 74u), "word pushed");
    /* A plain variable first, a computed byte second (lshiftbench's crc
       update): the variable is pushed, the byte goes straight to L. */
    {
        unsigned int crc = 0xffffu, cref = 0xffffu;
        for (i = 0; i < sizeof bytes; i++) bytes[i] = (unsigned char)(i * 29u + 3u);
        for (i = 0; i < sizeof bytes; i++) {
            crc = upd(crc, bytes[i]);
            cref = (unsigned int)((cref << 3) ^ (cref >> 13) ^ bytes[i]);
        }
        Assert(crc == cref, "variable then byte");
    }
    Assert(ww(ww(va + 1u, vb + 2u) + 1u, ww(vb + 1u, va - 2u) + 3u)
           == (unsigned int)((1001u * 3u - 39u + 1u) * 3u - (38u * 3u - 998u + 3u)), "nested");
    Assert(three(va + 1u, ww(va - 1u, vb + 1u), vb * 3u)
           == (unsigned int)(1001u + 2u * (999u * 3u - 38u) + 4u * 111u), "inside pushed call");
}

/* compose (callbench): both arguments homed in BC, each reloaded from its
   slot around the calls. One body reads the second argument first. */
static unsigned int ops_tab(unsigned int k, unsigned int a, unsigned int b)
{
    return (k & 1u) ? (unsigned int)(a + b) : (unsigned int)(a ^ (b << 1));
}
NI static unsigned int disp(unsigned int k, unsigned int a, unsigned int b) { return ops_tab(k, a, b); }
NI unsigned int compa(unsigned int k, unsigned int a) __z88dk_fastcall(1)
{
    return disp(k + 1u, disp(k, a, a >> 2), a);
}
NI unsigned int compb(unsigned int k, unsigned int a) __z88dk_fastcall(1)
{
    return disp(a + 1u, disp(a, k, k >> 2), k);
}
static unsigned int compa_ref(unsigned int k, unsigned int a) { return ops_tab(k + 1u, ops_tab(k, a, a >> 2), a); }
static unsigned int compb_ref(unsigned int k, unsigned int a) { return ops_tab(a + 1u, ops_tab(a, k, k >> 2), k); }

static void test_shared(void)
{
    volatile unsigned int k = 5, a = 0x2f84;
    Assert(compa(k, a) == compa_ref(5, 0x2f84), "compose a");
    Assert(compb(k, a) == compb_ref(5, 0x2f84), "compose b");
    Assert(compa(a, k) == compa_ref(0x2f84, 5), "compose a swapped");
    Assert(compb(a, k) == compb_ref(0x2f84, 5), "compose b swapped");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("__z88dk_fastcall(1): two arguments in DE and HL");
    suite_add_test(test_combos);
    suite_add_test(test_pointer);
    suite_add_test(test_after);
    suite_add_test(test_arrays);
    suite_add_test(test_recursion);
    suite_add_test(test_regressions);
    suite_add_test(test_pushed);
    suite_add_test(test_shared);
    return suite_run();
}
