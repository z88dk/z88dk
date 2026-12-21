/* A byte accumulator (an entry-block init plus a loop update) in an index-half home on the Z80
   sp build. The home has to hold across every loop that touches it, including one whose last read
   comes before the back-edge, while other bytes come and go around it. */
#include "test.h"

typedef unsigned char u8;
typedef unsigned int u16;

static u8 buf[64];

static u8 sum(const u8 *p, u16 n)
{
    u16 i;
    u8 s = 0;

    for (i = 0; i < n; i++)
        s = (u8)(s + p[i]);
    return s;
}

/* Two accumulators, one of them first read inside the loop. */
static u16 two(const u8 *p, u16 n)
{
    u16 i;
    u8 s = 0, x = 0x5A;

    for (i = 0; i < n; i++) {
        s = (u8)(s + p[i]);
        x ^= s;
    }
    return (u16)(s | ((u16)x << 8));
}

/* The accumulator is only read inside the loop before the update; a byte temp is
   defined after that read and must not share its home. */
static u8 inner(const u8 *p, u16 n)
{
    u16 i;
    u8 s = 1, t = 0;

    for (i = 0; i < n; i++) {
        t = (u8)(p[i] ^ s);
        s = (u8)(s + t);
    }
    return (u8)(s ^ t);
}

/* Accumulator across an outer loop whose body also uses a second byte. */
static u8 nested(const u8 *p, u16 n)
{
    u16 i, j;
    u8 s = 3, k;

    for (i = 0; i < n; i += 4) {
        k = p[i];
        for (j = 0; j < 4; j++)
            s = (u8)(s + p[(i + j) & 63] + k);
    }
    return s;
}

static void test_idxaccum(void)
{
    u16 i, r;
    u8 s, x, t, k;
    u16 j;

    for (i = 0; i < 64; i++) buf[i] = (u8)(i * 37u + 11u);

    s = 0;
    for (i = 0; i < 64; i++) s = (u8)(s + buf[i]);
    Assert(sum(buf, 64) == s, "sum 64");
    Assert(sum(buf, 1) == buf[0], "sum 1");
    Assert(sum(buf, 0) == 0, "sum 0");

    s = 0; x = 0x5A;
    for (i = 0; i < 64; i++) { s = (u8)(s + buf[i]); x ^= s; }
    r = two(buf, 64);
    Assert((u8)r == s && (u8)(r >> 8) == x, "two 64");
    Assert(two(buf, 0) == 0x5A00, "two 0");

    s = 1; t = 0;
    for (i = 0; i < 64; i++) { t = (u8)(buf[i] ^ s); s = (u8)(s + t); }
    Assert(inner(buf, 64) == (u8)(s ^ t), "inner 64");
    Assert(inner(buf, 0) == 1, "inner 0");

    s = 3;
    for (i = 0; i < 64; i += 4) {
        k = buf[i];
        for (j = 0; j < 4; j++) s = (u8)(s + buf[(i + j) & 63] + k);
    }
    Assert(nested(buf, 64) == s, "nested 64");
    Assert(nested(buf, 0) == 3, "nested 0");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Byte accumulator in an index half");
    suite_add_test(test_idxaccum);
    return suite_run();
}
