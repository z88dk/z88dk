/* A width-4 slot-sharing MOV must make the same HL-cache decision in both
 * lazy-spill passes.  The ternary puts a word in the frame's offset-0 slot;
 * the later volatile load (vm1) shares that slot.  In pass 1 the live TOS
 * store pops DE, clearing the DEHL cache that holds n, so the following
 * width-4 MOV takes the slot-sharing no-op and leaves vm1 in HL.  In pass 2
 * the dead store is elided and DEHL still names n; the old cache-presence
 * test made the MOV emit a DEHL reload that clobbered vm1, so the shift
 * reloaded the elided slot and used a stale value.  The shared slot is
 * coherent, so the no-op must fire in pass 2 as well.
 */
#include "test.h"

static volatile unsigned char vone = 1;
static volatile unsigned char vuc = 200;
static volatile int vm1 = -1;

static unsigned char tern_unop(unsigned char c, unsigned char x)
{
    return c ? ~x : -x;
}

static unsigned long shr_wide_count(int a, unsigned long n)
{
    return a >> n;
}

static void check_spillparity(void)
{
    assertEqual(tern_unop(vone, vuc), 55);
    {
        volatile unsigned long n = 1;
        assertEqual(shr_wide_count(vm1, n), 4294967295UL);
    }
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Lazy-spill dead-store cache parity");
    suite_add_test(check_spillparity);
    return suite_run();
}
