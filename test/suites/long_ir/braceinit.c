/* A scalar initialised from braces: one value (C99) or none (N2900, C23). `{}` is zero of the type.
 * Covers file scope, a static local and an automatic local; integers, a pointer, a double and a bool.
 * Before, `int g = {5};` crashed the compiler and a local scalar with braces was a syntax error.
 */
#include "test.h"

int g_val = {5};
int g_empty = {};
long g_long = {};
char *g_ptr = {};
static unsigned char g_byte = { 200 };
static double g_dbl = {};
struct point { int x, y; };
struct point g_pt = {};
int g_arr[3] = {};

static int stat_val(void) { static int s = {7}; return ++s; }
static int stat_empty(void) { static int s = {}; return ++s; }

static int locals(int n)
{
    int a = {n + 1};
    int b = {};
    long c = {};
    char *p = {};
    bool t = {};
    struct point q = {};
    int u[2] = {};
    int trailing = { 3, };
    return a + b + (int)c + (p == 0) + t + q.y + u[1] + trailing;
}

static void test_braceinit(void)
{
    assertEqual(g_val, 5);
    assertEqual(g_empty, 0);
    assertEqual(g_long == 0L, 1);
    assertEqual(g_ptr == 0, 1);
    assertEqual(g_byte, 200);
    assertEqual(g_dbl == 0.0, 1);
    assertEqual(g_pt.x + g_pt.y, 0);
    assertEqual(g_arr[2], 0);
    assertEqual(stat_val(), 8);
    assertEqual(stat_val(), 9);
    assertEqual(stat_empty(), 1);
    assertEqual(stat_empty(), 2);
    assertEqual(locals(4), 5 + 0 + 0 + 1 + 0 + 0 + 0 + 3);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("scalar initialised from braces");
    suite_add_test(test_braceinit);
    return suite_run();
}
