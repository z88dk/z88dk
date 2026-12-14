/* Kernighan popcount: while (value) { value &= value - 1; count++; }.
 * The loop value is both the parameter and a reduction accumulator, so it
 * takes the general DE home (de-param-acc) and the bit-clear fuses into one
 * in-register sequence (dec hl; and l; and h) with no slot traffic; the
 * counter rides BC and steps in place (inc bc).
 */
#include "test.h"

static unsigned int popcount_kernighan(unsigned int value)
{
    unsigned int count = 0;
    while (value) {
        value &= value - 1U;
        count++;
    }
    return count;
}

static unsigned int clear_all(unsigned int value)
{
    while (value)
        value &= value - 1U;
    return value;
}

/* The same bit-clear on a local accumulator (no parameter): the accumulator
 * picker already offers this value the DE home; the fused pair must fire too. */
static unsigned int kern_steps(unsigned int x)
{
    unsigned int v = x;
    unsigned int steps = 0;
    while (v) {
        v &= v - 1U;
        steps++;
    }
    return steps;
}

static void check_kernighan(void)
{
    assertEqual(popcount_kernighan(0U), 0U);
    assertEqual(popcount_kernighan(0x8000U), 1U);
    assertEqual(popcount_kernighan(0xF0F0U), 8U);
    assertEqual(popcount_kernighan(0x1234U), 5U);
    assertEqual(popcount_kernighan(0xFFFFU), 16U);
    assertEqual(clear_all(0x1234U), 0U);
    assertEqual(clear_all(0U), 0U);
    assertEqual(kern_steps(0xF0F0U), 8U);
    assertEqual(kern_steps(0x8000U), 1U);
    assertEqual(kern_steps(0U), 0U);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Kernighan bit-clear loop home");
    suite_add_test(check_kernighan);
    return suite_run();
}
