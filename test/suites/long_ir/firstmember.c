/* The first member of a global struct and the first element of a global array are the
   bare variable in the tree. Its width was then taken from the variable:
     - `s.c += 200` on a char changed the next member, and `s.l += 0x10000` on a long
       did nothing
     - `s.f = 1.5` and `s.q = 5` stored two bytes, and a read loaded two
     - `s.f++` stepped the bits of the float
     - a union read in one width after a store in another gave the older value
   An int assigned to another element of a float array, `fa[1] = i`, was stored as 0.
   The first member of the first struct in an array, and `a[0][0]`, had the same trouble:
     - in a local array every one was stored as two bytes, and an assignment operator
       or a step on one worked on two bytes of the variable
     - in a global array an int stored in a float member was not converted
   So did the first member through a global pointer, `p->q = x`, for a long long. */
#include "test.h"
#include <string.h>
#ifndef NI
#define NI __attribute__((noinline))
#endif

typedef unsigned char u8;
typedef unsigned int u16;
typedef unsigned long u32;

struct C { u8 c; u8 d; u16 w; } sc, st[2];
struct L { u32 l; u16 z; } sl;
struct W { u16 w; u8 x; } sw;
union U { u8 b; u32 l; } un;
struct F { float f; u8 z; float h; float v[3]; } sf, *pf = &sf;
struct N { struct { signed char a; u8 b; } in; u16 w; } sn, *pn = &sn;
u8 ca[4], m1[2][3];
u32 la[2], m4[2][3];
u16 wa[3];
float fa[4], f2[2][3];
struct A { u8 c; int i; } ;
struct M { long l; u8 z; };
struct Q { long long q; u8 z; } sq[2], *pq = sq;
struct F af[2], a2[2][2];
int i300 = 300, one = 1, m5 = -5;
long big = -70000L;
u8 c200 = 200;
float g = 2.5;

#define FILL(o) memset(&o, 0x81, sizeof o)
#define T10(x) ((int)((x) * 10))

static void test_bytes(void)
{
    FILL(sc); sc.c &= one; Assert(sc.c == 1 && sc.d == 0x81, "&=");
    FILL(sc); sc.c += 200; Assert(sc.c == 0x49 && sc.d == 0x81, "+=");
    FILL(sc); sc.c = sc.c + 200; Assert(sc.c == 0x49 && sc.d == 0x81, "= +");
    FILL(sc); sc.c *= 3; Assert(sc.c == 0x83 && sc.d == 0x81, "*=");
    FILL(sc); sc.c /= 3; Assert(sc.c == 0x2b && sc.d == 0x81, "/=");
    FILL(sc); sc.c >>= 1; Assert(sc.c == 0x40 && sc.d == 0x81, ">>=");
    FILL(sc); sc.c <<= 1; Assert(sc.c == 2 && sc.d == 0x81, "<<=");
    FILL(sc); sc.c++; --sc.c; --sc.c; Assert(sc.c == 0x80 && sc.d == 0x81, "steps");
    FILL(st); st[0].c -= 0x82; Assert(st[0].c == 0xff && st[0].d == 0x81, "struct array");
    FILL(ca); ca[0] += 200; *ca *= 3; Assert(ca[0] == 0xdb && ca[1] == 0x81, "char array");
    FILL(m1); m1[0][0] += 200; **m1 <<= 1; Assert(m1[0][0] == 0x92 && m1[0][1] == 0x81, "2D array");
    FILL(sn); pn->in.a = 100; sn.in.a -= 103; sn.in.a >>= 1;
    Assert(sn.in.a == -2 && sn.in.b == 0x81, "nested, signed");
}

static void test_wide(void)
{
    FILL(sl); sl.l += 0x10000UL; Assert(sl.l == 0x81828181UL && sl.z == 0x8181, "long +=");
    FILL(sl); sl.l *= 3; Assert(sl.l == 0x84848483UL && sl.z == 0x8181, "long *=");
    FILL(sl); sl.l >>= 1; Assert(sl.l == 0x40c0c0c0UL, "long >>=");
    FILL(la); *la |= 0x70000000UL; la[0]--; Assert(la[0] == 0xf1818180UL && la[1] == 0x81818181UL, "long array");
    FILL(m4); m4[0][0] /= 7; Assert(m4[0][0] == 0x81818181UL / 7, "2D long array");
    FILL(un); un.l += 0x10000UL; un.b -= one; Assert(un.l == 0x81828180UL, "union");
    FILL(sw); sw.w *= 3; Assert(sw.w == 0x8483 && sw.x == 0x81, "word");
    FILL(wa); wa[0] /= 3; Assert(wa[0] == 0x2b2b && wa[1] == 0x8181, "word array");
}

