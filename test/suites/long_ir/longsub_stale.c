/* A long updated by `x -= K` in place, right after an add left its value in
 * registers without writing its slot: the in-place subtract has to see the
 * register value, not the stale slot. Several longs live across a call, so
 * the add result is not written back.
 */
#include "test.h"
#include <stdint.h>

static uint32_t gv;
static uint32_t callee(uint32_t d) { gv += d; return gv; }
static volatile uint32_t A0 = 0x12345678UL, C0 = 0x0001FFFFUL, FF = 0xA5A55A5AUL;
static volatile int32_t B0 = -70000L;
static uint32_t out_r, out_want;

static void calc(void)
{
    uint32_t want_r, a0 = A0, c0 = C0, ff = FF;
    int32_t b0 = B0;
    uint32_t r = a0;
    r += (uint32_t)b0;
    uint32_t a1 = a0 + 7;
    r ^= c0;
    uint32_t c1 = r + ff;
    r += a1 + 1UL + 1000UL;
    r -= 70000UL;
    want_r = r + c1 + ff;
    (void)callee(7);
    out_r = r;
    out_want = want_r;
}

static void t(void)
{
    calc();
    assertEqual(out_r == 0x246603efUL, 1);
    assertEqual(out_want == 0x81e3739aUL, 1);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("long subtract in place");
    suite_add_test(t);
    return suite_run();
}
