/* K&R parameter declarations carry the same bracket qualifiers. */
#include "test.h"
#include <stdlib.h>

static int kr(a, b)
int a[static 3];
int b[const 2];
{
    return a[0] + a[2] + b[1];
}

void test_cvrkr(void)
{
    int a[3] = { 1, 2, 3 };
    int b[2] = { 4, 5 };

    assertEqual(kr(a, b), 9);
}

int suite_cvrkr(void)
{
    suite_setup("K&R parameter array qualifiers");
    suite_add_test(test_cvrkr);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += suite_cvrkr();
    exit(res);
}
