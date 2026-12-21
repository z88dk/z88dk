/* An automatic aggregate may initialise a leaf from a global (C99 6.7.9). */
#include "test.h"
#include <stdlib.h>

int g = 9;
long gl = 100000L;
int h[3] = { 4, 5, 6 };
struct S { int a; int b; } gs = { 7, 8 };
int *gp = &g;
char gc = 'x';

struct T { int x; long y; char c; };

static void test_global_leaf(void)
{
    int a[2] = { g, 1 };
    int b[2] = { 1, g + 1 };
    struct T t = { g, gl, gc };
    int c[3] = { h[1], h[2], gs.b };
    int d[2] = { *gp, gs.a };
    int *e[2] = { &g, &h[1] };

    assertEqual(a[0], 9);
    assertEqual(a[1], 1);
    assertEqual(b[0], 1);
    assertEqual(b[1], 10);
    assertEqual(t.x, 9);
    assertEqual(t.y == 100000L, 1);
    assertEqual(t.c, 'x');
    assertEqual(c[0], 5);
    assertEqual(c[1], 6);
    assertEqual(c[2], 8);
    assertEqual(d[0], 9);
    assertEqual(d[1], 7);
    assertEqual(*e[0], 9);
    assertEqual(*e[1], 5);
}

/* The value read is the one at the point of the declaration. */
static void test_read_time(void)
{
    int before[1];

    g = 20;
    {
        int a[1] = { g };

        before[0] = a[0];
    }
    assertEqual(before[0], 20);
    g = 9;
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("global leaf in an automatic initialiser");
    suite_add_test(test_global_leaf);
    suite_add_test(test_read_time);
    exit(suite_run());
}
