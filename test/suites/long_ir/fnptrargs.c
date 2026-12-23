/* Calls through a function pointer: the arguments are pushed as they are produced and the target is
   computed last. Checks the order and value of the arguments for both stack conventions, a signed
   char widened by sign, a long, a target chosen by a conditional (which ends the block the pushes
   share), a target that is itself a call, and calls nested in the arguments. */
#include "test.h"

typedef int (*fsm3)(int, int, int) __smallc;
typedef int (*fstd3)(int, int, int) __stdc;
typedef int (*fint1)(int);
typedef long (*flong)(long, int);

static int sm3(int a, int b, int c) __smallc { return a * 100 + b * 10 + c; }
static int std3(int a, int b, int c) __stdc { return a * 100 + b * 10 + c; }
static int ident(int x)              { return x; }
static int plus1(int x)              { return x + 1; }
static int twice(int x)              { return x * 2; }
static long lmix(long a, int b)      { return a * 10 + b; }
static int get5(void)                { return 5; }
static int g(int x)                  { return x + 100; }

static fint1 pick(int k)             { return k ? twice : plus1; }

volatile int vsel;

static void test_order(void)
{
    fsm3 f = sm3;
    fstd3 h = std3;
    int a = 1, b = 2, c = 3;

    Assert(f(a, b, c) == 123, "smallc order");
    Assert(h(a, b, c) == 123, "stdc order");
    Assert(f(c, a, b) == 312, "smallc permuted");
    Assert(h(c, a, b) == 312, "stdc permuted");
}

static void test_widths(void)
{
    fint1 f = ident;
    flong lf = lmix;
    signed char sc = -5;
    unsigned char uc = 250;
    long big = 70000L;

    Assert(f(sc) == -5, "signed char widened by sign");
    Assert(f(uc) == 250, "unsigned char widened by zero");
    Assert(lf(big, 7) == 700007L, "long argument");
    Assert(lf(3, uc) == 280L, "int and byte arguments");
}

static void test_target(void)
{
    /* Locals, so each is rematerialised: the address of `tb`'s function is loaded into BC at its first use,
       on the false arm of the first conditional only, and the second conditional must not assume BC holds it. */
    fint1 ta = twice, tb = plus1;
    int k;

    vsel = 1;
    Assert((vsel ? ta : tb)(10) == 20, "conditional target, true");
    vsel = 0;
    Assert((vsel ? ta : tb)(10) == 11, "conditional target, false");
    for (k = 0; k < 2; k++)
        Assert(pick(k)(10) == (k ? 20 : 11), "target from a call");
}

static void test_nested(void)
{
    fsm3 f = sm3;
    fint1 id = ident;

    Assert(f(get5(), 2, 3) == 523, "call as first argument");
    Assert(f(1, g(1), 3) == 100 + 101 * 10 + 3, "call as middle argument");
    Assert(id(g(id(7))) == 107, "nested through pointers");
    Assert(f(get5(), g(0) - 99, get5()) == 500 + 10 + 5, "calls in two arguments");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Function pointer calls");
    suite_add_test(test_order);
    suite_add_test(test_widths);
    suite_add_test(test_target);
    suite_add_test(test_nested);
    return suite_run();
}
