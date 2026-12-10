/* A chain of word additions homed in IY must be made of fresh partials. The
 * chain `t = a + b; s = s + t` is not one: `s` is live before it, and homing
 * `t` in IY overwrote it, so with four such accumulations in one loop body the
 * last was added to itself (`add iy,iy`). The loop is checked against the same
 * sums made through out-of-line functions.
 */
#include "test.h"
#define PA 1
#define PB 1
#define PC 1
#define PD 1
#define STREAM 700
#define REPS 4
__attribute__((noinline)) static unsigned int udiv(unsigned int v)
{
    unsigned int acc = 0;
    acc = (unsigned int)(acc + (v / 2u) + (v % 2u));
    acc = (unsigned int)(acc + (v / 8u) + (v % 8u));
    acc = (unsigned int)(acc + (v / 64u) + (v % 64u));
    acc = (unsigned int)(acc + (v / 256u) + (v % 256u));
    return acc & 0xffffu;
}
__attribute__((noinline)) static int sdiv(int v)
{
    int acc = 0;
    acc += (v / 2) + (v % 2);
    acc += (v / 8) + (v % 8);
    acc += (v / 64) + (v % 64);
    return acc;
}
__attribute__((noinline)) static int kmul(int v)
{
    int acc = 0;
    acc += v * 2; acc += v * 3; acc += v * 8; acc += v * 10; acc += v * 25;
    return acc;
}
__attribute__((noinline)) static int kmix(int v) { return ((v / 4) * 6) + ((v / 16) * 3); }

static unsigned int ref(void)
{
    unsigned int chk = 0, seed = 0x6E13u;
    int r, i;
    for (r = 0; r < REPS; r++)
        for (i = 0; i < STREAM; i++) {
            unsigned int u; int s;
            seed = (unsigned int)((seed * 25173u + 13849u) & 0xffffu);
            u = seed; s = (int)(seed & 1023u) - 512;
            if (PA) chk = (unsigned int)(chk + udiv(u));
            if (PB) chk = (unsigned int)(chk + (unsigned int)(sdiv(s) & 0xffff));
            if (PC) chk = (unsigned int)(chk + (unsigned int)(kmul(s) & 0xffff));
            if (PD) chk = (unsigned int)(chk + (unsigned int)(kmix(s) & 0xffff));
            chk &= 0xffffu;
        }
    return chk;
}
static unsigned int cand(void)
{
    unsigned int chk = 0, seed = 0x6E13u;
    int r, i;
    for (r = 0; r < REPS; r++)
        for (i = 0; i < STREAM; i++) {
            unsigned int u; int s;
            unsigned int uacc = 0; int sacc = 0, kacc = 0, kmx;
            seed = (unsigned int)((seed * 25173u + 13849u) & 0xffffu);
            u = seed; s = (int)(seed & 1023u) - 512;
#if PA
            uacc = (unsigned int)(uacc + (u / 2u) + (u % 2u));
            uacc = (unsigned int)(uacc + (u / 8u) + (u % 8u));
            uacc = (unsigned int)(uacc + (u / 64u) + (u % 64u));
            uacc = (unsigned int)(uacc + (u / 256u) + (u % 256u));
            chk = (unsigned int)(chk + (uacc & 0xffffu));
#endif
#if PB
            sacc += (s / 2) + (s % 2);
            sacc += (s / 8) + (s % 8);
            sacc += (s / 64) + (s % 64);
            chk = (unsigned int)(chk + (unsigned int)(sacc & 0xffff));
#endif
#if PC
            kacc += s * 2; kacc += s * 3; kacc += s * 8; kacc += s * 10; kacc += s * 25;
            chk = (unsigned int)(chk + (unsigned int)(kacc & 0xffff));
#endif
#if PD
            kmx = ((s / 4) * 6) + ((s / 16) * 3);
            chk = (unsigned int)(chk + (unsigned int)(kmx & 0xffff));
#endif
            (void)uacc; (void)sacc; (void)kacc; (void)kmx;
            chk &= 0xffffu;
        }
    return chk;
}
static void t(void) { assertEqual(cand(), ref()); }
int main(int argc, char *argv[]) { (void)argc; (void)argv; suite_setup("IY reduction chain"); suite_add_test(t); return suite_run(); }
