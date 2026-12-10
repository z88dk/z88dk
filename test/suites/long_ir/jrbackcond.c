/* [jr-back-cond] A loop's bottom test is taken on every trip but the last, so on
   z80 / z80n it stays `jp cc` (10 T) instead of being relaxed to `jr cc` (12 T
   when taken). Only a branch back to the head of a one-latch loop over a real
   back edge counts: an inner loop's exit into the outer latch, or a switch's
   range check back to an interpreter's dispatch, is relaxed as before. count()
   is m4vcfe's countup next to a long counter; mixed() runs long arithmetic in a
   loop. [bc-ranged-long] count()'s counter is born after the long store and
   dies before the long add, so it may take BC although the function handles a
   long. The asm checks are in the Makefile.
 */
#include "test.h"

#define NI __attribute__((noinline))

static volatile unsigned long calls;
static unsigned long acc;

NI unsigned int count(void)
{
    unsigned int i, r;
    calls = 0;                       /* the long op comes before i is born */
    i = 0;
    do i++; while (i <= 9999);
    r = (i == 10000u) ? 7u : 3u;     /* i dies here, before the long op */
    calls = calls + 5u;
    return r;
}

NI unsigned int mixed(unsigned int n)
{
    unsigned int i, s = 0;
    acc = 1;
    for (i = 0; i < n; i++) {
        acc = acc * 3u + i;          /* long ops while i and s are live */
        s += (unsigned int)(acc >> 7);
    }
    return s;
}

static void test_ranged(void)
{
    Assert(count() == 7u, "count");
    Assert(calls == 5ul, "calls");
    Assert(mixed(20) == 23390u, "mixed");
    Assert(acc == 63513195ul, "acc");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("loop back edges beside long arithmetic");
    suite_add_test(test_ranged);
    return suite_run();
}
