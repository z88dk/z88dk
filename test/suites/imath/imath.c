/* 32-bit integer divide/modulo: self-verifying, no golden values.
 *
 * Every case asserts the division identity  q*d + r == n  with  r < d, which
 * holds for any correct implementation, so the same source is a valid gate on
 * every CPU and needs no reference table. Cases are chosen to cover the shapes
 * a divide core dispatches on:
 *
 *   - 16-bit divisors, which the 8085/8080/gbz80 cores take on a register-only
 *     fast path (l_long_div_0.asm div16) and the z80 fast-math family dispatches
 *     to l_fast_divu_32_32x16. This is the common case in C: a long divided by
 *     an int or a small constant.
 *   - divisors either side of 0x8000, where the running remainder needs a 17th
 *     bit and the trial subtraction becomes unconditional.
 *   - genuine 32-bit divisors, powers of two, and 1 / 0xFFFFFFFF boundaries.
 *   - signed division in all four sign combinations.
 *
 * Values come from a runtime LCG and from runtime-written globals so nothing
 * can be constant-folded into the answer.
 */
#include "test.h"
#include <stdlib.h>
#include <string.h>

static unsigned long g_n, g_d;

static void check_u(unsigned long n, unsigned long d)
{
    unsigned long q, r;
    g_n = n; g_d = d;                 /* via memory: no folding */
    q = g_n / g_d;
    r = g_n % g_d;
    Assert(q * d + r == n, "q*d + r == n");
    Assert(r < d, "remainder < divisor");
}

static void check_s(long n, long d)
{
    long q, r;
    q = n / d;
    r = n % d;
    Assert(q * d + r == n, "signed q*d + r == n");
}

void test_div_16bit_divisor(void)
{
    unsigned long n = 0x12345678UL;
    unsigned int i;
    unsigned long d = 1UL;
    for (i = 0; i < 120; i++) {
        n = n * 1103515245UL + 12345UL;
        d = (d * 40503UL + 7UL) & 0xFFFFUL;
        if (d == 0) d = 1;
        check_u(n, d);
    }
    check_u(0xFFFFFFFFUL, 0xFFFFUL);
    check_u(0xFFFFFFFFUL, 1UL);
    check_u(0UL, 0xFFFFUL);
    check_u(0x10000UL, 0x10000UL - 1UL);
}

void test_div_remainder_17th_bit(void)
{
    unsigned long d;
    unsigned int i;
    /* divisors > 0x8000 make 2*r + bit exceed 16 bits */
    for (d = 0x7FFDUL; d <= 0x8003UL; d++)
        for (i = 0; i < 12; i++)
            check_u(0xFFFFFFFFUL - (unsigned long)i * 0x01010101UL, d);
    check_u(0xFFFFFFFFUL, 0x8000UL);
    check_u(0x80000000UL, 0x8000UL);
}

void test_div_32bit_divisor(void)
{
    check_u(0xFFFFFFFFUL, 0xFFFFFFFFUL);
    check_u(0xFFFFFFFFUL, 0x80000000UL);
    check_u(0xFFFFFFFEUL, 0x7FFFFFFFUL);
    check_u(0x12345678UL, 0x00010001UL);
    check_u(0xDEADBEEFUL, 0x00123456UL);
    check_u(1UL, 0xFFFFFFFFUL);
    check_u(0x10000UL, 0x10000UL);
    check_u(0x10001UL, 0x10000UL);
}

void test_div_powers_of_two(void)
{
    unsigned long d;
    for (d = 1UL; d <= 0x10000UL; d <<= 1) {
        check_u(0xFFFFFFFFUL, d);
        check_u(0x89ABCDEFUL, d);
    }
}

void test_div_signed(void)
{
    check_s(12345L, 7L);
    check_s(-12345L, 7L);
    check_s(12345L, -7L);
    check_s(-12345L, -7L);
    check_s(2000000000L, 65535L);
    check_s(-2000000000L, 65535L);
    check_s(2000000000L, -65535L);
    check_s(-2000000000L, -65535L);
    check_s(0L, -3L);
    check_s(-1L, 1L);
}

/* 32-bit by 8-bit divisor (the ultoa / printf %lu path) and the leading-zero
   shapes of the 32/16 divide: every 8-bit divisor against dividends of each
   byte length, and unsigned decimal conversion against a digit reference
   built by repeated subtraction. */
void test_div_8bit_divisor(void)
{
    static const unsigned long ns[] = {
        0UL, 1UL, 9UL, 10UL, 255UL, 256UL, 0xFFFFUL, 0x10000UL, 0xFFFFFFUL,
        0x1000000UL, 0x12345678UL, 0x7FFFFFFFUL, 0x80000000UL, 0xFFFFFFFFUL
    };
    unsigned int i;
    unsigned long d;
    for (d = 1; d < 256; d++)
        for (i = 0; i < (unsigned int)(sizeof ns / sizeof ns[0]); i++)
            check_u(ns[i], d);
}

#ifndef NO_ULTOA
static void ref_decimal(char *out, unsigned long n)
{
    static const unsigned long p10[] = {
        1000000000UL, 100000000UL, 10000000UL, 1000000UL, 100000UL,
        10000UL, 1000UL, 100UL, 10UL, 1UL
    };
    unsigned char i, started = 0;
    for (i = 0; i < 10; i++) {
        char c = '0';
        while (n >= p10[i]) { n -= p10[i]; c++; }
        if (c != '0' || started || i == 9) { *out++ = c; started = 1; }
    }
    *out = 0;
}

#endif

