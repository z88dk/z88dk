/* A parenthesised comma yields its last operand. An lvalue or an
 * assignment in that position is the value, not the address.
 */

#include "test.h"

static int n;

static void test_lvalue_tail(void)
{
    int y;

    n = 0;
    y = (n = 5, n);
    Assert(y == 5 && n == 5, "(n = 5, n) is 5");
    y = (n = 5, (n));
    Assert(y == 5, "(n = 5, (n)) is 5");
    y = (n = 7, n + 0);
    Assert(y == 7, "a computed tail is the value");
}

static void test_side_effect(void)
{
    int y;

    n = 1;
    y = (n = 4, 9);
    Assert(y == 9 && n == 4, "a constant tail keeps the assignment");
}

static void test_condition(void)
{
    int y = 0;

    n = 0;
    if ((n = 3, n))
        y = 1;
    Assert(y == 1 && n == 3, "a comma condition sees the lvalue");
    y = 0;
    if ((n = 0, n))
        y = 1;
    Assert(y == 0 && n == 0, "a zero lvalue tail is false");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("comma lvalue tail");
    suite_add_test(test_lvalue_tail);
    suite_add_test(test_side_effect);
    suite_add_test(test_condition);
    return suite_run();
}
