/* A pointer constant on the left of a comparison is not an integer
   operand. The right-hand 64-bit value is already in the primary.
   The pushed value is the pointer, widened, not the right-hand
   constant (the mask 63, or whatever const_val the right still
   carries). v64 is volatile so the right is not folded. */
#include "test.h"

static volatile unsigned long long v64;

static int cmp_mask(void)
{
    return (void *)0x1000 == (v64 & 63ull);
}

static int cmp_plain(void)
{
    return (void *)0x1000 == v64;
}

static int cmp_div(void)
{
    return (void *)0x20 == (v64 / 3ull);
}

static void test_ptrcmp64(void)
{
    v64 = 63ull;
    assertEqual(cmp_mask(), 0);
    v64 = 0x103full;
    assertEqual(cmp_mask(), 0);
    v64 = 0x1000ull;
    assertEqual(cmp_mask(), 0);
    v64 = 0ull;
    assertEqual(cmp_mask(), 0);

    v64 = 0x1000ull;
    assertEqual(cmp_plain(), 1);
    v64 = 63ull;
    assertEqual(cmp_plain(), 0);
    v64 = 0ull;
    assertEqual(cmp_plain(), 0);

    v64 = 96ull;
    assertEqual(cmp_div(), 1);
    v64 = 3ull;
    assertEqual(cmp_div(), 0);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("pointer constant against a 64-bit value");
    suite_add_test(test_ptrcmp64);
    return suite_run();
}
