/* A word accumulator updated inside nested counted loops. The accumulator is
 * held in DE across the loop nest, and the inner loop's header reads it again:
 * that read must take the register, not the frame slot, which is stale while
 * the home is resident. The bug made the inner body run its update from the
 * initial value every time, so a 35-step doubling came out as one step.
 * Each shape is checked against a flat loop with a word counter.
 */
#include "test.h"

#define NI __attribute__((noinline))

NI static unsigned int dbl_nested(unsigned int a)
{
    unsigned char i, j;
    unsigned int s = a;
    for (i = 0; i < 5; i++)
        for (j = 0; j < 7; j++)
            s = (unsigned int)(s + s + 1);
    return s;
}

NI static unsigned int dbl_flat(unsigned int a, unsigned int steps)
{
    unsigned int s = a, k;
    for (k = 0; k < steps; k++) s = (unsigned int)(s + s + 1);
    return s;
}

/* work between the loops, and a third level */
NI static unsigned int mixed(unsigned int a)
{
    unsigned char i, j, k;
    unsigned int s = a;
    for (i = 0; i < 3; i++) {
        s ^= i;
        for (j = 0; j < 2; j++) {
            for (k = 0; k < 4; k++)
                s = (unsigned int)(s + s + 3);
            s = (unsigned int)(s + j);
        }
    }
    return s;
}

NI static unsigned int mixed_ref(unsigned int a)
{
    unsigned int s = a, i, j, k;
    for (i = 0; i < 3; i++) {
        s ^= i;
        for (j = 0; j < 2; j++) {
            for (k = 0; k < 4; k++) s = (unsigned int)(s + s + 3);
            s = (unsigned int)(s + j);
        }
    }
    return s;
}

/* an inner loop that does not touch the accumulator */
NI static unsigned int outer_only(unsigned int a)
{
    unsigned char i, j;
    unsigned int s = a, t = 0;
    for (i = 0; i < 6; i++) {
        for (j = 0; j < 3; j++) t = (unsigned int)(t + 5);
        s = (unsigned int)(s + s + t);
    }
    return s;
}

NI static unsigned int outer_only_ref(unsigned int a)
{
    unsigned int s = a, t = 0, i, j;
    for (i = 0; i < 6; i++) {
        for (j = 0; j < 3; j++) t = (unsigned int)(t + 5);
        s = (unsigned int)(s + s + t);
    }
    return s;
}

static void test_nested(void)
{
    unsigned int a;
    for (a = 0; a < 5; a++) {
        Assert(dbl_nested(a) == dbl_flat(a, 35), "5 x 7 doublings");
        Assert(mixed(a * 77u) == mixed_ref(a * 77u), "three levels with work between");
        Assert(outer_only(a + 9u) == outer_only_ref(a + 9u), "inner loop leaves the accumulator alone");
    }
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("a word accumulator across nested counted loops");
    suite_add_test(test_nested);
    return suite_run();
}
