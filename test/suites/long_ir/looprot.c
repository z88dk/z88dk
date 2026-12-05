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
static int e_true(void) { int i = 0, s = 0; while (i < 8) { s += i; i += 3; } return s * 100 + i; }
static int e_false(void) { int i = 10, s = 5; while (i < 8) { s++; i++; } return s * 100 + i; }
static int e_byte(void) { unsigned char i = 250; int s = 0; while (i < 255) { s++; i++; } return s * 1000 + i; }
static int e_neg(void) { int i = -5, s = 0; while (i < 0) { s += 2; i++; } return s * 100 + i; }
static int e_ule(unsigned *p) { unsigned i = 0, s = 0; while (i <= 3) { s += p[i]; i++; } return (int)s; }
static int e_brk(int *a) { int i = 0; while (i < 4) { if (a[i] == 3) break; i++; } return i; }
static int e_cont(void) { int i = 0, s = 0; while (i < 6) { i++; if (i == 2) continue; s += i; } return s; }
static int e_long(void) { long i = 0; int s = 0; while (i < 300L) { s++; i += 100L; } return s; }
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
    {
        unsigned u[4] = { 1, 2, 3, 4 };
        assertEqual(e_true(), 900 + 9);
        assertEqual(e_false(), 500 + 10);
        assertEqual(e_byte(), 5255);
        assertEqual(e_neg(), 1000 + 0);
        assertEqual(e_ule(u), 10);
        assertEqual(e_brk(a), 2);
        assertEqual(e_cont(), 19);
        assertEqual(e_long(), 3);
    }
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("loop rotation");
    suite_add_test(t);
    return suite_run();
}
