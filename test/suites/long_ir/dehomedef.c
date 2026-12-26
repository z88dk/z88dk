/* A loop counter that lives in DE and is redefined just before the loop. The new value was
   put in DE but the home was not marked as newer than its slot, so the loop entry reloaded
   the old one (`i &= 7; while (i--)` ran on the unmasked parameter). A right shift worked
   on DE in place before the parameter had been loaded into it at all. */
#include "test.h"

typedef unsigned char u8;
typedef unsigned int u16;

static u16 g = 6;
static u16 tab[4] = { 3, 9, 1, 12 };
static u8 ones[64];

#define COUNT(name, redef) \
    u8 name(u8 *p, u16 i, u16 k) { u8 r = (u8)k; redef; while (i--) r += *p++; return r; } \
    u8 name##_s(u16 i, u16 k) { u8 r = 1; redef; while (i--) r <<= 1; return r + (u8)k; }

COUNT(c_and,  i &= 7)
COUNT(c_andw, i &= 0x0f0f)
COUNT(c_andv, i &= k)
COUNT(c_or,   i |= 3)
COUNT(c_xor,  i ^= 5)
COUNT(c_xorv, i ^= k)
COUNT(c_shr,  i >>= 1)
COUNT(c_shr3, i >>= 3)
COUNT(c_shr8, i >>= 8)
COUNT(c_byte, i = (u8)i)
COUNT(c_mem,  i = g)
COUNT(c_tab,  i = tab[i & 3])
COUNT(c_add,  i += 3)
COUNT(c_sub,  i -= k)

static u8 shl1(u8 n) { u8 r = 1; while (n) { r += r; n--; } return r; }

/* n = trips expected for (i, k) */
#define CHECK(name, i, k, n) \
    Assert(name(ones, i, k) == (u8)((k) + (n)), #name " count"); \
    Assert(name##_s(i, k) == (u8)(shl1(n) + (k)), #name " shift")

static void test_bitops(void)
{
    u8 j;
    for (j = 0; j < 64; j++) ones[j] = 1;
    CHECK(c_and, 8, 0, 0);
    CHECK(c_and, 13, 2, 5);
    CHECK(c_andw, 0xf0f5, 1, 5);
    CHECK(c_andv, 13, 7, 5);
    CHECK(c_or, 8, 1, 11);
    CHECK(c_xor, 1, 1, 4);
    CHECK(c_xorv, 9, 8, 1);
}

static void test_shifts(void)
{
    CHECK(c_shr, 13, 1, 6);
    CHECK(c_shr3, 57, 1, 7);
    CHECK(c_shr8, 0x5ff, 1, 5);
}

static void test_loads(void)
{
    CHECK(c_byte, 0x106, 1, 6);
    CHECK(c_mem, 1, 1, 6);
    CHECK(c_tab, 5, 1, 9);
    CHECK(c_add, 4, 1, 7);
    CHECK(c_sub, 9, 4, 5);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Loop counter redefined in DE before the loop");
    suite_add_test(test_bitops);
    suite_add_test(test_shifts);
    suite_add_test(test_loads);
    return suite_run();
}
