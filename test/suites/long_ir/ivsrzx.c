/* [ivsr-zx] A byte counter indexes arrays through a zero-extension (`a[j]` with u8 j). When the
   counter counts up from a literal to a constant bound it cannot pass 255, so the address can be
   a stepped pointer; the counter keeps its own cheap compare. Checked against the same walks on
   volatile data: byte, int and 6-byte elements, a start above zero, bounds of 1, 4 and 255, a
   counter also used in arithmetic, and a counter that counts down (left as it was). */
#include "test.h"

#define NI __attribute__((noinline))

typedef unsigned char u8;
typedef struct { u8 a, b, c, d, e, f; } S6;

static volatile u8 vb[256];
static volatile int vi[64];
static u8 ob[256];
static int oi[64];
static S6 os6[8];
static unsigned fails;

static void chk(unsigned got, unsigned want, unsigned n)
{
    if (got != want) fails |= 1u << n;
}

NI static void bytes4(u8 *d, const u8 *s) { u8 j; for (j = 0; j < 4; j++) d[j] = s[j] + 1; }
NI static void bytes255(u8 *d, const u8 *s) { u8 j; for (j = 0; j < 255; j++) d[j] = s[j] ^ 0x5a; }
NI static void from2(u8 *d, const u8 *s) { u8 j; for (j = 2; j < 9; j++) d[j] = s[j] + 3; }
NI static void one(u8 *d, const u8 *s) { u8 j; for (j = 0; j < 1; j++) d[j] = s[j] - 1; }
NI static void ints(int *d, const int *s) { u8 j; for (j = 0; j < 8; j++) d[j] = s[j] * 2 + 1; }
NI static void structs(S6 *d, const S6 *s) { u8 j; for (j = 0; j < 5; j++) { d[j].a = s[j].f; d[j].f = s[j].a + j; } }
NI static unsigned usej(u8 *d, const u8 *s) { u8 j; unsigned t = 0; for (j = 0; j < 6; j++) { d[j] = s[j] + j; t += j * 3; } return t; }
NI static void down(u8 *d, const u8 *s) { u8 j; for (j = 7; j != 0; j--) d[j] = s[j] + 9; }
NI static void rows(u8 *d, const u8 *s) { u8 i, j; for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) d[i * 4 + j] = s[j * 4 + i]; }

static void test_ivsrzx(void)
{
    u8 src[256], i, j;
    int isrc[64];
    S6 ss[8];
    unsigned t;

    for (i = 0; ; i++) { src[i] = (u8)(i * 13 + 5); vb[i] = src[i]; if (i == 255) break; }
    for (i = 0; i < 64; i++) { isrc[i] = i * 1000 - 5000; vi[i] = isrc[i]; }
    for (i = 0; i < 8; i++) { ss[i].a = i; ss[i].f = (u8)(i * 9); }

    fails = 0;
    for (i = 0; i < 255; i++) ob[i] = 0xEE;
    bytes4(ob, src);
    for (j = 0; j < 4; j++) chk(ob[j], (u8)(vb[j] + 1), 0);
    chk(ob[4], 0xEE, 0);
    bytes255(ob, src);
    for (i = 0; i < 255; i++) chk(ob[i], (u8)(vb[i] ^ 0x5a), 1);
    for (i = 0; i < 255; i++) ob[i] = 0xEE;
    from2(ob, src);
    chk(ob[1], 0xEE, 2); chk(ob[9], 0xEE, 2);
    for (j = 2; j < 9; j++) chk(ob[j], (u8)(vb[j] + 3), 2);
    one(ob, src);
    chk(ob[0], (u8)(vb[0] - 1), 3);
    ints(oi, isrc);
    for (j = 0; j < 8; j++) chk((unsigned)oi[j], (unsigned)(vi[j] * 2 + 1), 4);
    structs(os6, ss);
    for (j = 0; j < 5; j++) { chk(os6[j].a, ss[j].f, 5); chk(os6[j].f, (u8)(ss[j].a + j), 5); }
    t = usej(ob, src);
    chk(t, 3u * (0 + 1 + 2 + 3 + 4 + 5), 6);
    for (j = 0; j < 6; j++) chk(ob[j], (u8)(vb[j] + j), 6);
    for (i = 0; i < 16; i++) ob[i] = 0;
    down(ob, src);
    for (j = 1; j < 8; j++) chk(ob[j], (u8)(vb[j] + 9), 7);
    rows(ob, src);
    for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) chk(ob[i * 4 + j], vb[j * 4 + i], 8);
    Assert(fails == 0, "byte-counter walks");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Byte counters indexing arrays");
    suite_add_test(test_ivsrzx);
    return suite_run();
}