/* one place in two widths, all in one block */
NI u32 un_step(void) { un.l += 1; un.b++; return un.l; }
NI u32 un_store(u32 x) { un.l = x; un.b = 7; return un.l; }
NI u8 un_between(u32 x) { u8 r; un.l = x; r = un.b; un.l = 5; return r; }
NI u8 un_back(void) { un.b = 9; un.l = 0x11223344UL; return un.b; }

static void test_union(void)
{
    un.l = 0x11223344UL; Assert(un_step() == 0x11223346UL, "step both");
    Assert(un_store(0xaabbccddUL) == 0xaabbcc07UL, "byte store, long load");
    Assert(un_between(0x12345678UL) == 0x78, "byte load between two stores");
    Assert(un_back() == 0x44, "long store, byte load");
}

static void test_float(void)
{
    sf.z = 9;
    sf.f = 1.5; Assert(T10(sf.f) == 15 && sf.z == 9, "constant");
    sf.f = g; Assert(T10(sf.f) == 25, "variable");
    sf.f = i300; Assert(T10(sf.f) == 3000, "from an int");
    sf.f = c200; sf.f /= 4; sf.f += i300; Assert(T10(sf.f) == 3500, "operators");
    sf.f = 1.5; sf.f++; Assert(T10(sf.f) == 25 && T10(sf.f--) == 25 && T10(sf.f) == 15, "steps");
    pf->h = i300; pf->v[one] = c200; sf.v[0] = i300;
    Assert(T10(sf.h) == 3000 && T10(sf.v[1]) == 2000 && T10(sf.v[0]) == 3000 && sf.z == 9, "other members");
}

static void test_float_arrays(void)
{
    float loc[3];

    fa[0] = c200; fa[1] = i300; fa[one + 1] = c200; *(fa + 3) = i300;
    Assert(T10(fa[0]) == 2000 && T10(fa[1]) == 3000, "constant index");
    Assert(T10(fa[2]) == 2000 && T10(fa[3]) == 3000, "variable index");
    f2[0][0] = i300; f2[0][1] = c200; f2[one][2] = i300;
    Assert(T10(f2[0][0]) == 3000 && T10(f2[0][1]) == 2000 && T10(f2[1][2]) == 3000, "2D");
    loc[0] = i300; loc[1] = c200; loc[one + 1] = i300;
    Assert(T10(loc[0]) == 3000 && T10(loc[1]) == 2000 && T10(loc[2]) == 3000, "local");
    f2[0][0]++; (*fa)--; Assert(T10(f2[0][0]) == 3010 && T10(fa[0]) == 1990, "steps");
}

static void test_array_of_structs(void)
{
    FILL(af); af[0].f = m5; Assert(T10(af[0].f) == -50 && af[0].z == 0x81, "int to float");
    af[0].f = 9; Assert(T10(af[0].f) == 90, "constant to float");
    af[0].f = c200; Assert(T10(af[0].f) == 2000, "byte to float");
    a2[0][0].f = i300; Assert(T10(a2[0][0].f) == 3000, "2D");
}

static void test_local_arrays(void)
{
    struct A k[2]; struct M m[2]; struct F s[2], s2[2][2]; struct Q q[2];
    long ll[2][2]; long long lq[2][2]; float lf[2][2]; char lc[2][2];

    k[0].i = 77; k[0].c = i300; Assert(k[0].c == 44 && k[0].i == 77, "byte");
    FILL(m); m[0].l = m5; Assert(m[0].l == -5 && m[0].z == 0x81, "int to long");
    m[0].l = big; Assert(m[0].l == -70000L, "long");
    m[0].l = g; Assert(m[0].l == 2 && m[0].z == 0x81, "float to long");
    FILL(s); s[0].f = m5; Assert(T10(s[0].f) == -50 && s[0].z == 0x81, "int to float");
    s[0].f = g; Assert(T10(s[0].f) == 25, "float");
    s2[0][0].f = c200; Assert(T10(s2[0][0].f) == 2000, "2D");
    FILL(q); q[0].q = big; Assert(q[0].q == -70000L && q[0].z == 0x81, "long long");
    ll[0][0] = m5; Assert(ll[0][0] == -5, "long element");
    lq[0][0] = big; Assert(lq[0][0] == -70000L, "long long element");
    lf[0][0] = m5; Assert(T10(lf[0][0]) == -50, "float element");
    lc[0][1] = 7; lc[0][0] = i300; Assert(lc[0][0] == 44 && lc[0][1] == 7, "byte element");
}

