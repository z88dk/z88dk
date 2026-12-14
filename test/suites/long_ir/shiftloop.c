/* A loop-carried value that is only shifted and tested takes the DE home while
 * the accumulator rides BC: the popcount shape. The value must be shifted in
 * place in DE (`ld hl,de / srl h / rr l / ex de,hl`) and read as a byte through
 * E, with no stack parking in the loop.
 */
#include "test.h"

static unsigned int popcount(unsigned int value)
{
    unsigned int count = 0;
    while (value) {
        count += value & 1U;
        value >>= 1;
    }
    return count;
}

static void check_popcount(void)
{
    assertEqual(popcount(0U), 0U);
    assertEqual(popcount(0x8000U), 1U);
    assertEqual(popcount(0xF0F0U), 8U);
    assertEqual(popcount(0x1234U), 5U);
    assertEqual(popcount(0xFFFFU), 16U);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("shift-and-test loop home");
    suite_add_test(check_popcount);
    return suite_run();
}
