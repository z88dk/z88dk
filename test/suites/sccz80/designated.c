/* Designated initialisers: struct fields in any order, array indices, GNU
   ranges, chains like .a.b / [1].x / .v[2], positional continuation after a
   designator, overrides, unsized arrays. Constant images are emitted in
   offset order. File scope and static still require constants. An
   automatic scalar leaf may be a run-time expression. */
#include "test.h"

struct S  { int a, b, c; };
struct In { int x, y; };
struct N  { int id; struct In in; int v[3]; };
struct P  { char c; long l; int i; };
struct point { int x, y, z; };
struct Und { int _x; int y; };
struct Hole { char c; int i; };
struct Nest { struct In in; int id; };
union U { int a; char b; };
struct Outer { int n; struct { int x, y; }; };
struct SP { int n; int *p; };
struct CS { char s[4]; int n; };

static int g_target = 4;

/* ---- file scope ---- */
struct S g_fwd  = { .b = 2 };
struct S g_back = { .c = 3, .a = 1 };
struct S g_mid  = { .b = 2, .a = 1, 9 };            /* 9 follows .a: it is b */
struct S g_over = { .a = 1, .a = 5 };               /* later wins */
struct N g_nest = { .in = { .y = 4 }, .id = 7 };
struct N g_chain = { .in.y = 5, .v[2] = 6, .id = 1 };
struct P g_pad  = { .i = 3, .c = 'x' };

int g_arr[5]  = { [2] = 5 };
int g_arr2[5] = { 1, [3] = 4, 5 };                  /* [4] = 5 */
int g_back_arr[4] = { [3] = 3, [1] = 1 };
int g_range[6] = { [1 ... 3] = 7, [5] = 9 };
int g_unsized[] = { [4] = 1 };
int g_unsized2[] = { 1, 2, [5] = 6 };
struct In g_sarr[3] = { [2] = { .y = 2 }, [0] = { 1, 1 } };
struct In g_chain_sarr[3] = { [1].y = 8, [2].x = 9 };
int g_2d[2][3] = { [1][2] = 6, [0][1] = 2 };
char g_str[2][4] = { [1] = "ab" };

/* Captain's probe, plus the names the forward walker used to reject. */
static struct point p = { .z = 3, .x = 1 };
static int a[6] = { [4] = 9, [1] = 2 };
struct Und g_und = { ._x = 1, .y = 2 };
struct point g_space = { . x = 1, . z = 3 };
struct Hole g_hole = { .i = 5 };
struct Nest g_in = { .in = { .y = 4 } };
const struct point g_const = { .y = 2 };
union U g_ua = { .a = 3 };
union U g_ub = { .b = 2 };
union U g_ulast = { .a = 1, .b = 4 };
struct Outer g_anon = { .n = 2, .x = 1 };
struct SP g_sp = { .p = &g_target, .n = 3 };
struct CS g_cs = { .n = 3, .s = "ab" };

int probe(void)
{
    return p.x == 1 && p.y == 0 && p.z == 3 && a[1] == 2 && a[4] == 9 && a[5] == 0;
}

static void globals(void)
{
    assertEqual(g_fwd.a, 0);  assertEqual(g_fwd.b, 2);  assertEqual(g_fwd.c, 0);
    assertEqual(g_back.a, 1); assertEqual(g_back.b, 0); assertEqual(g_back.c, 3);
    assertEqual(g_mid.a, 1);  assertEqual(g_mid.b, 9);  assertEqual(g_mid.c, 0);
    assertEqual(g_over.a, 5);
    assertEqual(g_nest.id, 7); assertEqual(g_nest.in.x, 0); assertEqual(g_nest.in.y, 4);
    assertEqual(g_chain.id, 1); assertEqual(g_chain.in.y, 5); assertEqual(g_chain.v[2], 6);
    assertEqual(g_chain.v[0], 0); assertEqual(g_chain.in.x, 0);
    assertEqual(g_pad.c, 'x'); assertEqual((int)g_pad.l, 0); assertEqual(g_pad.i, 3);

    assertEqual(g_arr[0], 0); assertEqual(g_arr[2], 5); assertEqual(g_arr[4], 0);
    assertEqual(g_arr2[0], 1); assertEqual(g_arr2[1], 0); assertEqual(g_arr2[3], 4); assertEqual(g_arr2[4], 5);
    assertEqual(g_back_arr[0], 0); assertEqual(g_back_arr[1], 1); assertEqual(g_back_arr[3], 3);
    assertEqual(g_range[0], 0); assertEqual(g_range[1], 7); assertEqual(g_range[3], 7);
    assertEqual(g_range[4], 0); assertEqual(g_range[5], 9);
    assertEqual((int)(sizeof(g_unsized) / sizeof(g_unsized[0])), 5);
    assertEqual(g_unsized[4], 1); assertEqual(g_unsized[0], 0);
    assertEqual((int)(sizeof(g_unsized2) / sizeof(g_unsized2[0])), 6);
    assertEqual(g_unsized2[1], 2); assertEqual(g_unsized2[5], 6);
    assertEqual(g_sarr[0].x, 1); assertEqual(g_sarr[1].y, 0); assertEqual(g_sarr[2].y, 2);
    assertEqual(g_chain_sarr[1].y, 8); assertEqual(g_chain_sarr[2].x, 9); assertEqual(g_chain_sarr[0].x, 0);
    assertEqual(g_2d[1][2], 6); assertEqual(g_2d[0][1], 2); assertEqual(g_2d[0][0], 0);
    assertEqual(g_str[1][0], 'a'); assertEqual(g_str[1][1], 'b'); assertEqual(g_str[0][0], 0);

    assertEqual(probe(), 1);
    assertEqual(g_und._x, 1); assertEqual(g_und.y, 2);
    assertEqual(g_space.x, 1); assertEqual(g_space.y, 0); assertEqual(g_space.z, 3);
    assertEqual(g_hole.c, 0); assertEqual(g_hole.i, 5);
    assertEqual(g_in.in.x, 0); assertEqual(g_in.in.y, 4); assertEqual(g_in.id, 0);
    assertEqual(g_const.x, 0); assertEqual(g_const.y, 2); assertEqual(g_const.z, 0);
    assertEqual(g_ua.a, 3); assertEqual(g_ub.b, 2);
    assertEqual(g_ulast.b, 4);
    assertEqual(g_anon.n, 2); assertEqual(g_anon.x, 1); assertEqual(g_anon.y, 0);
    assertEqual(g_sp.n, 3); assertEqual(*g_sp.p, 4);
    assertEqual(g_cs.s[0], 'a'); assertEqual(g_cs.s[1], 'b'); assertEqual(g_cs.s[2], 0); assertEqual(g_cs.n, 3);
}

