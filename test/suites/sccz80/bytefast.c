/*
 * Narrow byte arithmetic in sccz80.
 *
 * Two unsigned chars promote to zero-extended ints, so ^, | and & can run
 * on the low byte and the high byte stays zero. The same holds for a right
 * shift of an unsigned char by a small constant. Small constant multiplies
 * use a shift-add chain where the CPU has no 16x16 multiply.
 *
 * The signed-char cases must stay on the 16-bit paths: a negative operand
 * has 0xff in its high byte, so a low-byte-only result would be wrong.
 * Every value is read from a table so the compiler cannot fold it.
 */
#include "test.h"
#include <stdlib.h>

static const unsigned char ua[8] = { 0x00, 0x01, 0x0f, 0x55, 0x7f, 0x80, 0xaa, 0xff };
static const unsigned char ub[8] = { 0x00, 0x80, 0xf0, 0xaa, 0x55, 0x01, 0x33, 0x7f };
static const signed char   sa[4] = { -1, -2, -128, 1 };
static const signed char   sb[4] = {  1, -3,  127, 2 };
static const int           sv[4] = { 123, 100, 7, -5 };
static const int           mc[4] = { 27, 11, 200, 255 };

void test_uchar_bitwise(void)
{
    int i;

    for (i = 0; i < 8; i++) {
        unsigned char a = ua[i];
        unsigned char b = ub[i];

        assertEqual(a ^ a, 0);
        assertEqual(a ^ 0, a);
        assertEqual(a | 0, a);
        assertEqual(a & 0xff, a);
        /* The low byte is the whole result, so these identities must hold
           with the high byte zero as well. */
        assertEqual((a ^ b) ^ b, a);
        assertEqual((a | b) & a, a);
        assertEqual((a | b) & b, b);
        assertEqual((a & b) | a, a);
        assertEqual((a & b) | b, b);
    }

    {
        unsigned char a = 0xf0, b = 0x0f;

        assertEqual(a ^ b, 0xff);
        assertEqual(a | b, 0xff);
        assertEqual(a & b, 0x00);
        assertEqual((unsigned int)a ^ 0x100, 0x1f0);
    }
}

void test_uchar_compound(void)
{
    unsigned char q;

    q = 0x5a; q ^= 0x0f; assertEqual(q, 0x55);
    q = 0x5a; q |= 0x80; assertEqual(q, 0xda);
    q = 0x5a; q &= 0x0f; assertEqual(q, 0x0a);
    q = 0xf0; q >>= 7;   assertEqual(q, 0x01);
}

void test_uchar_shift(void)
{
    int i;

    for (i = 0; i < 8; i++) {
        unsigned char a = ua[i];

        assertEqual((int)(a >> 0), (int)a);
        assertEqual((int)(a >> 1), (int)a / 2);
        assertEqual((int)(a >> 3), (int)a / 8);
        assertEqual((int)(a >> 7), (int)a / 128);
    }
}

void test_schar_bitwise(void)
{
    int i;

    for (i = 0; i < 4; i++) {
        signed char a = sa[i];
        signed char b = sb[i];

        /* A negative char has 0xff in the high byte of its promoted int. */
        assertEqual(a ^ b, (int)a ^ (int)b);
        assertEqual(a | b, (int)a | (int)b);
        assertEqual(a & b, (int)a & (int)b);
    }

    {
        signed char a = -1, b = 1;

        assertEqual(a ^ b, -2);
        assertEqual(a | b, -1);
        assertEqual(a & b, 1);
    }
}

void test_const_multiply(void)
{
    int i, j, k;

    /* Repeated addition is an independent 16-bit path, and every product
       here fits a signed int. */
    for (i = 0; i < 4; i++) {
        int x = sv[i];

        for (j = 0; j < 4; j++) {
            int c = mc[j];
            int ref = 0;

            for (k = 0; k < c; k++)
                ref += x;
            assertEqual(x * c, ref);
        }
    }
}

void test_const_multiply_literal(void)
{
    int i, k;

    /* A literal multiplier reaches the shift-add chain; the runtime `c`
       above does not. */
    for (i = 0; i < 4; i++) {
        int x = sv[i];
        int ref;

        ref = 0; for (k = 0; k < 27;  k++) ref += x; assertEqual(x * 27,  ref);
        ref = 0; for (k = 0; k < 11;  k++) ref += x; assertEqual(x * 11,  ref);
        ref = 0; for (k = 0; k < 13;  k++) ref += x; assertEqual(x * 13,  ref);
        ref = 0; for (k = 0; k < 200; k++) ref += x; assertEqual(x * 200, ref);
    }
}

int suite_bytefast(void)
{
    suite_setup("Narrow byte arithmetic");

    suite_add_test(test_uchar_bitwise);
    suite_add_test(test_uchar_compound);
    suite_add_test(test_uchar_shift);
    suite_add_test(test_schar_bitwise);
    suite_add_test(test_const_multiply);
    suite_add_test(test_const_multiply_literal);

    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += suite_bytefast();
    exit(res);
}
