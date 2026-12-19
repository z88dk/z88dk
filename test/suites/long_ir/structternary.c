/* A conditional whose arms are structures: c ? s1 : s2. Only the chosen arm is evaluated, and the result is copied by
 * whatever consumes it: a return, an initialiser, an assignment, an argument or a member access.
 */

#include "test.h"

struct point { int x, y; };
struct big   { char a; int b; long c; };

static struct point gp = { 100, 200 };
static int calls;

static struct point mk(int x, int y)
{
    struct point p;

    calls++;
    p.x = x;
    p.y = y;
    return p;
}

static struct point pick_return(int c, struct point a, struct point b)
{
    return c ? a : b;
}

static int sum(struct point p)
{
    return p.x + p.y;
}

static struct big pick_big(int c, struct big a, struct big b)
{
    return c ? a : b;
}

static void test_return(void)
{
    struct point a = { 1, 2 };
    struct point b = { 3, 4 };
    struct point r;

    r = pick_return(1, a, b);
    Assert(r.x == 1 && r.y == 2, "return c ? a : b, true arm");
    r = pick_return(0, a, b);
    Assert(r.x == 3 && r.y == 4, "return c ? a : b, false arm");
}

static void test_init_and_assign(void)
{
    struct point a = { 1, 2 };
    struct point b = { 3, 4 };
    struct point t = a.x ? a : b;
    struct point f = !a.x ? a : b;
    struct point s;

    Assert(t.x == 1 && t.y == 2, "initialised from the true arm");
    Assert(f.x == 3 && f.y == 4, "initialised from the false arm");
    s = a.y == 2 ? b : a;
    Assert(s.x == 3 && s.y == 4, "assigned from a conditional");
    s = (a.y == 3 ? b : a);
    Assert(s.x == 1 && s.y == 2, "assigned from a parenthesised conditional");
}

static void test_arms(void)
{
    struct point a = { 1, 2 };
    struct point *pa = &a;
    struct point t;

    t = calls >= 0 ? gp : a;
    Assert(t.x == 100 && t.y == 200, "a global arm");
    t = calls < 0 ? gp : *pa;
    Assert(t.x == 1 && t.y == 2, "a dereferenced arm");
}

static void test_calls(void)
{
    struct point t;

    calls = 0;
    t = calls == 0 ? mk(5, 6) : mk(7, 8);
    Assert(t.x == 5 && t.y == 6, "a call arm");
    Assert(calls == 1, "only the chosen arm is evaluated");
    t = calls == 0 ? mk(5, 6) : mk(7, 8);
    Assert(t.x == 7 && t.y == 8 && calls == 2, "the other call arm");
}

static void test_nested(void)
{
    struct point a = { 1, 2 };
    struct point b = { 3, 4 };
    struct point c = { 5, 6 };
    struct point t;
    int i;

    for ( i = 0; i < 3; i++ ) {
        t = i == 0 ? a : i == 1 ? b : c;
        Assert(t.x == 1 + 2 * i && t.y == 2 + 2 * i, "a nested conditional");
    }
}

static void test_consumers(void)
{
    struct point a = { 1, 2 };
    struct point b = { 30, 40 };
    int k = 1;

    Assert(sum(k ? a : b) == 3, "a conditional as an argument");
    Assert(sum(!k ? a : b) == 70, "a conditional as an argument, false arm");
    Assert((k ? a : b).y == 2, "a member of a conditional");
}

static void test_big(void)
{
    struct big a, b, r;

    a.a = 1; a.b = 200; a.c = 30000L;
    b.a = 2; b.b = 300; b.c = 40000L;
    r = pick_big(1, a, b);
    Assert(r.a == 1 && r.b == 200 && r.c == 30000L, "a seven byte struct, true arm");
    r = pick_big(0, a, b);
    Assert(r.a == 2 && r.b == 300 && r.c == 40000L, "a seven byte struct, false arm");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("struct-valued conditional");
    suite_add_test(test_return);
    suite_add_test(test_init_and_assign);
    suite_add_test(test_arms);
    suite_add_test(test_calls);
    suite_add_test(test_nested);
    suite_add_test(test_consumers);
    suite_add_test(test_big);
    return suite_run();
}
