/* Extra parentheses round an initialiser, an operand of &, a compound literal or a named constant must not change
 * what the declaration means.
 */

#include "test.h"

struct point { int x, y; };

int g = 7;
int arr[4] = { 10, 20, 30, 40 };
static const int n = 3;

static struct point mk(void)
{
    struct point p;

    p.x = 5;
    p.y = 6;
    return p;
}

static int *sp1 = (&g);
static int *sp2 = ((&g));
static int *sp3 = &(g);
static int *sp4[] = { (&g), &(g), ((&g)) };
static int *sp5 = &(arr[2]);
static int sa = ((n) + 1);
static int sb[] = { (1), ((2)), (n) };
static struct point sq = ((struct point){ 1, 2 });
static struct point sr = { (3), ((n)) };

static void test_static_pointers(void)
{
    Assert(*sp1 == 7 && *sp2 == 7 && *sp3 == 7, "&g in parentheses in a static initialiser");
    Assert(sp4[0] == &g && sp4[1] == &g && sp4[2] == &g, "&g in parentheses in a static list");
    Assert(*sp5 == 30, "&(arr[2]) in a static initialiser");
}

static void test_static_values(void)
{
    Assert(sa == 4, "a parenthesised constant in a static initialiser");
    Assert(sb[0] == 1 && sb[1] == 2 && sb[2] == 3, "parenthesised constants in a static list");
    Assert(sq.x == 1 && sq.y == 2, "a parenthesised compound literal as a static initialiser");
    Assert(sr.x == 3 && sr.y == 3, "parenthesised members of a static struct");
}

static void test_struct_init(void)
{
    struct point a = { 1, 2 };
    struct point b = (a);
    struct point c = (mk());
    struct point *pa = &a;
    struct point d = (*pa);
    struct point e = ((struct point){ 8, 9 });
    struct point f = { (a.x), (a.y) };

    Assert(b.x == 1 && b.y == 2, "struct initialised from a parenthesised object");
    Assert(c.x == 5 && c.y == 6, "struct initialised from a parenthesised call");
    Assert(d.x == 1 && d.y == 2, "struct initialised from a parenthesised dereference");
    Assert(e.x == 8 && e.y == 9, "struct initialised from a parenthesised compound literal");
    Assert(f.x == 1 && f.y == 2, "parenthesised members of a local struct");
}

static void test_address_of(void)
{
    int *p = (&g);
    const int *q = &(n);
    const int *r = &((n));
    int *s = &(arr)[1];

    Assert(*p == 7, "(&g) in a local initialiser");
    Assert(*q == 3 && *r == 3, "&(n) is the address of a constant object");
    Assert(*s == 20, "&(arr)[1]");
}

static void test_constants(void)
{
    int a[(n)];
    int b[((n)) + 1];

    Assert(sizeof a == 3 * sizeof(int), "a parenthesised constant sizes an array");
    Assert(sizeof b == 4 * sizeof(int), "a doubly parenthesised constant sizes an array");

    switch ( 3 ) {
    case (n): Assert(1, "a parenthesised constant labels a case"); break;
    default:  Assert(0, "a parenthesised constant labels a case"); break;
    }
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("extra parentheses");
    suite_add_test(test_static_pointers);
    suite_add_test(test_static_values);
    suite_add_test(test_struct_init);
    suite_add_test(test_address_of);
    suite_add_test(test_constants);
    return suite_run();
}
