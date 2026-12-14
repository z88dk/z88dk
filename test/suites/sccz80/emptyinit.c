/* C23 empty initialiser (N2900). `{}` zero-fills the object.
   Captain's probe, verbatim, at file scope:
       int a[3] = {};
       struct point p = {};
       int n = {};
   The same three forms as a static local and as an automatic. */
#include "test.h"

struct point { int x, y; };

int a[3] = {};
struct point p = {};
int n = {};

int probe(void)
{
    return a[0] == 0 && a[1] == 0 && a[2] == 0
        && p.x == 0 && p.y == 0
        && n == 0;
}

static void test_probe(void)
{
    assertEqual(probe(), 1);
}

static void test_static(void)
{
    static int a[3] = {};
    static struct point p = {};
    static int n = {};

    assertEqual(a[0], 0);
    assertEqual(a[1], 0);
    assertEqual(a[2], 0);
    assertEqual(p.x, 0);
    assertEqual(p.y, 0);
    assertEqual(n, 0);
    n = 4;
    assertEqual(n, 4);
}

static void test_auto(void)
{
    int a[3] = {};
    struct point p = {};
    int n = {};
    int spaced = { };
    int wrapped =
        {};
    int guard = 0x1234;

    assertEqual(a[0], 0);
    assertEqual(a[1], 0);
    assertEqual(a[2], 0);
    assertEqual(p.x, 0);
    assertEqual(p.y, 0);
    assertEqual(n, 0);
    assertEqual(spaced, 0);
    assertEqual(wrapped, 0);
    assertEqual(guard, 0x1234);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Empty initialisers");
    suite_add_test(test_probe);
    suite_add_test(test_static);
    suite_add_test(test_auto);
    return suite_run();
}
