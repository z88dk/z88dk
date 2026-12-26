/* Arguments of a call through a function pointer.
     - a __smallc variadic call takes its argument count in A, and the pointer was
       then loaded from the stack through A: printf through a pointer printed nothing
     - a fastcall argument kept in DE was lost when the pointer was put there too
     - a local kept in DE was read from its slot, never written, after such a call
     - a byte was taken to be in A still after such a call */
#include "test.h"
#include <stdio.h>
#include <string.h>

typedef unsigned long u32;
#ifndef NI
#define NI __attribute__((noinline))
#endif

volatile int A, B, C, H, I, J;
volatile u32 G;
static char buf[24];

NI void set(void) { A = 3; B = 4; C = 5; H = I = J = 0; G = 100000UL; }

/* variadic */
int (*out)(char *, const char *, ...) = sprintf;

NI int va_global(int a, int b) { return out(buf, "%d %d", a, b); }
NI int va_param(int (*p)(char *, const char *, ...), int a, int b)
{
    return p(buf, "%d %d", a, b);
}
NI int va_deref(int (**pp)(char *, const char *, ...), int a)
{
    int r = (*pp)(buf, "%d", a);
    return r + a;
}
NI int va_long(int (*p)(char *, const char *, ...), u32 v, int a)
{
    return p(buf, "%ld %d", v, a);
}
NI int va_none(int (*p)(char *, const char *, ...)) { return p(buf, "x"); }

static void test_variadic(void)
{
    buf[0] = 0;
    Assert(va_global(11, 22) == 5 && !strcmp(buf, "11 22"), "global pointer");
    buf[0] = 0;
    Assert(va_param(sprintf, 33, -4) == 5 && !strcmp(buf, "33 -4"), "parameter");
    buf[0] = 0;
    Assert(va_deref(&out, 567) == 570 && !strcmp(buf, "567"), "pointer to pointer");
    buf[0] = 0;
    Assert(va_long(sprintf, 70000UL, 8) == 7 && !strcmp(buf, "70000 8"), "long argument");
    buf[0] = 0;
    Assert(va_none(sprintf) == 1 && !strcmp(buf, "x"), "format only");
}

/* fastcall */
NI int f2(int a, int b) __z88dk_fastcall { return a * 10 + b; }
NI int f3(int a, int b, int c) __z88dk_fastcall { return a * 100 + b * 10 + c; }
NI u32 fl(u32 b) __z88dk_fastcall { return b + 1; }
int (*p2)(int, int) __z88dk_fastcall = f2;
int (*p3)(int, int, int) __z88dk_fastcall = f3;
u32 (*pl)(u32) __z88dk_fastcall = fl;

NI int fc_two(void) { int x, y; x = f2(A, B); y = p2(A, B); return x + y; }
NI int fc_three(void) { int x = p3(A, B, C); int y = p3(C, B, A); return x - y; }
NI int fc_loop(int n) { int s = 0, x; while (n--) { x = B; s += p2(n, x); s += x; } return s; }

/* y is stored to J before the call and read again after it */
NI int kept(void)
{
    int x = A, y = B;
    H = J; I = x; J = y;
    G = pl(G);
    return x * 10 + y;
}

/* the byte c is compared after the call */
NI u32 fw(int a, u32 b) __z88dk_fastcall { return b + a; }
u32 (*pw)(int, u32) __z88dk_fastcall = fw;
NI int byte_kept(void)
{
    int v = A;
    unsigned char c = 200;
    c /= 16;
    G = pw(v, G);
    if ((unsigned char)1 < c) v = 0;
    return v;
}

static void test_fastcall(void)
{
    set();
    Assert(fc_two() == 68, "two arguments");
    Assert(fc_three() == 345 - 543, "three arguments");
    Assert(fc_loop(3) == 54, "in a loop");
    Assert(kept() == 34, "local kept over the call");
    Assert(G == 100001UL && I == 3 && J == 4, "stores before the call");
    Assert(byte_kept() == 0, "byte kept over the call");
    Assert(G == 100004UL, "word and long arguments");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Arguments of calls through pointers");
    suite_add_test(test_variadic);
    suite_add_test(test_fastcall);
    return suite_run();
}
