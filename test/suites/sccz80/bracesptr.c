/* C90: a braced pointer to a struct is one expression. File scope and
   static take it. 80cc still crashes on this form, so the suite builds
   this file for sccz80 only. */
#include "test.h"

struct S { int x; };

struct S gs = { 3 };
struct S *gsp = { &gs };
static struct S fs = { 4 };
static struct S *fsp = { &fs };

static void test_pointer(void)
{
    struct S a = { 6 };
    struct S *lp = { &a };

    assertEqual(gsp->x, 3);
    assertEqual(fsp->x, 4);
    assertEqual(lp->x, 6);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Braced struct pointer");
    suite_add_test(test_pointer);
    return suite_run();
}
