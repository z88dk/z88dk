/* A signed long difference whose high byte is 0x80 is negative and
   nonzero. INT_MIN > -1 is false. On Z80 the compare helper used to
   leave Z set, and the conditional jump followed carry into the true
   branch. The value in HL was already 0. */
#include "test.h"
#include <stdint.h>

static volatile int32_t a, b;

static int is_gt(void)
{
    if (a > b)
        return 1;
    return 0;
}

static int is_ge(void)
{
    if (a >= b)
        return 1;
    return 0;
}

static int is_lt(void)
{
    if (a < b)
        return 1;
    return 0;
}

static void test_highbit(void)
{
    a = (int32_t)0x80000000;
    b = -1;
    assertEqual(is_gt(), 0);
    assertEqual(is_ge(), 0);
    assertEqual(is_lt(), 1);
    b = 0;
    assertEqual(is_gt(), 0);
    b = -256;
    assertEqual(is_gt(), 0);
    b = (int32_t)0x80000000;
    assertEqual(is_gt(), 0);
    a = -1;
    b = (int32_t)0x80000000;
    assertEqual(is_gt(), 1);
    a = 1;
    b = 0;
    assertEqual(is_gt(), 1);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("signed long compare of a 0x80 high byte");
    suite_add_test(test_highbit);
    return suite_run();
}
