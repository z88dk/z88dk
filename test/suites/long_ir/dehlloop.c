/* A 32-bit value updated in place across a counted loop (a bit-serial CRC step)
 * lives in DE:HL for the whole loop, not in its frame slot. Every shape is
 * checked against a reference that keeps the value as two 16-bit halves, and a
 * few shapes the register form must NOT take (a call in the body, an exit from
 * the middle of the loop, a second long live across it) are included.
 */
#include "test.h"

#define NI __attribute__((noinline))

#define SHL1(hi, lo) do { (hi) = (unsigned int)(((hi) << 1) | ((lo) >> 15)); (lo) = (unsigned int)((lo) << 1); } while (0)
#define JOIN(hi, lo) (((unsigned long)(hi) << 16) | (lo))

NI static unsigned long crc32_loop(unsigned long x, unsigned char c)
{
    unsigned char i;
    x ^= c;
    for (i = 0; i < 8; i++) {
        x <<= 1;
        if (x & 0x01000000UL)
            x ^= 0x04C11DB7UL;
    }
    return x;
}

NI static unsigned long crc32_ref(unsigned long x, unsigned char c)
{
    unsigned int hi, lo;
    int i;
    hi = (unsigned int)(x >> 16); lo = (unsigned int)x ^ c;
    for (i = 0; i < 8; i++) {
        SHL1(hi, lo);
        if (hi & 0x0100) { hi ^= 0x04C1; lo ^= 0x1DB7; }
    }
    return JOIN(hi, lo);
}

/* the usual table-less CRC-32: test the top bit, then shift (and fold in the polynomial
   on one arm only), so the shift result goes through a temp on that arm */
NI static unsigned long msb_first(unsigned long x, unsigned char c)
{
    unsigned char i;
    x ^= (unsigned long)c << 24;
    for (i = 0; i < 8; i++) {
        if (x & 0x80000000UL)
            x = (x << 1) ^ 0x04C11DB7UL;
        else
            x <<= 1;
    }
    return x;
}

NI static unsigned long msb_first_ref(unsigned long x, unsigned char c)
{
    unsigned int hi, lo;
    int i;
    hi = (unsigned int)(x >> 16) ^ ((unsigned int)c << 8); lo = (unsigned int)x;
    for (i = 0; i < 8; i++) {
        if (hi & 0x8000) { SHL1(hi, lo); hi ^= 0x04C1; lo ^= 0x1DB7; }
        else SHL1(hi, lo);
    }
    return JOIN(hi, lo);
}

/* right shifts: the reflected CRC-32, in both of its usual spellings, and a shift by 3 */
#define SHR1(hi, lo) do { (lo) = (unsigned int)(((lo) >> 1) | ((hi) << 15)); (hi) = (unsigned int)((hi) >> 1); } while (0)

NI static unsigned long refl_arms(unsigned long x, unsigned char c)
{
    unsigned char i;
    x ^= c;
    for (i = 0; i < 8; i++) {
        if (x & 1)
            x = (x >> 1) ^ 0xEDB88320UL;
        else
            x >>= 1;
    }
    return x;
}

NI static unsigned long refl_mask(unsigned long x, unsigned char c)
{
    unsigned char i;
    x ^= c;
    for (i = 0; i < 8; i++)
        x = (x >> 1) ^ (0xEDB88320UL & (0UL - (x & 1)));
    return x;
}

NI static unsigned long refl_ref(unsigned long x, unsigned char c)
{
    unsigned int hi, lo;
    int i;
    hi = (unsigned int)(x >> 16); lo = (unsigned int)x ^ c;
    for (i = 0; i < 8; i++) {
        if (lo & 1) { SHR1(hi, lo); hi ^= 0xEDB8; lo ^= 0x8320; }
        else SHR1(hi, lo);
    }
    return JOIN(hi, lo);
}

NI static unsigned long shr3(unsigned long x)
{
    unsigned char i;
    for (i = 0; i < 5; i++) {
        x >>= 3;
        if (x & 0x00000100UL)
            x |= 0x80000000UL;
    }
    return x;
}

NI static unsigned long shr3_ref(unsigned long x)
{
    unsigned int hi, lo;
    int i;
    hi = (unsigned int)(x >> 16); lo = (unsigned int)x;
    for (i = 0; i < 5; i++) {
        SHR1(hi, lo); SHR1(hi, lo); SHR1(hi, lo);
        if (lo & 0x0100) hi |= 0x8000;
    }
    return JOIN(hi, lo);
}

