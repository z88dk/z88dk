/* A store into _Bool is 0 or 1, including when the right-hand side
 * is bool arithmetic such as b + 1.
 */

#include "test.h"

static void test_assign(void)
{
    _Bool b = 1;

    b = b + 1;
    Assert(b == 1, "b = b + 1 stores 1");
    b = 0;
    b = b + 1;
    Assert(b == 1, "b = 0 + 1 stores 1");
    b = b + 0;
    Assert(b == 1, "b = b + 0 stores 1");
    b = 2;
    Assert(b == 1, "b = 2 stores 1");
    b = 0;
    Assert(b == 0, "b = 0 stores 0");
}

static void test_init(void)
{
    _Bool b = 1;
    _Bool c = b + 1;
    _Bool d = 3;
    _Bool e = 0;

    Assert(c == 1, "init from b + 1 is 1");
    Assert(d == 1, "init from 3 is 1");
    Assert(e == 0, "init from 0 is 0");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("bool store normalisation");
    suite_add_test(test_assign);
    suite_add_test(test_init);
    return suite_run();
}
