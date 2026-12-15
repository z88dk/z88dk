/* Designated initialisers: struct fields in any order, array indices, GNU
 * ranges, chains like .a.b / [1].x / .v[2], positional continuation after a
 * designator, overrides, unsized arrays. Globals are emitted as data in
 * offset order; locals go through the positional AST init list. */
#include "test.h"

struct S  { int a, b, c; };
struct In { int x, y; };
struct N  { int id; struct In in; int v[3]; };
struct P  { char c; long l; int i; };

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
}

/* ---- block scope ---- */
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

    assertEqual(fwd.a, 0);  assertEqual(fwd.b, 2);  assertEqual(fwd.c, 0);
    assertEqual(back.a, 1); assertEqual(back.b, 0); assertEqual(back.c, 3);
    assertEqual(mid.a, 1);  assertEqual(mid.b, 9);  assertEqual(mid.c, 0);
    assertEqual(nest.id, 7); assertEqual(nest.in.x, 0); assertEqual(nest.in.y, 4);
    assertEqual(arr[0], 0); assertEqual(arr[2], 5); assertEqual(arr[4], 0);
    assertEqual(arr2[0], 1); assertEqual(arr2[1], 0); assertEqual(arr2[3], 4); assertEqual(arr2[4], 5);
    assertEqual(back_arr[0], 0); assertEqual(back_arr[1], 1); assertEqual(back_arr[3], 3);
    assertEqual(sarr[0].x, 1); assertEqual(sarr[1].y, 0); assertEqual(sarr[2].y, 2);
    assertEqual(d2[1][2], 6); assertEqual(d2[0][1], 2); assertEqual(d2[0][0], 0);
    (void)guard;
}

/* Initialisers made only of bitfields still need their commas */
struct BfOnly { unsigned a : 2; unsigned b : 2; unsigned c : 3; };
struct BfZero { unsigned a : 2; char : 0; unsigned b : 2; };
static struct BfOnly g_bf = { 1, 2, 3 };
static struct BfZero g_bz = { 1, 2 };

struct BfMix { int x; unsigned a : 2; unsigned b : 3; int y; };
static struct BfMix g_bm = { .x = 1, .a = 2, .b = 3, .y = 4 };

static void bitfield_lists(void)
{
    struct BfOnly l = { 3, 1, 5 };
    struct BfOnly part = { 2 };
    struct BfMix m = { 7, 1, 5, 9 };
    struct BfZero z = { 2, 1 };
    struct BfMix md = { .a = 3, .y = 4 };
    struct BfMix dd = { .a = 3, .b = 5, .y = 4 };
    int guard = 0x1234;
    assertEqual(l.a, 3); assertEqual(l.b, 1); assertEqual(l.c, 5);
    assertEqual(part.a, 2); assertEqual(part.b, 0); assertEqual(part.c, 0);
    assertEqual(m.x, 7); assertEqual(m.a, 1); assertEqual(m.b, 5); assertEqual(m.y, 9);
    assertEqual(md.x, 0); assertEqual(md.a, 3); assertEqual(md.b, 0); assertEqual(md.y, 4);
    assertEqual(dd.x, 0); assertEqual(dd.a, 3); assertEqual(dd.b, 5); assertEqual(dd.y, 4);
    assertEqual(g_bm.x, 1); assertEqual(g_bm.a, 2); assertEqual(g_bm.b, 3); assertEqual(g_bm.y, 4);
    assertEqual(guard, 0x1234);
    assertEqual(g_bf.a, 1); assertEqual(g_bf.b, 2); assertEqual(g_bf.c, 3);
    assertEqual(g_bz.a, 1); assertEqual(g_bz.b, 2);
    assertEqual((int)sizeof(struct BfZero), 2);     /* `: 0` takes no space of its own */
    assertEqual(z.a, 2); assertEqual(z.b, 1);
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
