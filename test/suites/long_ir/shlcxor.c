/* "Shift by one, then xor a constant if the bit that fell out was set" (a CRC step, GF(2^n)
 * doubling, a Galois LFSR), in both directions and at every width, written the two usual ways:
 * if/else and a ternary. The compiler turns the pair of arms into one shift followed by a
 * branch on the carry. Each result is checked against a reference that shifts first and tests
 * the bit afterwards, which is not that shape.
 */
#include "test.h"

#define NI __attribute__((noinline))

/* ---- 8 bit ---- */
NI static unsigned char l8(unsigned char x)
{
    if (x & 0x80) x = (unsigned char)(x << 1) ^ 0x1D; else x <<= 1;
    return x;
}
NI static unsigned char r8(unsigned char x)
{
    if (x & 1) x = (unsigned char)(x >> 1) ^ 0xB8; else x >>= 1;
    return x;
}
NI static unsigned char l8ref(unsigned char x, unsigned char k)
{
    unsigned int v = (unsigned int)x << 1;
    if (v & 0x100) v ^= k;
    return (unsigned char)v;
}
NI static unsigned char r8ref(unsigned char x, unsigned char k)
{
    unsigned int v = x, c = v & 1;
    v >>= 1;
    if (c) v ^= k;
    return (unsigned char)v;
}

/* ---- 16 bit ---- */
NI static unsigned int l16(unsigned int x)
{
    if (x & 0x8000) x = (unsigned int)(x << 1) ^ 0x1021; else x <<= 1;
    return x;
}
NI static unsigned int r16(unsigned int x)
{
    if (x & 1) x = (x >> 1) ^ 0xA001; else x >>= 1;
    return x;
}
/* a constant with a zero low byte, and one with a zero high byte */
NI static unsigned int l16hi(unsigned int x)
{
    if (x & 0x8000) x = (unsigned int)(x << 1) ^ 0x4C00; else x <<= 1;
    return x;
}
NI static unsigned int r16lo(unsigned int x)
{
    if (x & 1) x = (x >> 1) ^ 0x00B4; else x >>= 1;
    return x;
}
NI static unsigned int l16ref(unsigned int x, unsigned int k)
{
    unsigned long v = (unsigned long)x << 1;
    if (v & 0x10000UL) v ^= k;
    return (unsigned int)v;
}
NI static unsigned int r16ref(unsigned int x, unsigned int k)
{
    unsigned long v = x, c = v & 1;
    v >>= 1;
    if (c) v ^= k;
    return (unsigned int)v;
}

/* ---- 32 bit ---- */
NI static unsigned long l32(unsigned long x)
{
    if (x & 0x80000000UL) x = (x << 1) ^ 0x04C11DB7UL; else x <<= 1;
    return x;
}
NI static unsigned long r32(unsigned long x)
{
    return (x & 1UL) ? ((x >> 1) ^ 0xEDB88320UL) : (x >> 1);
}
NI static unsigned long l32ref(unsigned long x, unsigned long k)
{
    unsigned int hi = (unsigned int)(x >> 16), lo = (unsigned int)x;
    int c = (hi & 0x8000) != 0;
    hi = (unsigned int)((hi << 1) | (lo >> 15));
    lo = (unsigned int)(lo << 1);
    if (c) { hi ^= (unsigned int)(k >> 16); lo ^= (unsigned int)k; }
    return ((unsigned long)hi << 16) | lo;
}
NI static unsigned long r32ref(unsigned long x, unsigned long k)
{
    unsigned int hi = (unsigned int)(x >> 16), lo = (unsigned int)x;
    int c = (lo & 1) != 0;
    lo = (unsigned int)((lo >> 1) | (hi << 15));
    hi = (unsigned int)(hi >> 1);
    if (c) { hi ^= (unsigned int)(k >> 16); lo ^= (unsigned int)k; }
    return ((unsigned long)hi << 16) | lo;
}

/* the source is still wanted afterwards, and the result goes to another variable */
NI static unsigned int keep16(unsigned int x)
{
    unsigned int y;
    if (x & 0x8000) y = (unsigned int)(x << 1) ^ 0x1021; else y = x << 1;
    return y + (x & 0xFF);
}

/* ---- the same step as an expression: the shifted-out bit times the constant ---- */
NI static unsigned char xt8(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * 0x1b));
}
NI static unsigned int xt16(unsigned int x)
{
    return (unsigned int)((x << 1) ^ (((x >> 15) & 1) * 0x1021));
}
NI static unsigned long xr32(unsigned long x)
{
    return (x >> 1) ^ ((x & 1UL) * 0xEDB88320UL);
}
/* one bit off: the wrong bit selects the constant, so this must NOT become the step */
NI static unsigned char xt8bad(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 6) & 1) * 0x1b));
}
NI static unsigned char xt8badref(unsigned char x)
{
    unsigned int v = (unsigned int)x << 1;
    if (x & 0x40) v ^= 0x1b;
    return (unsigned char)v;
}

