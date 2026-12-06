/* A loop index read only by its exit test and its step, starting at 0 and
 * stepping by 1, counts a copy of the bound down to zero (ir_opt_countdown).
 * Every shape here is checked against a reference loop whose index is
 * volatile, which is never transformed. The loops that must NOT be transformed
 * are in as well: an index used in the body or after the loop, a bound written
 * in the loop, a step of 2, a start other than 0.
 */
#include "test.h"

#define NI __attribute__((noinline))

NI static int  c_int(int n)          { int i, s = 0; for (i = 0; i < n; i++) s += 3; return s; }
NI static int  r_int(int n)          { volatile int i; int s = 0; for (i = 0; i < n; i++) s += 3; return s; }
NI static unsigned c_uns(unsigned n) { unsigned i, s = 0; for (i = 0; i < n; i++) s += 5; return s; }
NI static unsigned r_uns(unsigned n) { volatile unsigned i; unsigned s = 0; for (i = 0; i < n; i++) s += 5; return s; }
NI static int  c_uchar(unsigned char n) { unsigned char i; int s = 0; for (i = 0; i < n; i++) s += 2; return s; }
NI static int  r_uchar(unsigned char n) { volatile unsigned char i; int s = 0; for (i = 0; i < n; i++) s += 2; return s; }
NI static int  c_schar(signed char n)   { signed char i; int s = 0; for (i = 0; i < n; i++) s += 2; return s; }
NI static int  r_schar(signed char n)   { volatile signed char i; int s = 0; for (i = 0; i < n; i++) s += 2; return s; }
NI static int  c_const(void)         { int i, s = 0; for (i = 0; i < 7; i++) s += 3; return s; }
NI static int  c_break(int n)        { int i, s = 0; for (i = 0; i < n; i++) { if (s > 50) break; s += 7; } return s; }
NI static int  r_break(int n)        { volatile int i; int s = 0; for (i = 0; i < n; i++) { if (s > 50) break; s += 7; } return s; }
NI static int  c_cont(int n)         { int i, s = 0; for (i = 0; i < n; i++) { if (s & 1) { s += 3; continue; } s += 5; } return s; }
NI static int  r_cont(int n)         { volatile int i; int s = 0; for (i = 0; i < n; i++) { if (s & 1) { s += 3; continue; } s += 5; } return s; }
NI static int  c_nest(int n, int m)  { int i, j, s = 0; for (i = 0; i < n; i++) for (j = 0; j < m; j++) s++; return s; }
NI static int  r_nest(int n, int m)  { volatile int i, j; int s = 0; for (i = 0; i < n; i++) for (j = 0; j < m; j++) s++; return s; }

/* not transformed */
NI static int  n_after(int n)        { int i; for (i = 0; i < n; i++) ; return i; }
NI static int  n_body(int n)         { int i, s = 0; for (i = 0; i < n; i++) s += i; return s; }
NI static int  n_wbound(int n)       { int i, s = 0; for (i = 0; i < n; i++) { n--; s++; } return s; }
NI static int  n_step2(int n)        { int i, s = 0; for (i = 0; i < n; i += 2) s++; return s; }
NI static int  n_start2(int n)       { int i, s = 0; for (i = 2; i < n; i++) s++; return s; }

static void test_signed(void)
{
    int n;
    for (n = -5; n <= 40; n++) Assert(c_int(n) == r_int(n), "signed int bound");
    Assert(c_int(300) == 900, "signed 300");
    Assert(c_int(-32768) == 0, "signed min");
}

static void test_unsigned(void)
{
    unsigned n;
    for (n = 0; n <= 40; n++) Assert(c_uns(n) == r_uns(n), "unsigned bound");
    Assert(c_uns(40000u) == (unsigned)(40000u * 5u), "unsigned 40000");
}

static void test_bytes(void)
{
    int n;
    for (n = 0; n <= 255; n += 5) Assert(c_uchar((unsigned char)n) == r_uchar((unsigned char)n), "uchar");
    for (n = -128; n <= 127; n += 3) Assert(c_schar((signed char)n) == r_schar((signed char)n), "schar");
}

static void test_shapes(void)
{
    int n, m;
    Assert(c_const() == 21, "constant bound");
    for (n = -3; n <= 30; n++) {
        Assert(c_break(n) == r_break(n), "break");
        Assert(c_cont(n) == r_cont(n), "continue");
    }
    for (n = -2; n <= 6; n++)
        for (m = -2; m <= 6; m++) Assert(c_nest(n, m) == r_nest(n, m), "nested");
}

static void test_not_transformed(void)
{
    int n;
    for (n = -3; n <= 12; n++) {
        Assert(n_after(n) == (n > 0 ? n : 0), "index used after the loop");
        Assert(n_body(n) == (n > 0 ? n * (n - 1) / 2 : 0), "index used in the body");
        Assert(n_wbound(n) == (n > 0 ? (n + 1) / 2 : 0), "bound written in the loop");
        Assert(n_step2(n) == (n > 0 ? (n + 1) / 2 : 0), "step of 2");
        Assert(n_start2(n) == (n > 2 ? n - 2 : 0), "start at 2");
    }
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("count a loop index down to zero");
    suite_add_test(test_signed);
    suite_add_test(test_unsigned);
    suite_add_test(test_bytes);
    suite_add_test(test_shapes);
    suite_add_test(test_not_transformed);
    return suite_run();
}
