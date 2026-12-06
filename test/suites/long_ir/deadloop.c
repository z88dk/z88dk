/* A loop that computes nothing is removed (ir_opt_dead_loops, C11 6.8.5p6): every
 * op only computes a value, nothing it defines is used after it, and the exit is a
 * conditional branch. A loop that stores, calls, reads memory (a spin on a flag),
 * touches a volatile, or whose value is used afterwards stays. The functions
 * named dead_* must have no branch left; those named kept_* must keep theirs.
 * The makefile reads the asm; the run checks that the kept loops still ran.
 */
#include "test.h"

#define NI __attribute__((noinline))

volatile int vsink;
int gcount;
int garr[8];
volatile int stop_flag;

NI static void touch(void) { gcount++; }

/* removed */
NI int dead_empty(int n)         { int i; for (i = 0; i < n; i++) ; return 7; }
NI int dead_nested(int n, int m) { int i, j; for (i = 0; i < n; i++) for (j = 0; j < m; j++) ; return 8; }
NI int dead_sum(int n)           { int i, s = 0; for (i = 0; i < n; i++) s += i * 3; return 9; }
NI int dead_const(void)          { int i; for (i = 0; i < 1000; i++) ; return 10; }
NI int dead_while(unsigned n)    { while (n) n--; return 11; }
/* a constant-trip nest, as in main: the loops, their guard and the constant go */
NI int dead_nest_const(void)     { int i, j; for (i = 0; i < 1000; i++) for (j = 0; j < 20; j++) ; return 12; }

/* kept */
NI int kept_used(int n)          { int i; for (i = 0; i < n; i++) ; return i; }
NI int kept_sum(int n)           { int i, s = 0; for (i = 0; i < n; i++) s += i; return s; }
NI int kept_store(int n)         { int i; for (i = 0; i < n; i++) gcount++; return 1; }
NI int kept_array(int n)         { int i; for (i = 0; i < n && i < 8; i++) garr[i] = i; return 2; }
NI int kept_call(int n)          { int i; for (i = 0; i < n; i++) touch(); return 3; }
NI int kept_volatile(int n)      { volatile int i; for (i = 0; i < n; i++) ; return i; }
NI int kept_vsink(int n)         { int i; for (i = 0; i < n; i++) vsink = i; return 4; }
NI int kept_spin(void)           { int k = 0; while (!stop_flag) k++; return k; }

static void test_dead(void)
{
    Assert(dead_empty(100) == 7, "dead_empty");
    Assert(dead_empty(-3) == 7, "dead_empty negative");
    Assert(dead_nested(30, 40) == 8, "dead_nested");
    Assert(dead_sum(50) == 9, "dead_sum");
    Assert(dead_const() == 10, "dead_const");
    Assert(dead_while(500) == 11, "dead_while");
    Assert(dead_nest_const() == 12, "dead_nest_const");
}

static void test_kept(void)
{
    int n;
    for (n = -2; n <= 9; n++) {
        Assert(kept_used(n) == (n > 0 ? n : 0), "kept_used");
        Assert(kept_sum(n) == (n > 0 ? n * (n - 1) / 2 : 0), "kept_sum");
        Assert(kept_volatile(n) == (n > 0 ? n : 0), "kept_volatile");
    }
    gcount = 0; kept_store(25);
    Assert(gcount == 25, "kept_store ran");
    gcount = 0; kept_call(11);
    Assert(gcount == 11, "kept_call ran");
    garr[3] = 0; kept_array(6);
    Assert(garr[3] == 3 && garr[5] == 5, "kept_array ran");
    vsink = -1; kept_vsink(5);
    Assert(vsink == 4, "kept_vsink ran");
    stop_flag = 1;
    Assert(kept_spin() == 0, "kept_spin");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("loops that compute nothing");
    suite_add_test(test_dead);
    suite_add_test(test_kept);
    return suite_run();
}
