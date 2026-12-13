/* A walking pointer into a frame array lives in DE across the loop: the address comes from a
 * frame LEA (the entry block, or the body of an outer loop), the byte store is `ld a,c; ld (de),a`
 * and the BC counter steps beside it. Every shape is checked at run time.
 */
#include "test.h"

static unsigned int fill_nested(void)
{
    unsigned char memory[1000];
    unsigned int i, pass;
    for (pass = 0; pass < 3; pass++)
        for (i = 0; i < 1000; i++)
            memory[i] = (unsigned char)i;
    return memory[7] + memory[999];
}

static unsigned int fill_single(void)
{
    unsigned char memory[1000];
    unsigned int i;
    for (i = 0; i < 1000; i++)
        memory[i] = (unsigned char)i;
    return memory[0] + memory[333] + memory[999];
}

static unsigned int fill_from(void)
{
    unsigned char memory[64];
    unsigned int i, sum = 0;
    for (i = 0; i < 64; i++)
        memory[i] = 0xAA;
    for (i = 5; i < 60; i++)
        memory[i] = (unsigned char)(i ^ 0x55);
    for (i = 0; i < 64; i++)
        sum += memory[i];
    return sum;
}

static void check_nested(void) { assertEqual(fill_nested(), (unsigned int)(7 + (999 & 255))); }
static void check_single(void) { assertEqual(fill_single(), (unsigned int)(0 + (333 & 255) + (999 & 255))); }
static void check_from(void)
{
    unsigned int sum = 0, i;
    for (i = 0; i < 64; i++) sum += (i >= 5 && i < 60) ? ((i ^ 0x55) & 255) : 0xAA;
    assertEqual(fill_from(), sum);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("frame array walker in DE");
    suite_add_test(check_nested);
    suite_add_test(check_single);
    suite_add_test(check_from);
    return suite_run();
}
