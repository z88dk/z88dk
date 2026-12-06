/* A large local buffer sits in the frame beside scalars that must keep their
 * values: the slot order puts the scalars nearest sp, the buffer behind them.
 * Buffers of 130 and 300 bytes pass the short sp-relative reach of gbz80,
 * the Rabbits, kc160 and the 8085.
 */
#include "test.h"
#include <string.h>

static int touch(int v) { return v + 1; }

static long fill_sum(unsigned char *p, int n, unsigned char seed)
{
    long s = 0;
    int i;
    for (i = 0; i < n; i++) { p[i] = (unsigned char)(seed + i); s += p[i]; }
    return s;
}

static long mixed(int k)
{
    unsigned char buf[130];
    int a = k, b = k * 2, c = k * 3;
    long total, x = 1000L * k;
    unsigned u = 0x1234u + k;

    total = fill_sum(buf, 130, 5);
    a = touch(a);
    b = touch(b);
    buf[0] = (unsigned char)a;
    buf[129] = (unsigned char)b;
    c += buf[0] + buf[129];
    x += total;
    u ^= (unsigned)(buf[64] << 8);
    return x + a + b + c + (long)u;
}

static long wide(int k)
{
    unsigned char big[300];
    int a = k, b = k + 7;
    long x = 12345L + k;
    unsigned char *p = big;
    int i;

    for (i = 0; i < 300; i++) p[i] = (unsigned char)(i * 3 + k);
    for (i = 0; i < 300; i += 50) x += p[i];
    a = touch(a);
    b = touch(touch(b));
    return x * 3 + a + b + p[299];
}

static void t(void)
{
    long s130 = 0, s;
    int i;
    for (i = 0; i < 130; i++) s130 += (unsigned char)(5 + i);
    /* mixed(k): x = 1000k + s130; a = k+1; b = 2k+1; c = 3k + (k+1) + (2k+1);
       u = (0x1234 + k) ^ (buf[64] << 8), buf[64] = 69 */
    for (i = 0; i < 3; i++) {
        long x = 1000L * i + s130;
        long a = i + 1, b = 2L * i + 1, c = 3L * i + a + b;
        unsigned u = (unsigned)(0x1234u + i) ^ (unsigned)(69u << 8);
        long want = x + a + b + c + (long)u;
        assertEqual(mixed(i) == want, 1);
    }
    for (i = 0; i < 3; i++) {
        long x = 12345L + i;
        int j;
        for (j = 0; j < 300; j += 50) x += (unsigned char)(j * 3 + i);
        s = x * 3 + (i + 1) + (i + 7 + 2) + (unsigned char)(299 * 3 + i);
        assertEqual(wide(i) == s, 1);
    }
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("big frame object");
    suite_add_test(t);
    return suite_run();
}
