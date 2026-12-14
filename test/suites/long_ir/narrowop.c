/* A word `v & mask` that and-byte-imm narrows to a byte and feeds a word
 * ADD/SUB keeps the DE operand path: the narrowed temp must not spill to a
 * slot (which clobbers HL and forces the preceding shifted value to stay in
 * its slot).  The Rabbit asm check counts the sp+0 word stores in narrow_mix.
 */
#include "test.h"

static unsigned int narrow_mix(unsigned int v)
{
    unsigned int acc = 0;
    acc += (v >> 1) + (v & 1u);
    acc += (v >> 3) + (v & 7u);
    acc += (v >> 6) + (v & 63u);
    return acc;
}

static unsigned int narrow_sub(unsigned int v)
{
    return (unsigned int)(v - (v & 7u));
}

static unsigned int narrow_mov(unsigned int v)
{
    return (unsigned int)(v + (v & 255u));
}

static void check_narrowop(void)
{
    assertEqual(narrow_mix(0x0000u), 0u);
    assertEqual(narrow_mix(0x0001u), 3u);
    assertEqual(narrow_mix(0x0007u), 18u);
    assertEqual(narrow_mix(0x1234u), 3040u);
    assertEqual(narrow_mix(0x8001u), 20995u);
    assertEqual(narrow_mix(0xffffu), 42052u);
    assertEqual(narrow_sub(0x0000u), 0u);
    assertEqual(narrow_sub(0x0007u), 0u);
    assertEqual(narrow_sub(0x1234u), 4656u);
    assertEqual(narrow_sub(0x8001u), 32768u);
    assertEqual(narrow_sub(0xffffu), 65528u);
    assertEqual(narrow_mov(0x0001u), 2u);
    assertEqual(narrow_mov(0x1234u), 4712u);
    assertEqual(narrow_mov(0xffffu), 254u);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Narrowed byte feeding a word binop");
    suite_add_test(check_narrowop);
    return suite_run();
}
