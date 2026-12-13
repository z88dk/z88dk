/* A signed dividend divided by (or compared with) a narrower unsigned value stays signed: the usual
   arithmetic conversions make the narrow operand a signed int, or a wider signed type. 80cc picked
   the unsigned helper whenever either operand was unsigned, so -7 / (uint16_t)5 gave 13105 and
   a long long < uint16_t was false for a negative value (found through z80-bench pi64). The same
   width, or a wider unsigned operand, still makes the operation unsigned. Values are volatile so
   nothing folds. */
#include "test.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;
typedef long long i64;
typedef unsigned long long u64;

volatile i64 s64 = -7;
volatile long s32 = -7;
volatile int s16 = -7;
volatile u8 v8 = 5;
volatile u16 v16 = 5;
volatile u32 v32 = 5;
volatile u64 v64 = 5;
volatile unsigned int vu = 5;

void test_i64_divisor(void)
{
    i64 a = s64; u8 y = v8; u16 w = v16; u32 z = v32;
    Assert(a / y == -1 && a % y == -2, "i64 / u8");
    Assert(a / w == -1 && a % w == -2, "i64 / u16");
    Assert(a / z == -1 && a % z == -2, "i64 / u32");
    Assert(a / (w * 2 - 1) == 0 && a % (w * 2 - 1) == -7, "i64 / (u16 expression of 9)");
}

void test_i64_unsigned_divisor(void)
{
    i64 a = s64; u64 d = v64;
    Assert(a % d == 4, "i64 % u64 is unsigned");
    Assert(a / d == 3689348814741910321ULL, "i64 / u64 is unsigned");
}

void test_i32_divisor(void)
{
    long b = s32; u8 y = v8; u16 w = v16;
    Assert(b / y == -1 && b % y == -2, "long / u8");
    Assert(b / w == -1 && b % w == -2, "long / u16");
}

void test_i16_divisor(void)
{
    int c = s16; u8 y = v8; u16 w = v16; unsigned int u = vu;
    Assert(c / y == -1 && c % y == -2, "int / u8");
    Assert((unsigned)(c / w) == 13105u && (unsigned)(c % w) == 4u, "int / u16 is unsigned (same width as int)");
    Assert((unsigned)(c / u) == 13105u && (unsigned)(c % u) == 4u, "int / unsigned int");
}

void test_compares(void)
{
    i64 a = s64; long b = s32; int c = s16;
    u8 y = v8; u16 w = v16; u32 z = v32; u64 d = v64; unsigned int u = vu;
    Assert(a < y, "i64 < u8");
    Assert(a < w, "i64 < u16");
    Assert(a < z, "i64 < u32");
    Assert(!(a > z), "i64 > u32");
    Assert(!(a < d), "i64 < u64 is unsigned");
    Assert(b < y && b < w, "long < u8, u16");
    Assert(c < y, "int < u8");
    Assert(!(c < u), "int < unsigned int is unsigned");
}

void test_compound(void)
{
    i64 a = s64; long b = s32; int c = s16;
    u8 y = v8; u16 w = v16; u32 z = v32;
    a /= w;  Assert(a == -1, "i64 /= u16");
    a = s64; a %= z;  Assert(a == -2, "i64 %= u32");
    b /= y;  Assert(b == -1, "long /= u8");
    b = s32; b %= w;  Assert(b == -2, "long %= u16");
    c /= y;  Assert(c == -1, "int /= u8");
    c = s16; c %= y;  Assert(c == -2, "int %= u8");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("signed divide and compare by a narrow unsigned");
    suite_add_test(test_i64_divisor);
    suite_add_test(test_i64_unsigned_divisor);
    suite_add_test(test_i32_divisor);
    suite_add_test(test_i16_divisor);
    suite_add_test(test_compares);
    suite_add_test(test_compound);
    return suite_run();
}
