/* An initialiser leaf that reads the object being initialised sees it zeroed, the leaves stored in list order. */
#include "test.h"
#include <stdlib.h>
struct S { int a; long b; char c[3]; };
static int id(int x){ return x; }
static void t1(void)
{
    int a[2] = { a[1], 1 };
    int b[2] = { 1, b[0] };
    int c[3] = { 5, c[0] + 1, c[1] + c[2] };
    struct S s = { s.b == 0 ? 7 : 8, s.a, { s.a, 2 } };
    int big[16] = { big[15], id(3) };
    assertEqual(a[0], 0); assertEqual(a[1], 1);
    assertEqual(b[1], 1);
    assertEqual(c[1], 6); assertEqual(c[2], 6);
    assertEqual(s.a, 7); assertEqual(s.b, 7); assertEqual(s.c[0], 7); assertEqual(s.c[1], 2);
    assertEqual(big[0], 0); assertEqual(big[1], 3); assertEqual(big[15], 0);
}
int main(int argc, char **argv){ suite_setup("initialiser reading its own object"); suite_add_test(t1); exit(suite_run()); }
