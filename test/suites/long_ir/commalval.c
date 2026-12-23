/* A parenthesised comma yields its last operand. An lvalue or an
 * assignment in that position is the value, not the address.
 */

#include "test.h"

static int n;

struct Pair { int a; int b; };
static struct Pair gpair;

static int gate(int v);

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
    {
        int k = 7;
        int c = 1;

        y = (c && (k = 3));
        Assert(k == 3 && y == 1, "a taken and stores into the local");
        k = 7;
        c = 0;
        y = (c && (k = 3));
        Assert(k == 7 && y == 0, "a skipped and leaves the local");
        k = 7;
        c = 0;
        y = (c || (k = 3));
        Assert(k == 3 && y == 1, "a taken or stores into the local");
        k = 7;
        c = 1;
        y = (c || (k = 3));
        Assert(k == 7 && y == 1, "a skipped or leaves the local");
        k = 7;
        y = (gate(1) && (k = 3));
        Assert(k == 3 && y == 1, "a call-gated and stores into the local");
        k = 7;
        y = (gate(0) && (k = 3));
        Assert(k == 7 && y == 0, "a false call skips the store");
        k = 7;
        y = ((k = 3) && k);
        Assert(k == 3 && y == 1, "the right of and sees the store");
    }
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

static int gate(int v)
{
    return v;
}

/* The condition is a parameter, so it is not folded to a constant.
 * A literal left operand would make the right operand always run.
 */
static int escape_and(int c)
{
    int k = 7;
    int *p;
    int d = (c && ((p = &k), (*p = 3), 1));

    (void)d;
    return k;
}

static int escape_or(int c)
{
    int k = 7;
    int *p;
    int d = (c || ((p = &k), (*p = 3), 0));

    (void)d;
    return k;
}

static int escape_and_call(int c)
{
    int k = 7;
    int *p;
    int d = (c && ((p = &k), gate(1), (*p = 4), 1));

    (void)d;
    return k;
}

static int escape_compound(int c)
{
    int k = 7;
    int *p;
    int d = (c && ((p = &k), (*p += 3), 1));

    (void)d;
    return k;
}

static int escape_inc(int c)
{
    int k = 7;
    int *p;
    int d = (c && ((p = &k), (*p)++, 1));

    (void)d;
    return k;
}

static int escape_nested(int c)
{
    int k = 7;
    int *p;
    int **pp;
    int d = (c && ((pp = &p), (*pp = &k), (**pp = 3), 1));

    (void)d;
    return k;
}

static int direct_and(int c)
{
    int k = 7;
    int d = (c && (k = 3));

    return k * 10 + d;
}

static int direct_or(int c)
{
    int k = 7;
    int d = (c || (k = 3));

    return k * 10 + d;
}

static int direct_compound(int c)
{
    int k = 7;
    int d = (c && (k += 3));

    (void)d;
    return k;
}

static int direct_inc(int c)
{
    int k = 7;
    int d = (c && (k++));

    (void)d;
    return k;
}

static int direct_left(int c)
{
    int k = 1;
    int d = ((k = 3) && (c ? (k = 4) : 0));

    (void)d;
    return k;
}

static void test_indirect_escape(void)
{
    Assert(escape_and(1) == 3, "a taken and stores through a pointer");
    Assert(escape_and(0) == 7, "a skipped and leaves the pointed-to local");
    Assert(escape_or(0) == 3, "a taken or stores through a pointer");
    Assert(escape_or(1) == 7, "a skipped or leaves the pointed-to local");
    Assert(escape_and_call(1) == 4, "a call-gated and stores through a pointer");
    Assert(escape_and_call(0) == 7, "a false call skips the indirect store");
    Assert(escape_compound(1) == 10, "a taken and adds through a pointer");
    Assert(escape_compound(0) == 7, "a skipped and leaves the added pointee");
    Assert(escape_inc(1) == 8, "a taken and steps through a pointer");
    Assert(escape_inc(0) == 7, "a skipped and leaves the stepped pointee");
    Assert(escape_nested(1) == 3, "a nested pointer in a taken and stores");
    Assert(escape_nested(0) == 7, "a nested pointer in a skipped and leaves the local");
    Assert(direct_and(1) == 31, "an unknown and stores into the local");
    Assert(direct_and(0) == 70, "an unknown and skips the store");
    Assert(direct_or(1) == 71, "an unknown or skips the store");
    Assert(direct_or(0) == 31, "an unknown or stores into the local");
    Assert(direct_compound(1) == 10, "an unknown and adds to the local");
    Assert(direct_compound(0) == 7, "an unknown and skips the add");
    Assert(direct_inc(1) == 8, "an unknown and steps the local");
    Assert(direct_inc(0) == 7, "an unknown and skips the step");
    Assert(direct_left(1) == 4, "the right of and stores when the condition runs");
    Assert(direct_left(0) == 3, "a false arm leaves the stored local");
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
    {
        int k = 7;

        c = 1;
        r = take_pair((c && (k = 3), x));
        Assert(k == 3 && r == 12, "a short-circuit comma operand still copies x");
        k = 7;
        c = 0;
        r = take_pair((c || (k = 3), y));
        Assert(k == 3 && r == 34, "an or operand of a struct comma still copies y");
        c = 1;
        k = 7;
        r = take_pair((c || (k = 3), x));
        Assert(k == 7 && r == 12, "a taken or skips the assignment and copies x");
        k = 7;
        r = take_pair((gate(1) && (k = 3), x));
        Assert(k == 3 && r == 12, "a call-gated and in a struct comma stores");
        k = 7;
        r = take_pair((gate(0) || (k = 3), y));
        Assert(k == 3 && r == 34, "a call-gated or in a struct comma stores");
    }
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
    suite_add_test(test_indirect_escape);
    suite_add_test(test_struct_tail);
    suite_add_test(test_struct_arg);
    suite_add_test(test_struct_cond_arg);
    suite_add_test(test_condition);
    return suite_run();
}
