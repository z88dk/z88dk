/* Adding the constant 0 to a long must leave that long in order.
   A shift of a zero-extended 16-bit value by 16 or more is the
   constant 0. The peephole drops call l_long_add and has to pop
   the low word first: the long was pushed high word, then low word.
   The operands are arguments so the front end leaves the add in
   the generated code. */
#include "test.h"
#include <stdint.h>

struct Rec {
    uint32_t x;
    unsigned f0 : 3;
    unsigned f1 : 5;
    unsigned f2 : 4;
    uint16_t y;
    uint32_t z;
};

union Pun {
    uint32_t w;
    uint16_t h[2];
    uint8_t b[4];
};

static uint32_t or_shift(uint32_t inv, uint16_t y, uint8_t b0)
{
    return (((uint32_t)b0 | inv) + ((uint32_t)y >> 29)) | 1u;
}

static uint32_t add_shift(uint32_t x, uint16_t y)
{
    return x + ((uint32_t)y >> 29);
}

static uint32_t add_shift16(uint32_t x, uint16_t y)
{
    return x + ((uint32_t)y >> 16);
}

static uint32_t den(uint32_t inv, struct Rec *rec, union Pun *pun)
{
    return ((((uint32_t)pun->b[0]) | inv) + (((uint32_t)rec->y) >> 29u)) | 1u;
}

static void test_add0(void)
{
    struct Rec rec;
    union Pun pun;

    assertEqual(or_shift(1u, 0, 0), 1u);
    assertEqual(or_shift(0x12345678u, 0, 0), 0x12345679u);
    assertEqual(or_shift(0x12345678u, 0xffffu, 0x80u), 0x123456f9u);
    assertEqual(or_shift(0x80000000u, 1u, 0), 0x80000001u);
    assertEqual(add_shift(0x01020304u, 0xffffu), 0x01020304u);
    assertEqual(add_shift(0u, 0), 0u);
    assertEqual(add_shift(0xffffffffu, 0x8000u), 0xffffffffu);
    assertEqual(add_shift16(0xaabbccddu, 0x1234u), 0xaabbccddu);

    rec.x = 0;
    rec.f0 = 0;
    rec.f1 = 0;
    rec.f2 = 0;
    rec.y = 0;
    rec.z = 0;
    pun.w = 0;
    assertEqual(den(1u, &rec, &pun), 1u);
    rec.y = 0xffffu;
    pun.b[0] = 0;
    assertEqual(den(0x80000000u, &rec, &pun), 0x80000001u);
    rec.y = 0;
    pun.b[0] = 1;
    assertEqual(den(0x01000000u, &rec, &pun), 0x01000001u);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("adding a long zero keeps the halves in order");
    suite_add_test(test_add0);
    return suite_run();
}