/* the mask test on a byte with several bits, and an OR step */
NI static unsigned long multibit(unsigned long x)
{
    unsigned char i;
    for (i = 0; i < 6; i++) {
        x <<= 1;
        if (x & 0x00300000UL)
            x |= 0x00000101UL;
        else
            x ^= 0x80000040UL;
    }
    return x;
}

NI static unsigned long multibit_ref(unsigned long x)
{
    unsigned int hi, lo;
    int i;
    hi = (unsigned int)(x >> 16); lo = (unsigned int)x;
    for (i = 0; i < 6; i++) {
        SHL1(hi, lo);
        if (hi & 0x0030) lo |= 0x0101;
        else { hi ^= 0x8000; lo ^= 0x0040; }
    }
    return JOIN(hi, lo);
}

/* the trip count is a parameter, so the loop may run no times at all */
NI static unsigned long counted(unsigned long x, unsigned char n)
{
    unsigned char i;
    for (i = 0; i < n; i++) {
        x <<= 2;
        if (x & 0x80000000UL)
            x ^= 0x00001021UL;
    }
    return x;
}

NI static unsigned long counted_ref(unsigned long x, unsigned char n)
{
    unsigned int hi, lo;
    unsigned char i;
    hi = (unsigned int)(x >> 16); lo = (unsigned int)x;
    for (i = 0; i < n; i++) {
        SHL1(hi, lo); SHL1(hi, lo);
        if (hi & 0x8000) lo ^= 0x1021;
    }
    return JOIN(hi, lo);
}

volatile unsigned int sink;
NI static void touch(unsigned int v) { sink = v; }

/* a call in the body: not a register loop */
NI static unsigned long with_call(unsigned long x)
{
    unsigned char i;
    for (i = 0; i < 5; i++) {
        x <<= 1;
        touch((unsigned int)x);
        if (x & 0x01000000UL)
            x ^= 0x04C11DB7UL;
    }
    return x;
}

/* a leave from the middle of the loop */
NI static unsigned long early_out(unsigned long x)
{
    unsigned char i;
    for (i = 0; i < 16; i++) {
        x <<= 1;
        if (x & 0x40000000UL)
            break;
        x ^= 0x00000003UL;
    }
    return x + i;
}

NI static unsigned long early_out_ref(unsigned long x)
{
    unsigned int hi, lo;
    unsigned char i;
    hi = (unsigned int)(x >> 16); lo = (unsigned int)x;
    for (i = 0; i < 16; i++) {
        SHL1(hi, lo);
        if (hi & 0x4000) break;
        lo ^= 3;
    }
    return (JOIN(hi, lo)) + i;
}

/* two longs live across the loop, only one of them stepped */
NI static unsigned long two_longs(unsigned long x, unsigned long y)
{
    unsigned char i;
    for (i = 0; i < 4; i++) {
        x <<= 1;
        if (x & 0x01000000UL)
            x ^= y;
    }
    return x ^ y;
}

/* a second value, spilled, is stepped by the counter in the same loop: it is read through HL, so the
   long must stay in its slot */
NI static unsigned long acc_counter(unsigned long x, unsigned int *out)
{
    unsigned char i;
    unsigned int s = 0;
    for (i = 0; i < 4; i++) {
        x <<= 1;
        if (x & 0x01000000UL)
            x ^= 0x01102100UL;
        s += i;
    }
    *out = s;
    return x;
}

NI static unsigned long acc_counter_ref(unsigned long x, unsigned int *out)
{
    unsigned int hi, lo;
    int i;
    hi = (unsigned int)(x >> 16); lo = (unsigned int)x;
    for (i = 0; i < 4; i++) {
        SHL1(hi, lo);
        if (hi & 0x0100) { hi ^= 0x0110; lo ^= 0x2100; }
    }
    *out = 6;
    return JOIN(hi, lo);
}

/* a spilled byte stepped by the counter in the same loop: a byte add goes through A with its slot reached
   through HL, which holds the long's low half in the region */
NI static unsigned long acc_byte(unsigned long x, unsigned char *out)
{
    unsigned char i, t = 0;
    for (i = 0; i < 4; i++) {
        x <<= 1;
        if (x & 0x01000000UL)
            x ^= 0x01102100UL;
        t = (unsigned char)(t + i * 3);
    }
    *out = t;
    return x;
}