#ifndef NO_ULTOA
void test_ultoa(void)
{
    char got[16], want[16];
    unsigned long n = 0x1234567UL;
    unsigned int i;
    static const unsigned long edges[] = {
        0UL, 9UL, 10UL, 99UL, 100UL, 65535UL, 65536UL, 999999UL, 1000000UL,
        2147483647UL, 2147483648UL, 4294967295UL
    };
    for (i = 0; i < sizeof edges / sizeof edges[0]; i++) {
        g_n = edges[i];
        ultoa(g_n, got, 10);
        ref_decimal(want, edges[i]);
        Assert(strcmp(got, want) == 0, "ultoa edge");
    }
    for (i = 0; i < 100; i++) {
        n = n * 1103515245UL + 12345UL;
        g_n = n >> (i & 15);
        ultoa(g_n, got, 10);
        ref_decimal(want, n >> (i & 15));
        Assert(strcmp(got, want) == 0, "ultoa random");
    }
}
#endif

/* 16-bit integer multiply: drive l_mulu_16_16x16 / the 8-bit shortcut,
   including the leading-zero-skip path of l_small_mul_16_16x16 on Z80. */
static volatile unsigned int m16_a, m16_b;

static unsigned int mul_ref(unsigned int a, unsigned int b)
{
    unsigned int r = 0;
    unsigned char i;
    for (i = 0; i < 16; i++) {
        if (b & 1u) r += a;
        a <<= 1;
        b >>= 1;
    }
    return r;
}

static void check_mul16(unsigned int a, unsigned int b)
{
    unsigned int want = mul_ref(a, b);
    m16_a = a; m16_b = b;
    Assert((unsigned int)(m16_a * m16_b) == want, "16-bit product");
}

void test_mul16(void)
{
    static const unsigned int edges[] = {
        0, 1, 2, 3, 4, 7, 8, 15, 16, 31, 32, 63, 64, 127, 128, 129, 170, 255,
        256, 257, 511, 512, 0x1234, 0x7FFF, 0x8000, 0x8001, 0xAAAA, 0xFEFF, 0xFFFF
    };
    unsigned int i, j, a;
    unsigned int n = (unsigned int)(sizeof edges / sizeof edges[0]);

    /* Every 8-bit multiplier value against a full-width multiplicand, in both
       operand orders so each CPU's 8-bit fast path is exercised. */
    for (a = 0; a < 256; a++) {
        check_mul16(a, 0xFFFFu);
        check_mul16(0xFFFFu, a);
    }
    for (i = 0; i < n; i++)
        for (j = 0; j < n; j++)
            check_mul16(edges[i], edges[j]);
    a = 0xACE1u;
    for (i = 0; i < 128; i++) {
        unsigned int b;
        a = (a * 25173u + 13849u) & 0xFFFFu;
        b = (a * 40503u + 12345u) & 0xFFFFu;
        check_mul16(a, b);
    }
}

/* 32-bit integer multiply: drive l_mulu_32_32x32's operand choice and
   byte-sized loop count, the uint16_t demotion, and the 8-bit leading-zero
   skip of l_small_mul_32_16x16 on Z80, in both operand orders. */
static volatile unsigned long m32_a, m32_b;
static volatile unsigned int m32_x, m32_y;

static unsigned long mul32_ref(unsigned long a, unsigned long b)
{
    unsigned long r = 0;
    unsigned char i;
    for (i = 0; i < 32; i++) {
        if (b & 1u) r += a;
        a <<= 1;
        b >>= 1;
    }
    return r;
}

static void check_mul32(unsigned long a, unsigned long b)
{
    unsigned long want = mul32_ref(a, b);
    m32_a = a; m32_b = b;
    Assert(m32_a * m32_b == want, "32-bit product");
    m32_a = b; m32_b = a;
    Assert(m32_a * m32_b == want, "32-bit product, swapped");
}

static void check_mul32w(unsigned int a, unsigned int b)
{
    m32_x = a; m32_y = b;
    Assert((unsigned long)m32_x * m32_y == mul32_ref(a, b), "16x16 widening product");
}

void test_mul32(void)
{
    static const unsigned long edges[] = {
        0, 1, 2, 3, 15, 128, 255, 256, 257, 0x1234, 0xFFFF, 0x10000, 0x10001,
        0x123456, 0xFFFFFF, 0x1000000, 0x12345678, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF
    };
    unsigned int i, j;
    unsigned int n = (unsigned int)(sizeof edges / sizeof edges[0]);
    unsigned long a;

    for (i = 0; i < n; i++)
        for (j = 0; j < n; j++)
            check_mul32(edges[i], edges[j]);
    /* Every 8-bit multiplier against wide multiplicands of each byte length. */
    for (i = 0; i < 256; i++) {
        check_mul32(i, 0xFFFFu);
        check_mul32(i, 0xFEDCBAu);
        check_mul32(i, 0xFEDCBA98u);
        check_mul32w(i, 0xFFFFu);
        check_mul32w(0xFFFFu, i);
        check_mul32w(i, 0x1234u);
    }
    a = 0xACE1u;
    for (i = 0; i < 128; i++) {
        unsigned long b;
        a = a * 1103515245u + 12345u;
        b = a * 69069u + 1u;
        check_mul32(a, b);
        check_mul32(a >> 8, b >> 16);
        check_mul32(a >> 24, b);
        check_mul32w((unsigned int)a, (unsigned int)b);
    }
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("integer divide and multiply");
    suite_add_test(test_div_16bit_divisor);
    suite_add_test(test_div_remainder_17th_bit);
    suite_add_test(test_div_32bit_divisor);
    suite_add_test(test_div_powers_of_two);
    suite_add_test(test_div_signed);
    suite_add_test(test_div_8bit_divisor);
#ifndef NO_ULTOA
    suite_add_test(test_ultoa);
#endif
    suite_add_test(test_mul16);
    suite_add_test(test_mul32);
    return suite_run();
}
