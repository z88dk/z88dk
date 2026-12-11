/* sizeof of an expression, not only of a type or a lone identifier: its operand is parsed for its type and
 * never evaluated, a cast gives the cast type, and a compound literal is sized without running its initialiser.
 */
#include "test.h"

struct S { int a; char b; };

static int  a;
static long l;
static char c;
static char b[5];
static int  grid[3][4];
static struct S s;
static struct S *p = &s;
static int  calls;

static int bump(void) { return ++calls; }

static void test_expressions(void)
{
    assertEqual(sizeof(a + 1), 2);
    assertEqual(sizeof(1L), 4);
    assertEqual(sizeof(a == 1), 2);
    assertEqual(sizeof(l + a), 4);
    assertEqual(sizeof(&a), 2);
    assertEqual(sizeof(*p), 3);
    assertEqual(sizeof(p->b), 1);
    assertEqual(sizeof(s.b), 1);
    assertEqual(sizeof(b), 5);
    assertEqual(sizeof b, 5);
    assertEqual(sizeof(grid), 24);
    assertEqual(sizeof(grid[1]), 8);
    assertEqual(sizeof(grid[1][2]), 2);
    assertEqual(sizeof(int) * 2, 4);
    assertEqual(sizeof a + 1, 3);
}

static void test_char_promotion(void)
{
    assertEqual(sizeof(c), 1);
    assertEqual(sizeof(c = 1), 1);
    assertEqual(sizeof(c + c), 2);
    assertEqual(sizeof(-c), 2);
    assertEqual(sizeof(~c), 2);
    assertEqual(sizeof(c < 1), 2);
    assertEqual(sizeof(b[1]), 1);
    assertEqual(sizeof(b[1] + b[2]), 2);
    assertEqual(sizeof((char)(c + c)), 1);
    typeof(c + c) promoted = 0;
    assertEqual(sizeof(promoted), 2);
}

static void test_casts(void)
{
    assertEqual(sizeof((char)a), 1);
    assertEqual(sizeof((long)a), 4);
    assertEqual(sizeof((int)c), 2);
    typeof((long)a) wide = 0;
    typeof((char)l) narrow = 0;
    assertEqual(sizeof(wide), 4);
    assertEqual(sizeof(narrow), 1);
}

static void test_unevaluated(void)
{
    calls = 0;
    assertEqual(sizeof(bump()), 2);
    assertEqual(sizeof(calls++), 2);
    assertEqual(sizeof(a = 5), 2);
    assertEqual(calls, 0);
    assertEqual(a, 0);
}

static void test_compound_literals(void)
{
    calls = 0;
    assertEqual(sizeof((int[]){1, 2, 3}), 6);
    assertEqual(sizeof((struct S){1, 2}), 3);
    assertEqual(sizeof((char[3]){0}), 3);
    assertEqual(sizeof((int[]){bump(), bump()}), 4);
    assertEqual(calls, 0);
    /* the same literal outside sizeof still runs */
    int *q = (int[]){bump(), bump()};
    assertEqual(calls, 2);
    assertEqual(q[1], 2);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("sizeof of an expression");
    suite_add_test(test_expressions);
    suite_add_test(test_casts);
    suite_add_test(test_char_promotion);
    suite_add_test(test_unevaluated);
    suite_add_test(test_compound_literals);
    return suite_run();
}
