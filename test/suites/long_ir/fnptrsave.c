/* A function that calls through a __z88dk_fastcall (or __z88dk_fastcall(1), __sdcccall(1)) pointer
   puts the target in IX or IY, which its own caller may be using: it must save that register. Each
   run* calls through its parameter in a loop, and each tot* keeps a total live over the call to it,
   which with an IX frame is in IY. The arguments of run* are also read after the save, and run*
   itself has a value it would like in the register. */
#include "test.h"

typedef unsigned int (*op0)(unsigned int, unsigned int);
typedef unsigned int (*op1)(unsigned int) __z88dk_fastcall;
typedef unsigned int (*op2)(unsigned int, unsigned int) __z88dk_fastcall(1);
typedef unsigned long (*opl)(unsigned long) __z88dk_fastcall;
typedef unsigned char (*opc)(unsigned char) __z88dk_fastcall;

unsigned int add0(unsigned int a, unsigned int b) { return a + b; }
unsigned int inc1(unsigned int a) __z88dk_fastcall { return a + 1; }
unsigned int add2(unsigned int a, unsigned int b) __z88dk_fastcall(1) { return a + b; }
unsigned long lng(unsigned long a) __z88dk_fastcall { return a + 0x10001UL; }
unsigned char chr(unsigned char a) __z88dk_fastcall { return a ^ 0x11; }

#define RUN(N, T, R, C) __attribute__((noinline)) R run##N(T f, R s, int n) \
    { R acc = s; int i; for (i = 0; i < n; i++) acc = C; return acc; }
RUN(0, op0, unsigned int, f(acc, i * 7))
RUN(1, op1, unsigned int, f(acc))
RUN(2, op2, unsigned int, f(acc, i * 7))
RUN(l, opl, unsigned long, f(acc))
RUN(c, opc, unsigned char, f(acc))

#define TOT(N, F, R) __attribute__((noinline)) unsigned int tot##N(unsigned int s, int n) \
    { unsigned int t = 0; int i; \
      for (i = 0; i < n; i++) { s = s * 5 + 1; t += (unsigned int)run##N(F, (R)s, 3); t ^= i; } return t; }
TOT(0, add0, unsigned int)
TOT(1, inc1, unsigned int)
TOT(2, add2, unsigned int)
TOT(l, lng, unsigned long)
TOT(c, chr, unsigned char)

/* one call, no loop, and the parameters used afterwards */
__attribute__((noinline)) unsigned int once(op1 f, unsigned int a, unsigned int b, unsigned int c) { return f(a) * 3 + b - c; }
__attribute__((noinline)) unsigned int keep(unsigned int *p, int n)
{
    unsigned int t = 0;
    while (n--) { t += once(inc1, *p, n, t); *p++ = t; }
    return t;
}

/* a second pointer parameter and a walked array compete for the index register */
__attribute__((noinline)) unsigned int walk(op1 f, op2 g, unsigned int *p, int n)
{
    unsigned int s = 0;
    while (n--) { s = g(s, f(*p)); *p++ = s; }
    return s;
}
__attribute__((noinline)) unsigned int walks(unsigned int *p, int n)
{
    unsigned int t = 1;
    int i;
    for (i = 0; i < n; i++) t = t * 3 + walk(inc1, add2, p, 4);
    return t;
}

#if defined(__Z80) && !defined(__CPU_GBZ80__) && !defined(__CPU_RABBIT__)
typedef unsigned int (*ops)(unsigned int, unsigned int) __sdcccall(1);
unsigned int adds(unsigned int a, unsigned int b) __sdcccall(1) { return a + b; }
RUN(s, ops, unsigned int, f(acc, i * 7))
TOT(s, adds, unsigned int)
#define HAVE_SDCCCALL1 1
#endif

static unsigned int arr[4];
static void reset(void) { arr[0] = 10; arr[1] = 200; arr[2] = 3000; arr[3] = 40000u; }

static void test_total(void)
{
    Assert(tot0(3, 6) == 63594u, "stack arguments");
    Assert(tot1(3, 6) == 63482u, "fastcall");
    Assert(tot2(3, 6) == 63594u, "fastcall(1)");
    Assert(totl(3, 6) == 63482u, "long fastcall");
    Assert(totc(3, 6) == 704u, "char fastcall");
#ifdef HAVE_SDCCCALL1
    Assert(tots(3, 6) == 63594u, "sdcccall(1)");
#endif
}

static void test_keep(void)
{
    reset();
    Assert(keep(arr, 4) == 54467u && arr[0] == 36u, "single call");
    reset();
    Assert(walks(arr, 3) == 54961u, "two pointers");
}

int main(void)
{
    suite_setup("Index registers saved around fastcall pointer calls");
    suite_add_test(test_total);
    suite_add_test(test_keep);
    return suite_run();
}
