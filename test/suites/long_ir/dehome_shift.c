/* A word counter held in DE across a loop that shifts a parameter in place. In sp mode the shifted value is stored
 * back to its stack slot through store_hl, which stages the value in DE: the loop counter was thought to survive
 * the shift and came back as an address (trailing_zeros(0x80) was 65196 instead of 7).
 */
#include "test.h"

__attribute__((noinline)) unsigned trailing_zeros(unsigned v)
{
    unsigned n = 0;
    if (!v)
        return 16;
    while (!(v & 1)) {
        v >>= 1;
        n++;
    }
    return n;
}

__attribute__((noinline)) unsigned leading_zeros(unsigned v)
{
    unsigned n = 0;
    if (!v)
        return 16;
    while (!(v & 0x8000u)) {
        v <<= 1;
        n++;
    }
    return n;
}

__attribute__((noinline)) unsigned width(unsigned v)
{
    unsigned n = 0;
    while (v) {
        v >>= 1;
        n++;
    }
    return n;
}

static void test_shift_in_place(void)
{
    assertEqual(trailing_zeros(0x80u), 7);
    assertEqual(trailing_zeros(1u), 0);
    assertEqual(trailing_zeros(0x8000u), 15);
    assertEqual(trailing_zeros(0u), 16);
    assertEqual(leading_zeros(1u), 15);
    assertEqual(leading_zeros(0x4000u), 1);
    assertEqual(leading_zeros(0x8000u), 0);
    assertEqual(leading_zeros(0u), 16);
    assertEqual(width(0u), 0);
    assertEqual(width(0x80u), 8);
    assertEqual(width(0xffffu), 16);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("DE home across an in-place shift");
    suite_add_test(test_shift_in_place);
    return suite_run();
}
