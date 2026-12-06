/* A call whose result is unused is dropped when the function has no effect but
 * its result (ADR 0145): ops on values, reads that are not volatile, writes to
 * its own frame, calls to other such functions, and every loop with a way out.
 * The arguments are still evaluated. A function that stores to a global, reads
 * a volatile, calls one that does, or has a loop with no exit keeps its call.
 * The makefile reads the asm: no `call _pd_*`, and each `ip_*` still called.
 */
#include "test.h"

volatile int vol;
volatile int never;
int cnt;
int gdata = 5;

#define NI __attribute__((noinline))
#define FIB(name) NI int name(int n) \
    { int i, a = 0, b = 1, c; for (i = 0; i < n; i++) { c = b; b = a; a += c; } return a; }
#define RD(name)  NI int name(int x) { return gdata + x * 3; }
#define LNG(name) NI long name(long x) { return x * 3 + 1; }

/* pd_*: only ever called with the result unused; pf_*: the same bodies, result used */
FIB(pd_fib)  FIB(pf_fib)
RD(pd_rd)    RD(pf_rd)
LNG(pd_long) LNG(pf_long)
NI static int pf_sq(int x) { return x * x + gdata; }
NI int pd_chain(int x) { return pf_fib(x) + pf_sq(x); }
NI int pf_chain(int x) { return pf_fib(x) + pf_sq(x); }
NI void pd_void(int x) { int t = x + 1; (void)t; }

__attribute__((noinline)) int ip_st(int x) { cnt += x; return x; }
__attribute__((noinline)) int ip_vol(int x) { return vol + x; }
__attribute__((noinline)) int ip_call(int x) { return ip_st(x); }
__attribute__((noinline)) int ip_forever(int x) { for (;;) x++; }
__attribute__((noinline)) int ip_ptr(int *p) { *p = 7; return 1; }

static void discard(void)
{
    int i = 0, k = 0;

    pd_fib(10);
    pd_rd(2);
    pd_chain(6);
    pd_long(5L);
    pd_void(3);
    pd_fib(i++);                 /* the argument's effect stays */
    pd_rd(i++ + k++);
    pd_fib(++i);
    cnt += i * 100 + k;          /* 3 * 100 + 1 */
    ip_st(4);
    ip_vol(1);
    ip_call(5);
    if (never) ip_forever(1);
    ip_ptr(&k);
    cnt += k;                    /* k is 7 after ip_ptr */
}

static void test_discard(void)
{
    cnt = 0;
    discard();
    Assert(cnt == 4 + 5 + 301 + 7, "calls with effects ran, pure ones did not break anything");
}

static void test_used(void)
{
    Assert(pf_fib(10) == 55, "used result");
    Assert(pf_chain(6) == 8 + 36 + 5, "chain, used");
    Assert(pf_long(5L) == 16L, "long, used");
    Assert(pf_rd(2) == 11, "read, used");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("calls to pure functions with an unused result");
    suite_add_test(test_discard);
    suite_add_test(test_used);
    return suite_run();
}
