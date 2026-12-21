#include "test.h"

/* Decimal and fixed operators read HL. A byte add under the cast leaves
   the address high byte there, so 1/256, one half, and 200.5 move.
   Sums 0, 4, 256 and 400. 256 is 200+56. 400 is 200+200. */

static unsigned char ga, gb;
static double dv;
static float fv;

unsigned char dec_scale(void)
{
    return (unsigned char)(0.00390625 * (ga + gb));
}

unsigned char dec_half(void)
{
    return (unsigned char)(0.5 * (ga + gb));
}

unsigned char dec_var(void)
{
    return (unsigned char)(dv * (ga + gb));
}

unsigned char dec_flt(void)
{
    return (unsigned char)(fv * (ga + gb));
}

unsigned char dec_nest(void)
{
    return (unsigned char)(0.5 * (0.5 + (ga + gb)));
}

unsigned char dec_sub(void)
{
    return (unsigned char)(200.5 - (ga + gb));
}

unsigned char dec_sub_hi(void)
{
    return (unsigned char)(400.5 - (ga + gb));
}

unsigned char dec_left_mul(void)
{
    return (unsigned char)((ga + gb) * 0.5);
}

unsigned char dec_left_sub(void)
{
    return (unsigned char)((ga + gb) - 0.5);
}

unsigned char dec_left_add(void)
{
    return (unsigned char)((ga + gb) + 0.5);
}

/* Integer multiply stays a low-byte operation. 2*400 is 800, which is 32. */
unsigned char dec_int(void)
{
    return (unsigned char)(2 * (ga + gb));
}

static void test_decimal(void)
{
    dv = 0.5;
    fv = 0.5f;

    ga = 0;
    gb = 0;
    assertEqual(dec_scale(), 0);
    assertEqual(dec_half(), 0);
    assertEqual(dec_var(), 0);
    assertEqual(dec_flt(), 0);
    assertEqual(dec_nest(), 0);
    assertEqual(dec_sub(), 200);
    assertEqual(dec_left_mul(), 0);
    assertEqual(dec_left_sub(), 0);
    assertEqual(dec_left_add(), 0);
    assertEqual(dec_int(), 0);

    ga = 1;
    gb = 3;
    assertEqual(dec_scale(), 0);
    assertEqual(dec_half(), 2);
    assertEqual(dec_var(), 2);
    assertEqual(dec_flt(), 2);
    assertEqual(dec_nest(), 2);
    assertEqual(dec_sub(), 196);
    assertEqual(dec_left_mul(), 2);
    assertEqual(dec_left_sub(), 3);
    assertEqual(dec_left_add(), 4);
    assertEqual(dec_int(), 8);

    ga = 200;
    gb = 56;
    assertEqual(dec_scale(), 1);
    assertEqual(dec_half(), 128);
    assertEqual(dec_var(), 128);
    assertEqual(dec_flt(), 128);
    assertEqual(dec_nest(), 128);
    assertEqual(dec_sub_hi(), 144);
    assertEqual(dec_left_mul(), 128);
    assertEqual(dec_left_sub(), 255);
    assertEqual(dec_int(), 0);

    ga = 200;
    gb = 200;
    assertEqual(dec_scale(), 1);
    assertEqual(dec_half(), 200);
    assertEqual(dec_var(), 200);
    assertEqual(dec_flt(), 200);
    assertEqual(dec_nest(), 200);
    assertEqual(dec_sub_hi(), 0);
    assertEqual(dec_left_mul(), 200);
    assertEqual(dec_int(), 32);
}

int suite_castdec(void)
{
    suite_setup("Unsigned-char cast decimal");
    suite_add_test(test_decimal);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res;

    (void)argc;
    (void)argv;
    res = suite_castdec();
    exit(res);
}
