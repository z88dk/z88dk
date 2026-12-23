/* Storing an 8-byte, 4-byte or double value through a fixed frame address (a constant array index, a
   struct member, *p of a local). The 8-byte store loaded the value through HL and then took HL to be
   the address still, so it wrote back to the source. With --math-mbf32 a global read in place was
   block-copied from a slot it never had. */
#include "test.h"

#define NI __attribute__((noinline))

typedef unsigned long long u64;
typedef unsigned long u32;

#define FORMS(T, P, V)                                                                          \
    static T P##_g, P##_ga[3];                                                                  \
    NI static T P##_const(T x) { T a[2]; a[0] = x; return a[0]; }                               \
    NI static T P##_idx1(T x) { T a[2]; a[1] = x; return a[1]; }                                \
    NI static T P##_var(T x, int i) { T a[2]; a[i] = x; return a[i]; }                          \
    NI static T P##_fromg(void) { T a[2]; a[0] = P##_g; return a[0]; }                          \
    NI static T P##_expr(T x) { T a[2]; a[0] = x + 0; return a[0]; }                            \
    NI static T P##_lit(void) { T a[2]; a[0] = V; return a[0]; }                                \
    NI static void P##_thru(T *p, T x) { *p = x; }                                              \
    NI static T P##_thrul(T x) { T t = 0; T *p = &t; *p = x; return t; }                        \
    NI static T P##_member(T x) { struct { int k; T v; } s; s.v = x; return s.v; }              \
    NI static T P##_two(T x) { T a[2]; a[0] = x; a[1] = x; return a[0] + a[1]; }                \
    NI static T P##_glob(T x) { P##_ga[1] = x; return P##_ga[1]; }                              \
    NI static T P##_pidx(T *p, T x) { p[1] = x; return p[1]; }                                  \
    static void test_##P(void)                                                                  \
    {                                                                                           \
        T x = V, b[3];                                                                          \
        P##_g = x;                                                                              \
        Assert(P##_const(x) == x, "a[0] = param");                                              \
        Assert(P##_idx1(x) == x, "a[1] = param");                                               \
        Assert(P##_var(x, 1) == x, "a[i] = param");                                             \
        Assert(P##_fromg() == x, "a[0] = global");                                              \
        Assert(P##_expr(x) == x, "a[0] = expression");                                          \
        Assert(P##_lit() == x, "a[0] = literal");                                               \
        P##_g = 0;                                                                              \
        P##_thru(&P##_g, x);                                                                    \
        Assert(P##_g == x, "*p = param");                                                       \
        Assert(P##_thrul(x) == x, "*p of a local");                                             \
        Assert(P##_member(x) == x, "member = param");                                           \
        Assert(P##_two(x) == x + x, "both elements");                                           \
        Assert(P##_glob(x) == x, "global element");                                             \
        Assert(P##_pidx(b, x) == x, "p[1] = param");                                            \
    }

FORMS(u64, q, 0x1122334455667788ULL)
FORMS(u32, l, 0x11223344UL)
FORMS(double, d, 1234.5)

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Wide stores through fixed frame addresses");
    suite_add_test(test_q);
    suite_add_test(test_l);
    suite_add_test(test_d);
    return suite_run();
}
