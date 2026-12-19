/* GNU designated range initialisers with run-time values. */
#include "test.h"
#include <stdlib.h>

struct S { int a; int b; };

static int id(int x)
{
    return x;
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

static void test_range_aggregate(void)
{
    int v = id(3);
    struct S s[3] = { [0 ... 2] = { v, 1 } };
    struct S t[3] = { [1 ... 2] = { .b = v } };
    int m[2][2] = { [0 ... 1] = { v, v + 1 } };

    assertEqual(s[0].a, 3);
    assertEqual(s[2].a, 3);
    assertEqual(s[1].b, 1);
    assertEqual(t[0].a, 0);
    assertEqual(t[1].b, 3);
    assertEqual(t[2].b, 3);
    assertEqual(m[0][1], 4);
    assertEqual(m[1][0], 3);
}

static void test_range_constant(void)
{
    int a[5] = { [1 ... 3] = 9 };

    assertEqual(a[0], 0);
    assertEqual(a[1], 9);
    assertEqual(a[3], 9);
    assertEqual(a[4], 0);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("GNU range initialisers");
    suite_add_test(test_range);
    suite_add_test(test_range_aggregate);
    suite_add_test(test_range_constant);
    exit(suite_run());
}
