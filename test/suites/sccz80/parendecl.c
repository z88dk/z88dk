/* Parentheses around a declarator name are not a function. */
#include "test.h"
#include <stdlib.h>

static int first(int (a)[3])
{
    return a[0];
}

static int (add1)(int x)
{
    return x + 1;
}

static int psum(int (a)[static 3], int (b)[const 2])
{
    return a[0] + a[2] + b[1];
}

void test_parendecl(void)
{
    int a[3] = { 1, 2, 3 };
    int b[2] = { 4, 5 };

    assertEqual(first(a), 1);
    assertEqual(add1(4), 5);
    assertEqual(psum(a, b), 9);
}

int suite_parendecl(void)
{
    suite_setup("Parentheses around a declarator name");
    suite_add_test(test_parendecl);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += suite_parendecl();
    exit(res);
}
