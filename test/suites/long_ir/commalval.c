/* A parenthesised comma yields its last operand. An lvalue or an
 * assignment in that position is the value, not the address.
 */

#include "test.h"

static int n;

struct Pair { int a; int b; };
static struct Pair gpair;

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

static void test_struct_tail(void)
{
    struct Pair x, y, *p;

    x.a = 1;
    x.b = 2;
    y.a = 0;
    y.b = 0;
    n = 0;
    y = (n = 3, x);
    Assert(n == 3 && y.a == 1 && y.b == 2, "a struct comma tail copies x");
    p = &x;
    y.a = 0;
    y.b = 0;
    y = (n = 4, *p);
    Assert(n == 4 && y.a == 1 && y.b == 2, "a struct comma tail copies *p");
    gpair.a = 8;
    gpair.b = 9;
    y = (n = 5, gpair);
    Assert(n == 5 && y.a == 8 && y.b == 9, "a struct comma tail copies a global");
}

static int take_pair(struct Pair q)
{
    return q.a * 10 + q.b;
}

static void test_struct_arg(void)
{
    struct Pair x, *p;
    int r;

    x.a = 1;
    x.b = 2;
    n = 0;
    r = take_pair((n = 3, x));
    Assert(n == 3 && r == 12, "a struct comma argument copies x");
    p = &x;
    r = take_pair((n = 4, *p));
    Assert(n == 4 && r == 12, "a struct comma argument copies *p");
}

static void test_struct_cond_arg(void)
{
    struct Pair x, y;
    int c;
    int r;

    x.a = 1;
    x.b = 2;
    y.a = 3;
    y.b = 4;
    c = 1;
    r = take_pair(c ? (0, x) : (0, x));
    Assert(r == 12, "a conditional of struct commas copies x");
    c = 0;
    r = take_pair(c ? (0, x) : (0, y));
    Assert(r == 34, "the other arm of a struct comma conditional is copied");
    n = 0;
    r = take_pair(c ? (n = 3, x) : y);
    Assert(n == 0 && r == 34, "an untaken comma arm does not run");
    c = 1;
    r = take_pair(c ? (n = 3, x) : y);
    Assert(n == 3 && r == 12, "one comma arm of a conditional still copies");
    r = take_pair((0, c ? x : y));
    Assert(r == 12, "a comma around a struct conditional copies x");
    c = 0;
    r = take_pair((0, c ? (0, x) : (0, y)));
    Assert(r == 34, "a comma around comma arms copies y");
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
    suite_add_test(test_struct_tail);
    suite_add_test(test_struct_arg);
    suite_add_test(test_struct_cond_arg);
    suite_add_test(test_condition);
    return suite_run();
}
