/* sccz80-only leaves. 80cc rejects a global non-pointer scalar used as
   an aggregate leaf. GNU ranges are covered here too. */
#include "test.h"

static int id(int x)
{
    return x;
}

int g = 9;

/* The object is zeroed, then stored in list order. a[1] is still 0
   when it is read for a[0]. */
static void test_order(void)
{
    int a[2] = { a[1], 1 };
    int b[2] = { 1, b[0] };

    assertEqual(a[0], 0);
    assertEqual(a[1], 1);
    assertEqual(b[0], 1);
    assertEqual(b[1], 1);
}

static void test_global(void)
{
    int ga[1] = { g };

    assertEqual(ga[0], 9);
}

static void test_range(void)
{
    int v = id(7);
    int hole[4] = { [1 ... 3] = v };
    int later[3] = { [0 ... 1] = 4, v };
    int all[3] = { [0 ... 2] = v };

    assertEqual(hole[0], 0);
    assertEqual(hole[1], 7);
    assertEqual(hole[2], 7);
    assertEqual(hole[3], 7);
    assertEqual(later[0], 4);
    assertEqual(later[1], 4);
    assertEqual(later[2], 7);
    assertEqual(all[0], 7);
    assertEqual(all[1], 7);
    assertEqual(all[2], 7);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Non-constant initialiser leaves");
    suite_add_test(test_order);
    suite_add_test(test_global);
    suite_add_test(test_range);
    return suite_run();
}
