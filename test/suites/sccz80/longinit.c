/* A runtime-leaf initialiser longer than the store budget: the object is zeroed in one block
   and only the leaves with a value are stored. */
#include "test.h"
#include <stdlib.h>

struct P { int x; int y; };

static int id(int x)
{
    return x;
}

static void test_long_array(void)
{
    int a[200] = { id(3), 0, id(5), [150] = id(9), [199] = 1 };
    int i, sum = 0;

    assertEqual(a[0], 3);
    assertEqual(a[1], 0);
    assertEqual(a[2], 5);
    assertEqual(a[150], 9);
    assertEqual(a[199], 1);
    for (i = 0; i < 200; i++)
        sum += a[i];
    assertEqual(sum, 18);
}

static void test_long_structs(void)
{
    struct P p[100] = { { id(1), 2 }, [99] = { 3, id(4) } };

    assertEqual(p[0].x, 1);
    assertEqual(p[0].y, 2);
    assertEqual(p[1].x, 0);
    assertEqual(p[50].y, 0);
    assertEqual(p[99].x, 3);
    assertEqual(p[99].y, 4);
}

static void test_long_self(void)
{
    int a[150] = { id(1), a[1] + 2, a[149] + 7 };

    assertEqual(a[0], 1);
    assertEqual(a[1], 2);
    assertEqual(a[2], 7);
    assertEqual(a[149], 0);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("long runtime initialiser");
    suite_add_test(test_long_array);
    suite_add_test(test_long_structs);
    suite_add_test(test_long_self);
    exit(suite_run());
}
