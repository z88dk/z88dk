/* Two shapes for the "any init" IVSR relaxation (ivsr-anyinit).

   1. idx_nested: a counter initialised both at its declaration and in a for-init
      is still a basic IV. The preheader is the loop's only entry, so its last
      def is the start value and the inner `k * s` becomes a running sum instead
      of a 16-bit multiply every trip.

   2. run_encode: the mirror image, and the one that must NOT reduce. The index
      is initialised at its declaration and updated in BOTH the outer body and a
      nested inner loop. The inner update is outside the outer loop's contiguous
      block span but still runs every outer trip, so it is not a harmless
      declaration initialiser: stepping the outer `in[i]` walk once per outer
      trip (instead of once per input byte) reads the wrong element and the run
      lengths come out wrong. The array is a LOCAL so its base is a frame
      address, the shape the relaxation does step a pointer over.
*/
#include "test.h"

static unsigned int buf[16];

static unsigned int idx_nested(unsigned int s)
{
    unsigned int i = 0;
    unsigned int j = 0;
    unsigned int k = 0;
    unsigned int sum = 0;

    for (i = 0; i < s; i++)
        for (j = 0; j < s; j++)
            for (k = 0; k < s; k++)
                sum += buf[k * s];
    return sum;
}

/* Runs of 1x3, 2x2, 3x4, 4x1, 5x2, 6x1, 7x3: seven runs, fourteen bytes out. */
static const unsigned char run_src[16] = {
    1, 1, 1, 2, 2, 3, 3, 3, 3, 4, 5, 5, 6, 7, 7, 7
};
static unsigned char run_out[32];

static unsigned int run_encode(void)
{
    unsigned char in[16];
    unsigned int i, o = 0, run;
    unsigned char v;

    for (i = 0; i < 16; i++)
        in[i] = run_src[i];
    i = 0;
    while (i < 16) {
        v = in[i];
        run = 1;
        i++;
        while (i < 16 && in[i] == v && run < 255) {
            run++;
            i++;
        }
        run_out[o++] = (unsigned char)run;
        run_out[o++] = v;
    }
    return o;
}

static void check_ivsrinit(void)
{
    unsigned int i;
    unsigned int o;

    for (i = 0; i < 16; i++)
        buf[i] = i;
    assertEqual(idx_nested(2U), 2U * 2U * (0U + 2U));
    assertEqual(idx_nested(4U), 4U * 4U * (0U + 4U + 8U + 12U));
    assertEqual(idx_nested(1U), 0U);

    o = run_encode();
    assertEqual(o, 14U);
    assertEqual(run_out[0], 3U);  assertEqual(run_out[1], 1U);
    assertEqual(run_out[2], 2U);  assertEqual(run_out[3], 2U);
    assertEqual(run_out[4], 4U);  assertEqual(run_out[5], 3U);
    assertEqual(run_out[6], 1U);  assertEqual(run_out[7], 4U);
    assertEqual(run_out[8], 2U);  assertEqual(run_out[9], 5U);
    assertEqual(run_out[10], 1U); assertEqual(run_out[11], 6U);
    assertEqual(run_out[12], 3U); assertEqual(run_out[13], 7U);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("ivsr: a counter with several outside defs");
    suite_add_test(check_ivsrinit);
    return suite_run();
}
