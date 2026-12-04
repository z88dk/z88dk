/* A top-tested loop laid out with its test at the bottom must still run the
 * test first, honour continue and break, and leave through the right exit.
 */
#include "test.h"

static int w_count(int n) { int s = 0; while (n > 0) { s += n; n--; } return s; }
static int w_str(const char *p) { int n = 0; while (*p) { n++; p++; } return n; }
static int w_cont(int n) { int s = 0, i = 0; while (i < n) { i++; if (i & 1) continue; s += i; } return s; }
static int w_brk(int n) { int s = 0; while (n > 0) { if (s > 20) break; s += n; n--; } return s * 100 + n; }
static int w_nest(int a, int b) { int s = 0; while (a > 0) { int j = b; while (j > 0) { s++; j--; } a--; } return s; }
static int w_cont2(int n) { int s = 0; while (n) { n--; if (n == 3) continue; if (n == 1) continue; s += n; } return s; }
static int w_and(int n, int m) { int s = 0; while (n > 0 && m > 0) { s++; n--; m -= 2; } return s; }
static int w_long(long n) { int s = 0; while (n > 0L) { s++; n -= 100L; } return s; }
static int w_ptr(int *p, int *e) { int s = 0; while (p != e) { s += *p; p++; } return s; }
static int glob;
static int bump(void) { return glob--; }
static int w_call(int n) { int s = 0; glob = n; while (bump() > 0) s++; return s * 10 + glob + 5; }
static int w_ret(int n) { while (n < 100) { if (n == 50) return n; n += 7; } return -n; }

static void t(void)
{
    int a[5] = { 1, 2, 3, 4, 5 };
    assertEqual(w_count(0), 0);
    assertEqual(w_count(1), 1);
    assertEqual(w_count(10), 55);
    assertEqual(w_count(-3), 0);
    assertEqual(w_str(""), 0);
    assertEqual(w_str("a"), 1);
    assertEqual(w_str("hello"), 5);
    assertEqual(w_cont(0), 0);
    assertEqual(w_cont(9), 20);
    assertEqual(w_brk(0), 0);
    assertEqual(w_brk(3), 600);
    assertEqual(w_brk(10), 2707);
    assertEqual(w_nest(0, 5), 0);
    assertEqual(w_nest(3, 0), 0);
    assertEqual(w_nest(3, 4), 12);
    assertEqual(w_cont2(0), 0);
    assertEqual(w_cont2(6), 11);
    assertEqual(w_and(5, 3), 2);
    assertEqual(w_and(0, 3), 0);
    assertEqual(w_and(3, 100), 3);
    assertEqual(w_long(0L), 0);
    assertEqual(w_long(250L), 3);
    assertEqual(w_ptr(a, a), 0);
    assertEqual(w_ptr(a, a + 5), 15);
    assertEqual(w_call(0), 0 * 10 + (-1) + 5);
    assertEqual(w_call(4), 4 * 10 + (-1) + 5);
    assertEqual(w_ret(0), -105);
    assertEqual(w_ret(1), 50);
    assertEqual(w_ret(100), -100);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("loop rotation");
    suite_add_test(t);
    return suite_run();
}
