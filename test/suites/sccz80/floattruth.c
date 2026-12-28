#include "test.h"

/* A float as a condition: a value below 1 is true, and a zero is false whatever its sign bit or mantissa holds. */

static double d, e;
static int    c;

static int t_if(void)     { if (d) return 1; return 0; }
static int t_ifnot(void)  { if (!d) return 1; return 0; }
static int t_cond(void)   { return d ? 1 : 0; }
static int t_not(void)    { return !d; }
static int t_notnot(void) { return !!d; }
static int t_and(void)    { return d && c; }
static int t_and2(void)   { return c && d; }
static int t_or(void)     { return d || !c; }
static int t_ifand(void)  { if (d && e) return 1; return 0; }
static int t_ifor(void)   { if (d || e) return 1; return 0; }
static int t_diff(void)   { if (d - e) return 1; return 0; }
static int t_neg(void)    { if (-d) return 1; return 0; }
static int t_store(void)  { double r; if ((r = d)) return 1; return 0; }
static int t_arm(void)    { if (c ? d : e) return 1; return 0; }
static int t_mixed(void)  { if (c ? d : 3 < 2) return 1; return 0; }
static double t_elvis(void) { return d ?: e; }
static int t_elvis2(int x) { int k = 5; double r = d ?: (double)x; return k * 100 + (int)(r * 4); }

static void check(int truth)
{
    c = 1;
    e = 0;
    assertEqual(t_if(), truth);      assertEqual(t_ifnot(), !truth);
    assertEqual(t_cond(), truth);    assertEqual(t_not(), !truth);
    assertEqual(t_notnot(), truth);  assertEqual(t_and(), truth);
    assertEqual(t_and2(), truth);    assertEqual(t_or(), truth);
    assertEqual(t_ifand(), 0);       assertEqual(t_ifor(), truth);
    assertEqual(t_diff(), truth);    assertEqual(t_neg(), truth);
    assertEqual(t_store(), truth);   assertEqual(t_arm(), truth);
    assertEqual(t_mixed(), truth);
    e = 0.25;
    assertEqual(t_ifand(), truth);   assertEqual(t_ifor(), 1);
    c = 0;
    assertEqual(t_and(), 0);         assertEqual(t_or(), 1);
    assertEqual(t_arm(), 1);         assertEqual(t_mixed(), 0);
}

void test_values(void)
{
    d = 0.5;   check(1);
    d = -0.25; check(1);
    d = 1;     check(1);
    d = 256;   check(1);
    d = 65536; check(1);
    d = 0;     check(0);
}

void test_zeros(void)
{
    d = 0;   d = -d;      check(0);
    d = 0.5; d = d - 0.5; check(0);
    d = 1.5; d = d - 1.5; check(0);
    d = 0.7; d = d - d;   check(0);
    d = 0;   d = d * -3;  check(0);
}

void test_loops(void)
{
    int n = 0;

    d = 2; while (d && n < 20) { d = d - 0.5; n++; }
    assertEqual(n, 4);
    d = 2; n = 0; do { n++; d = d - 0.5; } while (d && n < 20);
    assertEqual(n, 4);
    n = 0; for (d = 2; d && n < 20; d = d - 0.25) n++;
    assertEqual(n, 8);
}

void test_elvis(void)
{
    e = 0.25;
    d = 0.5; assertEqual((int)(t_elvis() * 4), 2); assertEqual(t_elvis2(3), 502);
    d = 0;   assertEqual((int)(t_elvis() * 4), 1); assertEqual(t_elvis2(3), 512);
}

int main(int argc, char *argv[])
{
    suite_setup("Float as a condition");
    suite_add_test(test_values);
    suite_add_test(test_zeros);
    suite_add_test(test_loops);
    suite_add_test(test_elvis);
    return suite_run();
}