NI static unsigned long with_call_ref(unsigned long x)
{
    unsigned int hi, lo;
    int i;
    hi = (unsigned int)(x >> 16); lo = (unsigned int)x;
    for (i = 0; i < 5; i++) {
        SHL1(hi, lo);
        if (hi & 0x0100) { hi ^= 0x04C1; lo ^= 0x1DB7; }
    }
    return JOIN(hi, lo);
}

NI static unsigned long two_longs_ref(unsigned long x, unsigned long y)
{
    unsigned int hi, lo;
    int i;
    hi = (unsigned int)(x >> 16); lo = (unsigned int)x;
    for (i = 0; i < 4; i++) {
        SHL1(hi, lo);
        if (hi & 0x0100) { hi ^= (unsigned int)(y >> 16); lo ^= (unsigned int)y; }
    }
    return (JOIN(hi, lo)) ^ y;
}

static void test_crc32(void)
{
    unsigned long x = 0xFFFFFFFFUL;
    unsigned int c;
    unsigned long r = x;
    for (c = 0; c < 40; c++) {
        x = crc32_loop(x, (unsigned char)(c * 7u + 1u));
        r = crc32_ref(r, (unsigned char)(c * 7u + 1u));
        Assert(x == r, "crc32 bit loop against the halves reference");
    }
    Assert(crc32_loop(0, 0) == 0, "zero stays zero");
}

static void test_msb_first(void)
{
    unsigned long x = 0xFFFFFFFFUL, r = 0xFFFFFFFFUL;
    unsigned int c;
    for (c = 0; c < 40; c++) {
        x = msb_first(x, (unsigned char)(c * 11u + 5u));
        r = msb_first_ref(r, (unsigned char)(c * 11u + 5u));
        Assert(x == r, "msb-first crc32, shift through a temp");
    }
}

static void test_right(void)
{
    unsigned long a = 0xFFFFFFFFUL, b = 0xFFFFFFFFUL, r = 0xFFFFFFFFUL, x = 0x9E3779B9UL;
    unsigned int c;
    for (c = 0; c < 40; c++) {
        unsigned char k = (unsigned char)(c * 13u + 7u);
        a = refl_arms(a, k);
        b = refl_mask(b, k);
        r = refl_ref(r, k);
        Assert(a == r, "reflected crc32, test and two arms");
        Assert(b == r, "reflected crc32, mask form");
    }
    Assert(refl_arms(0xFFFFFFFFUL, 0x31) == refl_ref(0xFFFFFFFFUL, 0x31), "single step");
    for (c = 0; c < 30; c++) {
        Assert(shr3(x) == shr3_ref(x), "shift right by three");
        x = x * 1664525UL + 1013904223UL;
    }
}

static void test_multibit(void)
{
    unsigned long x = 0x12345678UL;
    unsigned int k;
    for (k = 0; k < 60; k++) {
        Assert(multibit(x) == multibit_ref(x), "multi-bit mask test and OR step");
        x = x * 1664525UL + 1013904223UL;
    }
}

static void test_counted(void)
{
    unsigned long x = 0xA5C3F00DUL;
    unsigned char n;
    unsigned int k;
    for (k = 0; k < 20; k++) {
        for (n = 0; n < 7; n++)
            Assert(counted(x, n) == counted_ref(x, n), "parameter trip count, including none");
        x = x * 1664525UL + 1013904223UL;
    }
}

static unsigned int s2_unused;

static void test_not_region(void)
{
    unsigned long x = 0x0F0F0F0FUL;
    unsigned int k;
    for (k = 0; k < 20; k++) {
        Assert(early_out(x) == early_out_ref(x), "leave from the middle");
        Assert(with_call(x) == with_call_ref(x), "call in the body");
        Assert(two_longs(x, 0x00FF00FFUL) == two_longs_ref(x, 0x00FF00FFUL), "two longs");
        {
            unsigned int s1 = 0, s2 = 0;
            Assert(acc_counter(x, &s1) == acc_counter_ref(x, &s2) && s1 == s2, "counter also accumulated");
        }
        {
            unsigned char t1 = 0;
            Assert(acc_byte(x, &t1) == acc_counter_ref(x, &s2_unused) && t1 == 18, "byte accumulated from the counter");
        }
        x = x * 1664525UL + 1013904223UL;
    }
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("a long held in DE:HL across a loop");
    suite_add_test(test_crc32);
    suite_add_test(test_msb_first);
    suite_add_test(test_right);
    suite_add_test(test_multibit);
    suite_add_test(test_counted);
    suite_add_test(test_not_region);
    return suite_run();
}
