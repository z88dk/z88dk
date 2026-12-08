/* C2y _Countof: the number of elements of an array, as a constant. */
#include "test.h"

struct S { int a[5]; char name[9]; struct S *next; int m[2][4]; };

static int g[11];
static struct S s;
static struct S *ps = &s;
static char buf[_Countof(g) * 2];          /* a constant expression */

static void test_countof(void)
{
    int a[7];
    int m[2][3];
    unsigned char big[300];

    Assert(_Countof(a) == 7, "local array");
    Assert(_Countof(m) == 2, "outer dimension");
    Assert(_Countof(m[0]) == 3, "inner dimension");
    Assert(_Countof(m[1]) == 3, "inner dimension, index 1");
    Assert(_Countof(big) == 300, "more than a byte");
    Assert(_Countof(g) == 11, "global array");
    Assert(_Countof(buf) == 22, "size from _Countof");
    Assert(_Countof(int[6]) == 6, "type name");
    Assert(_Countof(s.a) == 5, "member");
    Assert(_Countof(s.name) == 9, "char member");
    Assert(_Countof(ps->a) == 5, "member through a pointer");
    Assert(_Countof(s.m) == 2 && _Countof(s.m[0]) == 4, "2D member");
    Assert(_Countof a == 7, "no parentheses");
    Assert(_Countof(a) * sizeof(a[0]) == sizeof a, "count times element size");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("_Countof");
    suite_add_test(test_countof);
    return suite_run();
}