/* ---- block scope: the image is still constant, then copied ---- */
static void locals(void)
{
    volatile int guard = 9;
    struct S fwd  = { .b = 2 };
    struct S back = { .c = 3, .a = 1 };
    struct S mid  = { .b = 2, .a = 1, 9 };
    struct N nest = { .in = { .y = 4 }, .id = 7 };
    int arr[5]  = { [2] = 5 };
    int arr2[5] = { 1, [3] = 4, 5 };
    int back_arr[4] = { [3] = 3, [1] = 1 };
    struct In sarr[3] = { [2] = { .y = 2 }, [0] = { 1, 1 } };
    int d2[2][3] = { [1][2] = 6, [0][1] = 2 };
    static struct point sp = { .z = 3, .x = 1 };
    static int sa[6] = { [4] = 9, [1] = 2 };

    assertEqual(fwd.a, 0);  assertEqual(fwd.b, 2);  assertEqual(fwd.c, 0);
    assertEqual(back.a, 1); assertEqual(back.b, 0); assertEqual(back.c, 3);
    assertEqual(mid.a, 1);  assertEqual(mid.b, 9);  assertEqual(mid.c, 0);
    assertEqual(nest.id, 7); assertEqual(nest.in.x, 0); assertEqual(nest.in.y, 4);
    assertEqual(arr[0], 0); assertEqual(arr[2], 5); assertEqual(arr[4], 0);
    assertEqual(arr2[0], 1); assertEqual(arr2[1], 0); assertEqual(arr2[3], 4); assertEqual(arr2[4], 5);
    assertEqual(back_arr[0], 0); assertEqual(back_arr[1], 1); assertEqual(back_arr[3], 3);
    assertEqual(sarr[0].x, 1); assertEqual(sarr[1].y, 0); assertEqual(sarr[2].y, 2);
    assertEqual(d2[1][2], 6); assertEqual(d2[0][1], 2); assertEqual(d2[0][0], 0);
    assertEqual(sp.x, 1); assertEqual(sp.y, 0); assertEqual(sp.z, 3);
    assertEqual(sa[1], 2); assertEqual(sa[4], 9); assertEqual(sa[0], 0);
    (void)guard;
}

/* Initialisers made only of bitfields still need their commas.
   A backward bitfield designator stays rejected. A zero-width bitfield
   is not a designator case: sccz80 keeps it as a member. */
struct BfOnly { unsigned a : 2; unsigned b : 2; unsigned c : 3; };
static struct BfOnly g_bf = { 1, 2, 3 };

struct BfMix { int x; unsigned a : 2; unsigned b : 3; int y; };

static void bitfield_lists(void)
{
    struct BfOnly l = { 3, 1, 5 };
    struct BfOnly part = { 2 };
    struct BfMix m = { 7, 1, 5, 9 };
    struct BfMix md = { .a = 3, .y = 4 };
    int guard = 0x1234;
    assertEqual(l.a, 3); assertEqual(l.b, 1); assertEqual(l.c, 5);
    assertEqual(part.a, 2); assertEqual(part.b, 0); assertEqual(part.c, 0);
    assertEqual(m.x, 7); assertEqual(m.a, 1); assertEqual(m.b, 5); assertEqual(m.y, 9);
    assertEqual(md.x, 0); assertEqual(md.a, 3); assertEqual(md.b, 0); assertEqual(md.y, 4);
    assertEqual(guard, 0x1234);
    assertEqual(g_bf.a, 1); assertEqual(g_bf.b, 2); assertEqual(g_bf.c, 3);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Designated initialisers");
    suite_add_test(globals);
    suite_add_test(locals);
    suite_add_test(bitfield_lists);
    return suite_run();
}
