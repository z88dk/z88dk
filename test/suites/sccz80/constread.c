/* A const object can be initialised and read. The store is not an assignment. */
#include "test.h"
#include <stdlib.h>

const int g = 4;

static int read_local(void)
{
    const int x = 1;
    const long wide = 3;
    int y;

    y = 2;
    y = x + y;
    return y + (int)wide;
}

static int read_param(const int *p, int *const q, const int a[2])
{
    return *p + *q + a[0] + a[1];
}

void test_const_read(void)
{
    int v = 7;
    const int row[2] = { 8, 9 };
    int y;

    y = read_local();
    assertEqual(y, 6);
    assertEqual(g, 4);
    y = read_param(&g, &v, row);
    assertEqual(y, 4 + 7 + 8 + 9);
}

int suite_constread(void)
{
    suite_setup("Const objects can be read");
    suite_add_test(test_const_read);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += suite_constread();
    exit(res);
}
