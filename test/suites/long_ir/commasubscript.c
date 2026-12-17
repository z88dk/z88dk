/* A subscript is a full expression, so it may use the comma operator: a[i, j] is a[j] with i evaluated first.
 * The subscripts sit outside the Assert arguments: the preprocessor does not protect a comma inside [ ].
 */

#include "test.h"

static int a[4] = { 10, 20, 30, 40 };
static int m[3][3] = { { 1, 2, 3 }, { 4, 5, 6 }, { 7, 8, 9 } };
static char *names[2][2] = { { "aa", "ab" }, { "ba", "bb" } };

static void test_value(void)
{
    int i = 0;
    int *p = a;
    int v1 = a[i, 2];
    int v2 = a[0, 1];
    int v3 = p[i, 3];
    int v4 = a[(i, 1)];

    Assert(v1 == 30, "a[i, 2] is a[2]");
    Assert(v2 == 20, "a[0, 1] is a[1]");
    Assert(v3 == 40, "a pointer subscript with a comma");
    Assert(v4 == 20, "a parenthesised comma still works");
}

static void test_side_effects(void)
{
    int n = 0;
    int v;

    v = a[n++, 3];
    Assert(v == 40 && n == 1, "the left operand is evaluated");
    v = a[n++, n++, 0];
    Assert(v == 10 && n == 3, "every left operand is evaluated, in order");
    a[n = 1, 2] = 77;
    Assert(a[2] == 77 && n == 1, "a comma subscript as an assignment target");
    a[2] = 30;
}

static void test_nested(void)
{
    int k = 1;
    int v1 = m[k, 2][1];
    int v2 = m[2][k, 0];
    int c = names[k][0, 1][1];

    Assert(v1 == 8, "a comma in the first subscript of a table");
    Assert(v2 == 7, "a comma in the second subscript of a table");
    Assert(c == 'b', "a pointer table indexed with a comma");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("comma operator in a subscript");
    suite_add_test(test_value);
    suite_add_test(test_side_effects);
    suite_add_test(test_nested);
    return suite_run();
}
