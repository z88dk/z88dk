/* Calls through function pointers:
   - `(*pp)(x)` loads the function pointer that pp points at;
   - two indirect calls in one expression take the type they return, not the
     type of a function (long long, long, float, unsigned);
   - a signed char argument to an int parameter is promoted by sign under every
     convention. */
#include "test.h"
#include <stdarg.h>

#if defined(__CPU_Z80__) || defined(__CPU_Z80N__) || defined(__CPU_Z180__) || defined(__CPU_KC160__) || defined(__Z80)
#ifndef __EZ80_Z80
#define HAVE_SC1
#endif
#endif

typedef int (*FP)(int);

static int inc(int x) { return x + 1; }
static int twice(int x) { return x * 2; }
static int join(int x, int y) { return x * 10 + y; }
static int answer(void) { return 42; }

FP g1 = inc;
FP table[2] = { inc, twice };
int (*g2)(int, int) = join;
int (*g0)(void) = answer;
struct holder { FP *m; } held = { &table[1] };

static void test_pointer_to_pointer(void)
{
    FP *pp = &g1, **ppp = &pp;
    FP local = twice, copy;
    int (**p2)(int, int) = &g2;
    int (**p0)(void) = &g0;

    Assert((*pp)(4) == 5, "(*pp)(x)");
    Assert(pp[0](4) == 5, "pp[0](x)");
    Assert((**pp)(4) == 5, "(**pp)(x)");
    Assert((**ppp)(4) == 5, "(**ppp)(x)");
    Assert((*p2)(3, 4) == 34, "two arguments");
    Assert((*p0)() == 42, "no arguments");
    Assert((*(table + 1))(4) == 8, "(*(tab + 1))(x)");
    Assert((*held.m)(6) == 12, "(*s.m)(x)");
    pp = &local;
    Assert((*pp)(5) == 10, "a local function pointer");
    Assert((*local)(5) == 10 && (***local)(5) == 10, "(*fp)(x) reads nothing");
    copy = *pp;
    Assert(copy(3) == 6, "copied through the pointer");
    *pp = inc;
    Assert(local(3) == 4, "stored through the pointer");
}

static long long ll_inc(long long x) { return x + 1; }
static long l_inc(long x) { return x + 1; }
static unsigned long ul_id(unsigned long x) { return x; }
static unsigned u_id(unsigned x) { return x; }
static float f_half(float x) { return x + 0.5f; }
long long (*pll)(long long) = ll_inc;
long (*pl)(long) = l_inc;
unsigned long (*pul)(unsigned long) = ul_id;
unsigned (*pu)(unsigned) = u_id;
float (*pf)(float) = f_half;
volatile int one = 1;

static void test_two_calls(void)
{
    long long v = 0x123456789LL, t = v + 1, r;

    r = pll(v) + pll(v);
    Assert(r == t + t, "long long +");
    r = pll(v) - pll(4);
    Assert(r == t - 5, "long long -");
    r = pll(v) * pll(v);
    Assert(r == t * t, "long long *");
    r = pll(v) / pll(6);
    Assert(r == t / 7, "long long /");
    Assert(pll(v) > pll(4), "long long >");
    r = one ? pll(v) : pll(4);
    Assert(r == t, "long long ?:");
    Assert((long)(pll(5) + pll(6)) == 13, "sum cast to long");
    Assert(pl(70000L) + pl(80000L) == 150002L, "long +");
    Assert(pl(70000L) * pl(2) == 210003L, "long *");
    Assert(pul(3000000000UL) / pul(2) == 1500000000UL, "unsigned long /");
    Assert(pul(3000000000UL) > pul(5), "unsigned long >");
    Assert(pu(60000U) / pu(7) == 8571U, "unsigned /");
    Assert(pu(60000U) > pu(7), "unsigned >");
    Assert(pf(1) + pf(2) == 4.0f, "float +");
}

