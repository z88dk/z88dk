/* [rearb-margin] The re-arbitration renders a function twice, with the allocator's
   DE choice and with the vetoed one, and keeps the vetoed render when its tick
   estimate is no slower (it used to need 8% less). m4josephus's josephus_no_mod:
   the estimate says the vetoed render is 2.7% faster, and it runs 4.5% faster
   (survivor in IY, `add iy,de`, instead of a stack slot read and written every
   trip). The asm check in the Makefile looks for `add iy,de` on z80.
 */
#include "test.h"

static unsigned int josephus_no_mod(unsigned int people, unsigned int step)
{
    unsigned int survivor = 0, n;
    for (n = 1; n <= people; n++) {
        survivor += step;
        while (survivor >= n) survivor -= n;
    }
    return survivor;
}

static void test_rearbmargin(void)
{
    unsigned int i, total = 0;
    for (i = 1; i <= 12; i++) total += josephus_no_mod(400U + i * 13U, i + 2U);
    Assert(josephus_no_mod(7, 3) == 3U, "7,3");
    Assert(josephus_no_mod(41, 3) == 30U, "41,3");
    Assert(total == 2947u, "total");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Re-arbitration margin");
    suite_add_test(test_rearbmargin);
    return suite_run();
}
