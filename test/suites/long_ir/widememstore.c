/* A long loaded through a pointer, stored to a global by the next operation and
 * read again later in the block, is not kept in a frame slot: the store takes it
 * from the registers and the later reader reads the global. The load through
 * the pointer was skipped as though the value were read in place from a global,
 * so the store wrote the global's old contents back onto itself and the later
 * reader saw a stale value.
 */

#include "test.h"

static unsigned long ua, ub, uc;
static unsigned long vals[] = { 0UL, 1UL, 255UL, 65536UL, 0x12345678UL, 0xffffffffUL };

static int run(void)
{
    int bad = 0, i, j;

    for (i = 0; i < 6; i++)
        for (j = 0; j < 6; j++) {
            ua = vals[i];
            ub = vals[j];                    /* load through a pointer, stored */
            uc = ua + ub;                    /* ... then read again here */
            ua = uc - ub;
            if (ua != vals[i]) bad++;
            if (uc != vals[i] + vals[j]) bad++;
        }
    return bad;
}

static void test_widememstore(void)
{
    Assert(run() == 0, "pointer load stored to a global, read again later");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("wide-mem stored copy");
    suite_add_test(test_widememstore);
    return suite_run();
}
