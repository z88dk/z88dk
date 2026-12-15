/* C90: a scalar initialiser is one expression, optionally in braces.
   File scope and static stay constant expressions. An automatic may call. */
#include "test.h"

static int id(int x)
{
    return x;
}

int g = { 7 };
static int gs = { 8 };
int *gp = { 0 };
int *gq = { &g };

int probe(void)
{
    int n = { 3 };
    int v = { id(3) };
    int w = {
        id(4)
    };
    int t = { 1, };
    static int s = { 9 };
    int *p = { 0 };
    int *q = { &n };

    return g == 7 && gs == 8 && gp == 0 && *gq == 7
        && n == 3 && v == 3 && w == 4 && t == 1 && s == 9
        && p == 0 && *q == 3;
}

static void test_probe(void)
{
    assertEqual(probe(), 1);
}

static void test_assign(void)
{
    int n = { 3 };

    n = 4;
    assertEqual(n, 4);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Braced scalar initialisers");
    suite_add_test(test_probe);
    suite_add_test(test_assign);
    return suite_run();
}
