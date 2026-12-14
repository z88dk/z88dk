/* A value narrowed to a byte by ir_opt_narrow_byte (`v & mask`) can still be
 * stored to a WORD destination. Every wide reader zero-extends the byte, and a
 * store is a reader: the word store must write the high half as zero. A byte
 * store here leaves a stale high byte, so each destination is pre-filled with
 * 0x7777 and the checksum changes if either half survives.
 *
 * Two shapes: the immediate mask (and-byte-imm) and a mask held in a byte
 * variable (the older and-byte-shr path); global and array destinations.
 */
#include "test.h"

static unsigned int gword = 0;
static unsigned char gmask = 255;

static unsigned int array_store(unsigned int bits)
{
    unsigned int t[4];
    int i;

    for (i = 0; i < 4; i++)
        t[i] = 0x7777U;
    for (i = 0; i < 4; i++)
        t[i] = bits & 255U;
    return t[0] + t[1] + t[2] + t[3];
}

static unsigned int global_store(unsigned int bits)
{
    gword = 0x7777U;
    gword = bits & gmask;
    return gword;
}

/* The same narrowing through the older vreg-mask rule (and-byte-shr), stored
 * to a frame array: this is the shape that first exposed the stale high byte. */
static unsigned int array_store_var(unsigned int bits)
{
    unsigned int t[4];
    int i;

    for (i = 0; i < 4; i++)
        t[i] = 0x7777U;
    for (i = 0; i < 4; i++)
        t[i] = bits & gmask;
    return t[0] + t[1] + t[2] + t[3];
}

static void check_maskstore(void)
{
    assertEqual(array_store(0x1234U), 4U * (0x1234U & 255U));
    assertEqual(array_store(0xFFFFU), 4U * 255U);
    assertEqual(global_store(0x1234U), 0x1234U & 255U);
    assertEqual(global_store(0x8001U), 0x8001U & 255U);
    assertEqual(array_store_var(0x1234U), 4U * (0x1234U & 255U));
    assertEqual(array_store_var(0x8001U), 4U * (0x8001U & 255U));
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Narrowed byte stored to a word");
    suite_add_test(check_maskstore);
    return suite_run();
}
