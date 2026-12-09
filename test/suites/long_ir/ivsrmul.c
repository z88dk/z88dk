/* [ivsr-mul] `k * N` in a loop, with k a counter that steps by one and N unchanged in the
   loop, is kept as a running sum: s = k * N, `s += N` after the step. Each shape is
   summed through the running form and checked against the same sum on a volatile 32-bit
   value, which keeps the multiply. Counters of 16 and 32 bits, starts at 0 and 1, up and
   down, a bound and an N that wrap 16 bits, and loops where N changes or the counter
   steps between its truncation and the use (which must stay a multiply). */
#include "test.h"

#define NI __attribute__((noinline))

typedef unsigned long u32;

static volatile u32 vn;
static unsigned fails;

static void chk(unsigned got, unsigned want, unsigned n)
{
    if (got != want) fails |= 1u << n;
}

/* 32-bit counter read through a truncation (CoreMark's B[k*N+j]) */
NI static unsigned sum_u32(u32 n, unsigned j)
{
    u32 k;
    unsigned t = 0;
    for (k = 0; k < n; k++) t += (unsigned)(k * n + j);
    return t;
}

/* 16-bit counter, starts at 1 */
NI static unsigned sum_from1(unsigned n, unsigned cnt)
{
    unsigned k, t = 0;
    for (k = 1; k <= cnt; k++) t += k * n;
    return t;
}

/* counting down */
NI static unsigned sum_down(unsigned n, unsigned cnt)
{
    unsigned k, t = 0;
    for (k = cnt; k != 0; k--) t += k * n;
    return t;
}

/* two products of the same counter and N share one running sum */
NI static unsigned sum_two(unsigned n, unsigned cnt)
{
    unsigned k, t = 0;
    for (k = 0; k < cnt; k++) t += (k * n) ^ (k * n + 3);
    return t;
}

/* N changes in the loop: a multiply each trip */
NI static unsigned sum_nvar(unsigned n, unsigned cnt)
{
    unsigned k, t = 0;
    for (k = 0; k < cnt; k++) { t += k * n; n += 3; }
    return t;
}

/* the counter steps between its read and the multiply's use */
NI static unsigned sum_stepped(unsigned n, unsigned cnt)
{
    unsigned k, t = 0;
    for (k = 0; k < cnt; k++) {
        unsigned old = k;
        k++;
        t += old * n;
    }
    return t;
}

/* a step of two: not reduced, still right */
NI static unsigned sum_step2(unsigned n, unsigned cnt)
{
    unsigned k, t = 0;
    for (k = 0; k < cnt; k += 2) t += k * n;
    return t;
}

static unsigned ref_sum(unsigned n, unsigned cnt, unsigned start, int dir)
{
    volatile u32 m = n;
    u32 k, t = 0;
    if (dir > 0) for (k = start; k < cnt + (start ? 1 : 0); k++) t += k * m;
    else for (k = cnt; k != 0; k--) t += k * m;
    return (unsigned)t;
}

static void test_ivsrmul(void)
{
    static const unsigned ns[] = { 0, 1, 2, 7, 100, 255, 256, 1000, 0x7FFF, 0x8000, 0xFFFF, 40000 };
    unsigned i, c;

    fails = 0;
    for (i = 0; i < sizeof ns / sizeof ns[0]; i++)
        for (c = 0; c < 40; c += 7) {
            unsigned n = ns[i], want;
            volatile u32 m = n;
            u32 k;
            unsigned t;

            /* sum_u32 takes one value as bound and N */
            vn = c;
            t = 0;
            for (k = 0; k < c; k++) t += (unsigned)(k * vn + 5);
            chk(sum_u32(c, 5), t, 0);
            chk(sum_from1(n, c), ref_sum(n, c, 1, 1), 1);
            chk(sum_down(n, c), ref_sum(n, c, 0, -1), 2);
            want = 0;
            for (k = 0; k < c; k++) want += (unsigned)((k * m) ^ (k * m + 3));
            chk(sum_two(n, c), want, 3);
            want = 0;
            { unsigned nn = n; for (k = 0; k < c; k++) { want += (unsigned)(k * nn); nn += 3; } }
            chk(sum_nvar(n, c), want, 4);
            want = 0;
            for (k = 0; k < c; k += 2) want += (unsigned)(k * m);
            chk(sum_stepped(n, c), want, 5);
            chk(sum_step2(n, c), want, 6);
        }
    Assert(fails == 0, "running-sum products");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Counter times invariant");
    suite_add_test(test_ivsrmul);
    return suite_run();
}
