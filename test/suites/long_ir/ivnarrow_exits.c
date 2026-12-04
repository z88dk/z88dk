/* A narrowed loop counter and a byte home held in a register must stay exact.
 *
 *  up_cond/up_side   a compare against a small constant sits in the header or
 *                    body but does not end the loop: the counter runs past it
 *  up_inner          the step sits in a nested loop and runs many times per test
 *  dn_neg/dn_neg2    a down counter that goes negative
 *  dn_latch          the latch tests the counter but does not stop at zero
 *  up_le/up_le2      bounds at the byte edge
 *  mid_exit          a byte counter and a word accumulator, left through a
 *                    compare-and-branch that takes the loop-back edge
 */
#include "test.h"
static int gs, gi;
static void up_cond(void) { int i = 0, s = 0; do { if (i < 10) s++; i++; } while (i < 1000); gs = s; gi = i; }
static void up_inner(int k) { int i = 0; while (i < 100) { while (k > 0) { i++; k--; } if (i < 100) break; } gs = 0; gi = i; }
static void up_side(void) { int i = 0, s = 0; for (;;) { if (i < 50) s++; i++; if (i == 300) break; } gs = s; gi = i; }
static void dn_neg(void) { int n = 5, s = 0; do { if (n) s++; n--; } while (n > -300); gs = s; gi = n; }
static void dn_neg2(void) { int n = 5, s = 0; for (;;) { if (n > 0) s++; n--; if (n < -300) break; } gs = s; gi = n; }
static void dn_latch(void) { int c = 10, s = 0; do { c--; if (c) s++; } while (c > -100 && c != -50); gs = s; gi = c; }
static void up_le(void) { int i, s = 0; for (i = 0; i <= 254; i++) s++; gs = s; gi = i; }
static void up_le2(void) { int i, s = 0; for (i = 0; i <= 255; i++) s++; gs = s; gi = i; }
static void up_start(void) { int i = 250, s = 0; do { s++; i++; } while (i < 300); gs = s; gi = i; }
static void mid_exit(void) { int i = 0, s = 0; while (i < 200) { s++; i++; if (s > 150) break; } gs = s; gi = i; }

#define CK(f, S, I) do { f; assertEqual(gs, S); assertEqual(gi, I); } while (0)
static void t(void)
{
    CK(up_cond(), 10, 1000);
    CK(up_inner(300), 0, 300);
    CK(up_side(), 50, 300);
    CK(dn_neg(), 304, -300);
    CK(dn_neg2(), 5, -301);
    CK(dn_latch(), 59, -50);
    CK(up_le(), 255, 255);
    CK(up_le2(), 256, 256);
    CK(up_start(), 50, 300);
    CK(mid_exit(), 151, 151);
}
int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("loop counter narrowing");
    suite_add_test(t);
    return suite_run();
}
