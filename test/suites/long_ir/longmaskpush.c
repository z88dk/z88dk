/* A long copy whose only use is a masked test that feeds a branch
 * (`old = c; ...; if (old & 0x8000UL)`): the test reads the copy's byte from
 * its frame slot, so the long-push staging must not push that copy (a push
 * leaves the slot unwritten and the test read the reserved frame).
 */
#include "test.h"

#define NI __attribute__((noinline))

NI static unsigned long step(unsigned long c)
{
    unsigned long old = c;
    c = (c << 1) & 0xFFFFUL;
    if (old & 0x8000UL) c = (c | 0x0101UL) & 0xFFFFUL;
    return c;
}

NI static unsigned long step_bit0(unsigned long c)
{
    unsigned long old = c;
    c = (c >> 1) & 0xFFFFUL;
    if (old & 1UL) c = c ^ 0x8408UL;
    return c;
}

NI static unsigned long step_high(unsigned long c)
{
    unsigned long old = c;
    c = c + 3UL;
    if (old & 0x80000000UL) c = c ^ 1UL;
    return c;
}

static void test_masked_copy(void)
{
    Assert(step(0xB4E1UL) == 0x69C3UL, "bit 15 set takes the or");
    Assert(step(0x34E1UL) == 0x69C2UL, "bit 15 clear skips it");
    Assert(step(0x00018000UL) == 0x0101UL, "upper bits ignored");
    Assert(step_bit0(0x0003UL) == 0x8409UL, "bit 0 set");
    Assert(step_bit0(0x0002UL) == 0x0001UL, "bit 0 clear");
    Assert(step_high(0x80000000UL) == 0x80000002UL, "bit 31 set");
    Assert(step_high(0x7FFFFFFFUL) == 0x80000002UL, "bit 31 clear");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("a long copy tested by a masked branch");
    suite_add_test(test_masked_copy);
    return suite_run();
}