struct trio { int v, w, x; };
static int id_smallc(int x) { return x; }
static int id_stdc(int x) __stdc { return x; }
static int id_fast(int x) __z88dk_fastcall { return x; }
static int sum_callee(int x, int y) __z88dk_callee { return x + y; }
static struct trio id_struct(int x) { struct trio s; s.v = x; s.w = s.x = 0; return s; }
static long long id_ll(int x) { return x; }
static long id_long(long x) { return x; }
static int id_uchar(unsigned char x) { return x; }
static int id_schar(signed char x) { return x; }
static int first(int n, ...)
{
    va_list ap;
    int r;
    va_start(ap, n);
    r = va_arg(ap, int);
    va_end(ap);
    return r;
}

static int id_sdccdecl(int x) __z88dk_sdccdecl { return x; }
static int mix_sdccdecl(signed char a, int x, unsigned char b) __z88dk_sdccdecl { return a * 100 + x + b; }
typedef int (*FPsdccdecl)(int) __z88dk_sdccdecl;
typedef int (*FPmix)(signed char, int, unsigned char) __z88dk_sdccdecl;
typedef int (*FPstdc)(int) __stdc;
typedef int (*FPfast)(int) __z88dk_fastcall;
typedef int (*FPcallee)(int, int) __z88dk_callee;
#ifdef HAVE_SC1
static int id_sc1(int x) __sdcccall(1) { return x; }
static int last_sc1(int x, int y, int z) __sdcccall(1) { return z; }
typedef int (*FPlast)(int, int, int) __sdcccall(1);
typedef int (*FPsc1)(int) __sdcccall(1);
#endif

static void test_signed_char(void)
{
    signed char c = -5;
    unsigned char u = 251;
    FP p = id_smallc;
    FPstdc ps = id_stdc;
    FPfast pfc = id_fast;
    FPcallee pc = sum_callee;
    struct trio (*pst)(int) = id_struct, s;
    long long (*pr)(int) = id_ll;
    long (*plg)(long) = id_long;
    int (*pv)(int, ...) = first;
    int (*puc)(unsigned char) = id_uchar;
    int (*psc)(signed char) = id_schar;

    Assert(p(c) == -5, "smallc");
    Assert(ps(c) == -5, "stdc");
    Assert(pfc(c) == -5, "fastcall");
    Assert(pc(c, c) == -10, "callee");
    s = pst(c);
    Assert(s.v == -5, "struct return");
    Assert(pr(c) == -5, "long long return");
    Assert(plg(c) == -5, "long parameter");
    Assert(pv(1, c) == -5, "variadic");
    Assert(puc(c) == 251, "unsigned char parameter");
    Assert(psc(c) == -5, "signed char parameter");
    Assert(p(u) == 251 && pfc(u) == 251 && pv(1, u) == 251, "unsigned char stays positive");
    {
        FPsdccdecl pd = id_sdccdecl;
        FPmix pm = mix_sdccdecl;
        Assert(pd(c) == -5 && id_sdccdecl(c) == -5, "sdccdecl");
        Assert(pd(u) == 251 && id_sdccdecl(u) == 251, "sdccdecl, unsigned char");
        Assert(pm(c, c, u) == -254 && mix_sdccdecl(c, c, u) == -254, "sdccdecl, char and int parameters");
    }
#ifdef HAVE_SC1
    {
        FPsc1 p1 = id_sc1;
        FPlast pla = last_sc1;
        Assert(p1(c) == -5, "sdcccall(1)");
        Assert(id_sc1(c) == -5, "sdcccall(1), direct");
        Assert(p1(u) == 251, "sdcccall(1), unsigned char");
        Assert(pla(1, 2, c) == -5 && last_sc1(1, 2, c) == -5, "sdcccall(1), on the stack");
        Assert(pla(1, 2, u) == 251 && last_sc1(1, 2, u) == 251, "sdcccall(1), unsigned on the stack");
    }
#endif
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("calls through function pointers");
    suite_add_test(test_pointer_to_pointer);
    suite_add_test(test_two_calls);
    suite_add_test(test_signed_char);
    return suite_run();
}
