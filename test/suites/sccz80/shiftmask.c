/* A small constant inside the count is not the shifted value.
   `0u << (v & 31u)` is 0. `5u << (v & 31u)` shifts 5. The same
   push is a division: `5u / (v | 1u)` divides 5. v is volatile so
   the count is not folded. */
#include "test.h"
#include <stdint.h>

static volatile uint32_t v;

static uint32_t shl_zero(void)
{
    return 0u << (v & 31u);
}

static uint32_t shl_five(void)
{
    return 5u << (v & 31u);
}

static uint32_t shl_plain(void)
{
    return 0u << v;
}

static uint32_t div_five(void)
{
    return 5u / (v | 1u);
}

static void test_shiftmask(void)
{
    v = 0;
    assertEqual(shl_zero(), 0u);
    assertEqual(shl_five(), 5u);
    assertEqual(shl_plain(), 0u);
    assertEqual(div_five(), 5u);
    v = 1;
    assertEqual(shl_zero(), 0u);
    assertEqual(shl_five(), 10u);
    assertEqual(div_five(), 5u);
    v = 4;
    assertEqual(shl_five(), 80u);
    assertEqual(div_five(), 1u);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("constant left shift pushes the left value");
    suite_add_test(test_shiftmask);
    return suite_run();
}
