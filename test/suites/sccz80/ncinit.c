/* Known-size automatic aggregates. A scalar leaf may be a run-time
   expression. The constant image is kept when every leaf is constant.
   Captain's probe, verbatim:
       int v = id(3);
       int a[2] = { v, v + 1 };
       struct { int p, q; } s = { id(5), v };
       return a[1] == 4 && s.p == 5 && s.q == 3;
*/
#include "test.h"

static int id(int x)
{
    return x;
}

int probe(void)
{
    int v = id(3);
    int a[2] = { v, v + 1 };
    struct {
        int p, q;
    } s = { id(5), v };
    return a[1] == 4 && s.p == 5 && s.q == 3;
}

static void test_probe(void)
{
    int v = id(3);
    int a[2] = { v, v + 1 };
    int w = 9;

    assertEqual(probe(), 1);
    assertEqual(a[0], 3);
    assertEqual(a[1], 4);
    assertEqual(v, 3);
    assertEqual(w, 9);
}

static void test_shapes(void)
{
    int v = id(3);
    int mixed[2] = { 1, v };
    int shortl[4] = { v };
    int call[1] = { id(3) };
    struct { struct { int a; } inner; int b; } nest = { { v }, 1 };
    struct { int p, q; } des = { .q = v, .p = 5 };
    char ch = 65;
    char ca[2] = { ch, 'x' };
    int con[2] = { 1, 2 };
    struct { int x; } arr[2] = { { v }, { 4 } };
    int braced[2] = { { v }, { v + 1 } };

    assertEqual(mixed[0], 1);
    assertEqual(mixed[1], 3);
    assertEqual(shortl[0], 3);
    assertEqual(shortl[1], 0);
    assertEqual(shortl[2], 0);
    assertEqual(shortl[3], 0);
    assertEqual(call[0], 3);
    assertEqual(nest.inner.a, 3);
    assertEqual(nest.b, 1);
    assertEqual(des.p, 5);
    assertEqual(des.q, 3);
    assertEqual(ca[0], 65);
    assertEqual(ca[1], 'x');
    assertEqual(con[0], 1);
    assertEqual(con[1], 2);
    assertEqual(arr[0].x, 3);
    assertEqual(arr[1].x, 4);
    assertEqual(braced[0], 3);
    assertEqual(braced[1], 4);
}

/* A leaf may start with a literal, an operator, sizeof, parentheses,
   or a string. */
static void test_ops(void)
{
    int v = id(3);
    int *ip = &v;
    char *cp = "ab";
    int lit[2] = { 1 + v, 2 };
    int neg[2] = { -v, 2 };
    int notv[2] = { !v, 2 };
    int star[2] = { *ip, v };
    int paren[2] = { (1 + v), 2 };
    int castu[2] = { (int)-v, 2 };
    int castp[2] = { (int)(1 + v), 2 };
    int sz[2] = { sizeof(int) + v, 2 };
    char *sp[2] = { "ab" + 1, cp };
    int bumped;

    v = id(3);
    {
        int inc[2] = { ++v, 2 };

        bumped = inc[0];
    }

    assertEqual(lit[0], 4);
    assertEqual(lit[1], 2);
    assertEqual(neg[0], -3);
    assertEqual(neg[1], 2);
    assertEqual(notv[0], 0);
    assertEqual(notv[1], 2);
    assertEqual(star[0], 3);
    assertEqual(star[1], 3);
    assertEqual(paren[0], 4);
    assertEqual(paren[1], 2);
    assertEqual(castu[0], -3);
    assertEqual(castu[1], 2);
    assertEqual(castp[0], 4);
    assertEqual(castp[1], 2);
    assertEqual(sz[0], (int)sizeof(int) + 3);
    assertEqual(sz[1], 2);
    assertEqual(sp[0][0], 'b');
    assertEqual(sp[1][0], 'a');
    assertEqual(bumped, 4);
    assertEqual(v, 4);
}

/* An enumerator is a constant leaf. A leaf that starts with one and
   then uses a run-time value is still one expression, in either order.
   (E3) + v is the same leaf with the enumerator in parentheses. */
enum { E3 = 3 };

static void test_enum_leaf(void)
{
    int v = id(4);
    int lead[2] = { E3 + v, 2 };
    int trail[2] = { v + E3, 2 };
    int unary[2] = { -E3 + v, 2 };
    int paren[2] = { (E3) + v, 2 };
    int con[2] = { E3, E3 + 1 };

    assertEqual(lead[0], 7);
    assertEqual(lead[1], 2);
    assertEqual(trail[0], 7);
    assertEqual(trail[1], 2);
    assertEqual(unary[0], 1);
    assertEqual(unary[1], 2);
    assertEqual(paren[0], 7);
    assertEqual(paren[1], 2);
    assertEqual(con[0], 3);
    assertEqual(con[1], 4);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Non-constant automatic initialisers");
    suite_add_test(test_probe);
    suite_add_test(test_shapes);
    suite_add_test(test_ops);
    suite_add_test(test_enum_leaf);
    return suite_run();
}
