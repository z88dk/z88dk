/* C99 parameter arrays: [static N] and [const N]. The call returns 9. */
#include "test.h"
#include <stdlib.h>

static int sum(int a[static 3], int b[const 2])
{
    return a[0] + a[2] + b[1];
}

static int corner(int m[static 2][2])
{
    return m[0][0] + m[1][1];
}

static int ordered(int a[const static 3], int b[static volatile 2])
{
    return a[0] + b[1];
}

static int restricted(int a[restrict 2])
{
    return a[0] + a[1];
}

static int via(int (*p)[3])
{
    return (*p)[2];
}

static int compat_def(int *b);
static int compat_def(int b[const 2])
{
    return b[0] + b[1];
}

static int compat_rev(int b[const 2]);
static int compat_rev(int *b)
{
    return b[1];
}

static int element_store(int b[const 2])
{
    b[0] = 4;
    return b[0] + b[1];
}

void test_cvrarray(void)
{
    int a[3] = { 1, 2, 3 };
    int b[2] = { 4, 5 };
    int m[2][2] = { { 1, 2 }, { 3, 4 } };
    int sum9;

    sum9 = sum(a, b);
    assertEqual(sum9, 9);
    assertEqual(sum9 == 9, 1);
    assertEqual(corner(m), 5);
    assertEqual(ordered(a, b), 6);
    assertEqual(restricted(b), 9);
    assertEqual(via(&a), 3);
    assertEqual(compat_def(b), 9);
    assertEqual(compat_rev(b), 5);
    assertEqual(element_store(b), 9);
}

int suite_cvrarray(void)
{
    suite_setup("Parameter array static and const");
    suite_add_test(test_cvrarray);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += suite_cvrarray();
    exit(res);
}
