/* The type of sizeof, and of a bit-field once it is read.
     - sizeof, offsetof and _Countof are unsigned
     - an unsigned bit-field of fewer than 16 bits becomes a signed int, and one of
       16 bits stays unsigned. The field itself is still stored and stepped as before */
#include "test.h"
#include <stddef.h>
#ifndef NI
#define NI __attribute__((noinline))
#endif

struct P { char c; int a[5]; };
struct B { unsigned a:3; unsigned b:7; unsigned c:15; unsigned d:16; signed e:3; unsigned f:1; } bits, *pb = &bits;
int arr[7];

static int neg(int x) { return x < 0; }

static void test_sizeof(void)
{
    int i, n = -1, r = 0;
    long big = -1;
    char ch = 1;

    for (i = 0; i < sizeof(arr) / sizeof(arr[0]); i++) r += i;
    Assert(r == 21, "loop bound");
    for (i = sizeof(arr) / sizeof(arr[0]) - 1; i >= 0; i--) r -= i;
    Assert(r == 0, "loop down");
    Assert(!(n < sizeof(int)) && n < (int)sizeof(int), "compared with an int");
    Assert(big < sizeof(int), "a long holds every value");
    Assert(ch < sizeof(int), "compared with a char");
    Assert((sizeof(int) - 3) > 0 && !(-1 < sizeof(struct P)), "constants");
    Assert(!(-1 < offsetof(struct P, a)) && !(-1 < _Countof(arr)), "offsetof and _Countof");
    Assert(_Generic(sizeof(int), unsigned: 1, default: 0) == 1, "its type");
    Assert(-sizeof(int) == 65534u && (long)-1 + sizeof(int) == 1, "arithmetic");
}

static void test_fields(void)
{
    int k = 8;

    bits.a = 7; bits.b = 100; bits.c = 32767; bits.d = 40000u; bits.e = -2; bits.f = 1;
    Assert(bits.a - 8 < 0 && neg(pb->a - k), "3 bits minus 8");
    Assert(~bits.a == -8 && -pb->b == -100, "unary operators");
    Assert(bits.c > -1 && bits.f - 2 < 0 && -1 < bits.a, "compared with a negative");
    Assert(bits.d > 32767 && !(-1 < bits.d), "16 bits stay unsigned");
    Assert((bits.a - 9) / 2 == -1 && (bits.a - 9) >> 1 == -1, "division and shift");
    Assert((bits.f ? bits.a : k) - 8 < 0, "conditional");
    Assert((long)(bits.a - 8) == -1L && bits.b * -2 == -200, "widened");
    Assert(bits.e == -2 && bits.e < 0, "signed field");
}

static void test_updates(void)
{
    bits.a = 6; bits.b = 100; bits.f = 0;
    bits.a++; Assert(bits.a == 7, "++");
    bits.a += 2; Assert(bits.a == 1, "+= wraps");
    pb->b -= 1; Assert(bits.b == 99, "-=");
    pb->b >>= 2; Assert(bits.b == 24, ">>=");
    bits.b /= 5; Assert(bits.b == 4, "/=");
    bits.b |= 3; bits.b ^= 1; Assert(bits.b == 6, "|= and ^=");
    --pb->a; Assert(bits.a == 0 && bits.f == 0 && bits.c == 32767, "neighbours");
}

/* `/=`, `%=` and `*=` worked on the whole storage unit and changed the next field */
static void test_muldiv(void)
{
    int k = 5;

    bits.a = 5; bits.b = 24; bits.c = 32767;
    bits.b /= 5; Assert(bits.b == 4 && bits.c == 32767 && bits.a == 5, "/= 5");
    bits.b = 24; bits.b /= 4; Assert(bits.b == 6 && bits.c == 32767, "/= 4");
    bits.b = 24; pb->b %= k; Assert(bits.b == 4 && bits.c == 32767, "%=");
    bits.b = 24; pb->b *= 3; Assert(bits.b == 72 && bits.c == 32767, "*=");
    bits.b = 100; bits.b *= k; Assert(bits.b == (500 & 127) && bits.c == 32767, "*= wraps");
    bits.a *= 3; Assert(bits.a == 7 && bits.b == (500 & 127), "3 bits");
    bits.e = -3; bits.e /= 2; Assert(bits.e == -1, "signed /=");
    bits.d = 60000u; bits.d /= 7; Assert(bits.d == 8571, "16 bits");
}

/* kc160 took the 8 by 8 multiply when one operand was known to fit a byte, and r800
   lost that byte while it loaded the other operand */
int num = 100;
NI unsigned mod_mul(unsigned a, unsigned b) { b = (b % 64) * b; return b + (a & 0); }
static void test_mixed_mul(void)
{
    Assert((num & 127) * -2 == -200 && -300 * (num & 127) == -30000, "byte value * word");
    Assert((num & 127) * (num + 200) == 30000, "byte value * word variable");
    Assert((num & 15) * (num & 7) == 16, "two byte values");
    Assert(mod_mul(1, 1000) == 40000u, "byte value of the same word");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Types of sizeof and bit-fields");
    suite_add_test(test_sizeof);
    suite_add_test(test_fields);
    suite_add_test(test_updates);
    suite_add_test(test_muldiv);
    suite_add_test(test_mixed_mul);
    return suite_run();
}