static void test_local_operators(void)
{
    struct C k[2]; struct M m[2]; struct F s[2]; struct Q q[2]; union U u[2];
    long ll[2][2]; float lf[2]; u8 lc[2][2]; int li[2][2];

    FILL(k); k[0].c += 200; Assert(k[0].c == 0x49 && k[0].d == 0x81, "byte +=");
    k[0].c++; k[0].c *= 3; k[0].c >>= 1; --k[0].c; Assert(k[0].c == 0x6e && k[0].d == 0x81, "byte");
    FILL(m); m[0].l = big; m[0].l += m5; m[0].l++; Assert(m[0].l == -70004L, "long +=");
    m[0].l *= 3; m[0].l >>= 2; Assert(m[0].l == -52503L, "long *=");
    Assert(m[0].l-- == -52503L && m[0].l == -52504L && m[0].z == 0x81, "long --");
    m[0].l /= 7; m[0].l ^= 0x10001L; Assert(m[0].l == -73035L && m[0].z == 0x81, "long /=");
    FILL(s); s[0].f = 1.5; s[0].f += m5; s[0].f++; s[0].f *= 4; Assert(T10(s[0].f) == -100, "float");
    s[0].f--; s[0].f /= 2; Assert(T10(s[0].f) == -55 && s[0].z == 0x81, "float /=");
    FILL(q); q[0].q = big; q[0].q += m5; ++q[0].q; Assert(q[0].q == -70004L && q[0].z == 0x81, "long long");
    ll[0][0] = big; ll[0][0] += m5; (**ll)++; Assert(ll[0][0] == -70004L, "long element");
    FILL(lc); lc[0][0] += 200; lc[0][0]++; Assert(lc[0][0] == 0x4a && lc[0][1] == 0x81, "byte element");
    li[0][1] = 5; li[0][0] = 300; li[0][0] -= 7; li[0][0]++; Assert(li[0][0] == 294 && li[0][1] == 5, "int element");
    lf[0] = 2.5; lf[0] += 1; (*lf)++; Assert(T10(lf[0]) == 45, "float element");
    u[0].l = 0x112233ffUL; u[0].b += 2; Assert(u[0].l == 0x11223301UL, "union");
}

/* a step on a float that is not a variable by name was refused */
static void test_float_steps(void)
{
    struct F s[2], *p = s; float loc[3], *f = loc;

    p->f = 1.5; s[1].f = 7.5; p->z = 9; p->h = 2.5; loc[0] = 3.5; loc[1] = 4.5; loc[2] = 5.5;
    Assert(T10(p->f++) == 15 && T10(p->f) == 25 && p->z == 9, "p->f++");
    Assert(T10(--p->h) == 15 && T10(s[0].h) == 15, "--p->h");
    s[one].f--; Assert(T10(s[1].f) == 65, "s[i].f--");
    (*f)++; ++f[1]; loc[one + 1]--;
    Assert(T10(loc[0]) == 45 && T10(loc[1]) == 55 && T10(loc[2]) == 45, "elements");
    f2[one][one] = 2.5; f2[one][one]++; Assert(T10(f2[1][1]) == 35, "2D");
}

static void test_long_long_pointer(void)
{
    FILL(sq); pq->q = 70000UL; Assert(sq[0].q == 70000UL && sq[0].z == 0x81, "constant");
    FILL(sq); (pq + 0)->q = big; Assert(sq[0].q == -70000L && sq[0].z == 0x81, "long");
    FILL(sq); pq->q = (long long)big + big; Assert(sq[0].q == -140000L, "sum");
    FILL(sq); pq->q = c200; Assert(sq[0].q == 200 && sq[0].z == 0x81, "byte");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("First members and elements");
    suite_add_test(test_bytes);
    suite_add_test(test_wide);
    suite_add_test(test_union);
    suite_add_test(test_float);
    suite_add_test(test_float_arrays);
    suite_add_test(test_array_of_structs);
    suite_add_test(test_local_arrays);
    suite_add_test(test_local_operators);
    suite_add_test(test_float_steps);
    suite_add_test(test_long_long_pointer);
    return suite_run();
}
