/* A call through a __z88dk_fastcall pointer pushes the return address and the target, using BC for the
   return address. An argument that lives in BC is read after that, so it must not be overwritten,
   and a value in BC that outlives the call must come back. */
#include "test.h"

typedef unsigned int (*op1)(unsigned int) __z88dk_fastcall;
typedef unsigned int (*op2)(unsigned int, unsigned int) __z88dk_fastcall(1);
typedef long long (*opq)(unsigned int) __z88dk_fastcall;
typedef long long (*opq2)(unsigned int, unsigned int) __z88dk_fastcall(1);
typedef unsigned long (*opl)(unsigned long) __z88dk_fastcall;
typedef unsigned char (*opc)(unsigned char) __z88dk_fastcall;
unsigned int inc1(unsigned int a) __z88dk_fastcall { return a * 3; }
unsigned int sub2(unsigned int a, unsigned int b) __z88dk_fastcall(1) { return a - b * 2; }
unsigned char chr(unsigned char a) __z88dk_fastcall { return a ^ 0x5a; }
/* the counter, which wants BC, is itself the argument and is live after the call */
__attribute__((noinline)) unsigned int a1(op1 f, unsigned int n) { unsigned int s = 0, i; for (i = 0; i < n; i++) s += f(i); return s + i; }
__attribute__((noinline)) unsigned int a2(op2 f, unsigned int n) { unsigned int s = 0, i; for (i = 0; i < n; i++) s += f(i, 5); return s; }
__attribute__((noinline)) unsigned int a3(op2 f, unsigned int n) { unsigned int s = 0, i; for (i = 0; i < n; i++) s += f(700, i); return s; }
__attribute__((noinline)) unsigned int a4(op2 f, unsigned int n) { unsigned int s = 0, i; for (i = 0; i < n; i++) s += f(i, i); return s; }
__attribute__((noinline)) unsigned int a5(opc f, unsigned char n) { unsigned int s = 0; unsigned char i; for (i = 0; i < n; i++) s += f(i); return s; }
/* the pointer itself lives in BC, and an argument dies at the call */
__attribute__((noinline)) unsigned int a6(op1 *t, unsigned int x) { unsigned int s = 0; while (*t) { op1 f = *t++; s += f(x + s); } return s; }
__attribute__((noinline)) unsigned int a7(op1 f, unsigned int *p, unsigned int n) { unsigned int s = 0; while (n--) s += f(*p++) ^ n; return s; }

/* a long long result adds its buffer's address below the return address */
long long wide(unsigned int a) __z88dk_fastcall { return a * 100000LL; }
long long wide2(unsigned int a, unsigned int b) __z88dk_fastcall(1) { return a * 100000LL + b; }
unsigned long lng(unsigned long a) __z88dk_fastcall { return a + 0x10000UL; }
__attribute__((noinline)) long long a8(opq f, unsigned int n) { long long s = 0; unsigned int i; for (i = 0; i < n; i++) s += f(i); return s + i; }
__attribute__((noinline)) long long a9(opq2 f, unsigned int n) { long long s = 0; unsigned int i; for (i = 0; i < n; i++) s += f(i, i + 1); return s + i; }
__attribute__((noinline)) unsigned long b1(opl f, unsigned int n) { unsigned long s = 0; unsigned int i; for (i = 0; i < n; i++) s += f(i); return s + i; }

/* arguments in two register pairs, with the target just loaded from a table */
__attribute__((noinline)) unsigned int b2(op2 *t, unsigned int a, unsigned int b)
{
    unsigned int s = 0;
    unsigned char k;
    for (k = 0; k < 4; k++) { unsigned int c = a + k; s += t[k & 1](c, b); b = s ^ c; a = b; }
    return s + a;
}
__attribute__((noinline)) unsigned int b3(op1 f, op1 g, unsigned int x) { return f(g(f(x) + x) + x) + x; }

/* the target is loaded from a table by the counter in BC, so it is in HL already */
static op1 four[4]; static op2 two[2]; static opq wides[2];
__attribute__((noinline)) unsigned int b4(unsigned int n) { unsigned int s = 0, i; for (i = 0; i < n; i++) s += four[i & 3](i); return s; }
__attribute__((noinline)) unsigned int b5(unsigned int *p, unsigned int n) { unsigned int s = 0, i; for (i = 0; i < n; i++) s += two[i & 1](p[i], i); return s; }
__attribute__((noinline)) unsigned int b6(unsigned int d, unsigned int n) { unsigned int i; for (i = 0; i < n; i++) d = two[i & 1](d, i); return d; }
__attribute__((noinline)) unsigned int b7(op2 *t, unsigned int d, unsigned int n) { while (n) { d = t[0](d + n, n); n--; } return d; }
__attribute__((noinline)) long long b8(unsigned int n) { long long s = 0; unsigned int i; for (i = 0; i < n; i++) s += wides[i & 1](i); return s; }

static op1 tab[] = { inc1, inc1, inc1, 0 };
static op2 tab2[] = { sub2, sub2 };
static unsigned int w[] = { 5, 600, 70 };

static void test_word(void)
{
    Assert(a1(inc1, 10) == 145u, "counter as the argument");
    Assert(a2(sub2, 10) == 65481u, "counter first");
    Assert(a3(sub2, 10) == 6910u, "counter second");
    Assert(a4(sub2, 10) == 65491u, "counter twice");
    Assert(a5(chr, 10) == 897u, "byte counter");
    Assert(a6(tab, 7) == 441u, "pointer table");
    Assert(a7(inc1, w, 3) == 2024u, "walked array");
    Assert(b2(tab2, 1000, 3) == 64510u, "two pairs");
    four[0] = four[1] = four[2] = four[3] = inc1;
    two[0] = two[1] = sub2;
    Assert(b4(9) == 108u, "target in HL");
    Assert(b5(w, 3) == 669u, "target in HL, loaded argument");
    Assert(b6(900, 9) == 828u, "target in HL, carried argument");
    Assert(b7(two, 900, 9) == 855u, "target through a pointer");
    Assert(b3(inc1, inc1, 7) == 280u, "nested");
}

static void test_wide(void)
{
    Assert(a8(wide, 10) == 4500010LL, "long long result");
    Assert(a9(wide2, 10) == 4500065LL, "long long result, two arguments");
    wides[0] = wides[1] = wide;
    Assert(b8(9) == 3600000LL, "long long result, target in HL");
    Assert(b1(lng, 10) == 655415UL, "long argument");
}

int main(void)
{
    suite_setup("Fastcall pointer arguments in BC");
    suite_add_test(test_word);
    suite_add_test(test_wide);
    return suite_run();
}
