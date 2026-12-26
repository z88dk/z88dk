/* The first member of a global struct and the first element of a global array are the
   bare variable in the tree. Its width was then taken from the variable:
     - `s.c += 200` on a char changed the next member, and `s.l += 0x10000` on a long
       did nothing
     - `s.f = 1.5` and `s.q = 5` stored two bytes, and a read loaded two
     - `s.f++` stepped the bits of the float
     - a union read in one width after a store in another gave the older value
   An int assigned to another element of a float array, `fa[1] = i`, was stored as 0. */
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
int i300 = 300, one = 1;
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

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("First members and elements");
    suite_add_test(test_bytes);
    suite_add_test(test_wide);
    suite_add_test(test_union);
    suite_add_test(test_float);
    suite_add_test(test_float_arrays);
    return suite_run();
}
