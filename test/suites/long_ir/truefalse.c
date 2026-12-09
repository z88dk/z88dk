/* [C23] true and false are keywords of type bool (6.4.4.6); they work in constant expressions, case labels and sizeof. */
#include "test.h"
int arr[true + 2];
static int sw(int x) { switch (x) { case true: return 10; case false: return 20; default: return 30; } }
static void t(void)
{
    bool b = true;
    int i = false;
    Assert(sizeof(arr) / sizeof(arr[0]) == 3, "array size from true");
    Assert(true + true == 2, "arithmetic");
    Assert(-true == -1, "negation");
    Assert(!false && !!true, "logic");
    Assert((true ? 5 : 6) == 5, "ternary");
    Assert(b == true && i == false, "assign");
    Assert(sw(1) == 10 && sw(0) == 20 && sw(2) == 30, "case labels");
    Assert(_Generic(true, bool: 1, default: 0), "type bool");
    Assert(_Generic(false, bool: 1, default: 0), "type bool false");
    Assert((true << 3) == 8, "shift");
    Assert(sizeof(true) == 1, "sizeof");
}
int main(int argc, char *argv[]) { (void)argc; (void)argv; suite_setup("C23 true and false are bool"); suite_add_test(t); return suite_run(); }