/* ---- in a loop, as a CRC ---- */
NI static unsigned char crc8(const unsigned char *p, unsigned int n)
{
    unsigned char c = 0, i;
    while (n--) {
        c ^= *p++;
        for (i = 0; i < 8; i++) {
            if (c & 0x80) c = (unsigned char)(c << 1) ^ 0x07; else c <<= 1;
        }
    }
    return c;
}
NI static unsigned char crc8ref(const unsigned char *p, unsigned int n)
{
    unsigned char c = 0, i;
    while (n--) {
        c ^= *p++;
        for (i = 0; i < 8; i++) c = l8ref(c, 0x07);
    }
    return c;
}
NI static unsigned long crc32r(const unsigned char *p, unsigned int n)
{
    unsigned long c = 0xFFFFFFFFUL;
    unsigned char i;
    while (n--) {
        c ^= *p++;
        for (i = 0; i < 8; i++) c = (c & 1UL) ? ((c >> 1) ^ 0xEDB88320UL) : (c >> 1);
    }
    return c ^ 0xFFFFFFFFUL;
}
NI static unsigned long crc32rref(const unsigned char *p, unsigned int n)
{
    unsigned long c = 0xFFFFFFFFUL;
    unsigned char i;
    while (n--) {
        c ^= *p++;
        for (i = 0; i < 8; i++) c = r32ref(c, 0xEDB88320UL);
    }
    return c ^ 0xFFFFFFFFUL;
}

static unsigned char buf[37];

static void test_8(void)
{
    unsigned int i;
    for (i = 0; i < 256; i++) {
        Assert(l8((unsigned char)i) == l8ref((unsigned char)i, 0x1D), "left byte");
        Assert(r8((unsigned char)i) == r8ref((unsigned char)i, 0xB8), "right byte");
    }
}

static void test_expr(void)
{
    unsigned int i;
    unsigned long j, x = 0x2545F491UL;
    for (i = 0; i < 256; i++) {
        Assert(xt8((unsigned char)i) == l8ref((unsigned char)i, 0x1b), "xtime");
        Assert(xt8bad((unsigned char)i) == xt8badref((unsigned char)i), "wrong bit is not the step");
    }
    for (j = 0; j < 65536UL; j += 509) Assert(xt16((unsigned int)j) == l16ref((unsigned int)j, 0x1021), "word expression");
    for (i = 0; i < 100; i++) {
        Assert(xr32(x) == r32ref(x, 0xEDB88320UL), "right long expression");
        x = x * 1664525UL + 1013904223UL;
    }
}

static void test_16(void)
{
    unsigned long i;
    for (i = 0; i < 65536UL; i += 251) {
        unsigned int x = (unsigned int)i;
        Assert(l16(x) == l16ref(x, 0x1021), "left word");
        Assert(r16(x) == r16ref(x, 0xA001), "right word");
        Assert(l16hi(x) == l16ref(x, 0x4C00), "left word, constant with a zero low byte");
        Assert(r16lo(x) == r16ref(x, 0x00B4), "right word, constant with a zero high byte");
        Assert(keep16(x) == (unsigned int)(l16ref(x, 0x1021) + (x & 0xFF)), "source kept");
    }
    Assert(l16(0x8000) == 0x1021 && l16(0x7FFF) == 0xFFFE, "word edges, left");
    Assert(r16(1) == 0xA001 && r16(0xFFFE) == 0x7FFF, "word edges, right");
}

static void test_32(void)
{
    unsigned long x = 0x9E3779B9UL;
    unsigned int i;
    for (i = 0; i < 300; i++) {
        Assert(l32(x) == l32ref(x, 0x04C11DB7UL), "left long");
        Assert(r32(x) == r32ref(x, 0xEDB88320UL), "right long");
        x = x * 1664525UL + 1013904223UL;
    }
    Assert(l32(0x80000000UL) == 0x04C11DB7UL, "long left edge");
    Assert(r32(1UL) == 0xEDB88320UL, "long right edge");
    Assert(l32(0) == 0 && r32(0) == 0, "zero");
}

static void test_loops(void)
{
    unsigned int i, n;
    for (i = 0; i < sizeof buf; i++) buf[i] = (unsigned char)(i * 29u + 3u);
    for (n = 0; n <= sizeof buf; n += 6) {
        Assert(crc8(buf, n) == crc8ref(buf, n), "crc8 loop");
        Assert(crc32r(buf, n) == crc32rref(buf, n), "reflected crc32 loop");
    }
    Assert(crc32r((const unsigned char *)"123456789", 9) == 0xCBF43926UL, "CRC-32 check value");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("shift then xor on the bit shifted out");
    suite_add_test(test_8);
    suite_add_test(test_expr);
    suite_add_test(test_16);
    suite_add_test(test_32);
    suite_add_test(test_loops);
    return suite_run();
}
