#include "test.h"

/* A braced wide string on an array of pointers is the first pointer.
   It is not a 16-bit unit image stored as those pointers. */

static int *gpa[2] = { L"AB" };

struct P { int *p[2]; };
struct P gs = { { L"AB" } };
struct P gt = { L"AB" };

static void test_ptrarray(void)
{
    int *pa[2] = { L"AB" };
    struct P ls = { { L"AB" } };
    struct P lt = { L"AB" };

    assertNotEqual(gpa[0], 0);
    assertEqual(gpa[1], 0);
    assertEqual(gpa[0][0], 'A');
    assertEqual(gpa[0][1], 'B');
    assertEqual(gpa[0][2], 0);
    assertNotEqual(pa[0], 0);
    assertEqual(pa[1], 0);
    assertEqual(pa[0][0], 'A');
    assertEqual(pa[0][1], 'B');
    assertNotEqual(gs.p[0], 0);
    assertEqual(gs.p[1], 0);
    assertEqual(gs.p[0][0], 'A');
    assertEqual(gs.p[0][1], 'B');
    assertEqual(gs.p[0][2], 0);
    assertNotEqual(gt.p[0], 0);
    assertEqual(gt.p[1], 0);
    assertEqual(gt.p[0][0], 'A');
    assertNotEqual(ls.p[0], 0);
    assertEqual(ls.p[1], 0);
    assertEqual(ls.p[0][0], 'A');
    assertNotEqual(lt.p[0], 0);
    assertEqual(lt.p[1], 0);
    assertEqual(lt.p[0][0], 'A');
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("Pointer wide strings");
    suite_add_test(test_ptrarray);
    return suite_run();
}
