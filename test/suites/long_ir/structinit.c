/* Struct and union definition and initialisation: a tag defined twice with the
 * same content (C23, N3037), anonymous members that take part in initialisation
 * (N3451), brace elision, and a designator naming any union member. */
#include "test.h"

struct Same { int x; char y; };
struct Same { int x; char y; };
union  SU   { int i; char c; };
union  SU   { int i; char c; };

struct P { int x, y; };
struct Q { struct P p; int z; };
struct R { int a[2]; int b; };
struct A { int a; union { int b; char c; }; int d; };
struct B { struct { int x, y; }; struct { int z; }; };
union  U { int i; char c; };
struct W { int a; union U v; int e; };

struct Q  g_q = { 1, 2, 3 };
struct Q  g_q2 = { 1, 2, 3, };
struct Q  g_q3 = { { 1, 2 }, 3 };
struct R  g_r = { 1, 2, 3 };
struct A  g_a = { 1, 2, 3 };
struct A  g_ab = { 1, {2}, 3 };
struct A  g_ad = { .a = 1, .b = 2, .d = 3 };
struct A  g_ac = { 1, .c = 7, 3 };
struct B  g_b = { 1, 2, 3 };
struct B  g_bb = { {1, 2}, {3} };
struct B  g_bd = { .x = 1, .z = 3 };
union  U  g_uc = { .c = 5 };
struct W  g_w = { 1, { .c = 4 }, 2 };
struct P  g_pa[2] = { 1, 2, 3, 4 };
struct P  g_pb[3] = { 1, 2, { 3, 4 }, 5 };
int       g_m[2][2] = { 1, 2, 3, 4 };

static void same_tags(void)
{
    struct Same s = { 4, 5 };
    union SU    u = { 6 };

    assertEqual(s.x, 4);  assertEqual(s.y, 5);
    assertEqual(u.i, 6);
    assertEqual(sizeof(struct Same), 3);
}

static void block_tags(void)
{
    struct L1 { int a; };
    struct L2 { int b; };
    struct L1 p = { 1 };
    struct L2 q = { 2 };

    assertEqual(p.a, 1);  assertEqual(q.b, 2);
}

static void globals(void)
{
    assertEqual(g_q.p.x, 1);  assertEqual(g_q.p.y, 2);  assertEqual(g_q.z, 3);
    assertEqual(g_q2.p.y, 2); assertEqual(g_q2.z, 3);
    assertEqual(g_q3.p.y, 2); assertEqual(g_q3.z, 3);
    assertEqual(g_r.a[0], 1); assertEqual(g_r.a[1], 2); assertEqual(g_r.b, 3);
    assertEqual(g_a.a, 1);  assertEqual(g_a.b, 2);  assertEqual(g_a.d, 3);
    assertEqual(g_ab.b, 2); assertEqual(g_ab.d, 3);
    assertEqual(g_ad.a, 1); assertEqual(g_ad.b, 2); assertEqual(g_ad.d, 3);
    assertEqual(g_ac.a, 1); assertEqual(g_ac.c, 7); assertEqual(g_ac.d, 3);
    assertEqual(g_b.x, 1);  assertEqual(g_b.y, 2);  assertEqual(g_b.z, 3);
    assertEqual(g_bb.y, 2); assertEqual(g_bb.z, 3);
    assertEqual(g_bd.x, 1); assertEqual(g_bd.y, 0); assertEqual(g_bd.z, 3);
    assertEqual(g_uc.c, 5);
    assertEqual(g_w.a, 1);  assertEqual(g_w.v.c, 4); assertEqual(g_w.e, 2);
    assertEqual(g_pa[0].y, 2); assertEqual(g_pa[1].x, 3); assertEqual(g_pa[1].y, 4);
    assertEqual(g_pb[1].x, 3); assertEqual(g_pb[1].y, 4); assertEqual(g_pb[2].x, 5);
    assertEqual(g_pb[2].y, 0);
    assertEqual(g_m[0][1], 2); assertEqual(g_m[1][0], 3); assertEqual(g_m[1][1], 4);
}

static void locals(void)
{
    volatile int v = 9;
    struct Q  q = { 1, 2, 3 };
    struct Q  q2 = { 1, 2, v, };
    struct R  r = { 1, v, 3 };
    struct A  a = { 1, 2, 3 };
    struct A  ab = { 1, {2}, v };
    struct A  ad = { .a = 1, .b = 2, .d = 3 };
    struct A  ac = { 1, .c = 7, 3 };
    struct A  am = { .b = 9 };
    struct B  b = { 1, 2, 3 };
    struct B  bd = { .x = 1, .z = 3 };
    union  U  uc = { .c = 5 };
    struct W  w = { 1, { .c = 4 }, 2 };
    struct P  pa[2] = { 1, 2, 3, v };
    int       m[2][2] = { 1, 2, 3, 4 };

    assertEqual(q.p.y, 2);  assertEqual(q.z, 3);
    assertEqual(q2.p.y, 2); assertEqual(q2.z, 9);
    assertEqual(r.a[1], 9); assertEqual(r.b, 3);
    assertEqual(a.b, 2);    assertEqual(a.d, 3);
    assertEqual(ab.b, 2);   assertEqual(ab.d, 9);
    assertEqual(ad.a, 1);   assertEqual(ad.b, 2);   assertEqual(ad.d, 3);
    assertEqual(ac.c, 7);   assertEqual(ac.d, 3);
    assertEqual(am.a, 0);   assertEqual(am.b, 9);   assertEqual(am.d, 0);
    assertEqual(b.y, 2);    assertEqual(b.z, 3);
    assertEqual(bd.y, 0);   assertEqual(bd.z, 3);
    assertEqual(uc.c, 5);
    assertEqual(w.v.c, 4);  assertEqual(w.e, 2);
    assertEqual(pa[1].x, 3); assertEqual(pa[1].y, 9);
    assertEqual(m[1][0], 3); assertEqual(m[1][1], 4);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Struct definition and initialisation");
    suite_add_test(same_tags);
    suite_add_test(block_tags);
    suite_add_test(globals);
    suite_add_test(locals);
    return suite_run();
}
