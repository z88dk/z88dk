/* A long long operand widened from a narrow value is widened where the binop needs it, not stored to
   a slot and reloaded. Two orders: the widened left operand of a multiply waits on the stack while
   a call's arguments are pushed and the call runs (z80-bench fact64), and the widened divisor of a
   div, mod or compare is widened after the dividend has been loaded and pushed (z80-bench pi64).
   The call's arguments are read from the frame while the 8 bytes sit on the stack. */
#include "test.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef long long i64;
typedef unsigned long long u64;

static u64 fact(u8 n)
{
    if (n > 1)
        return n * fact(n - 1);
    return 1;
}

static u64 mix(u16 a, u16 b, u16 c)
{
    return (u64)a * 1000000ULL + (u64)b * 1000 + c;
}

static u64 sq1(u16 x)
{
    return (u64)x * x + 1;
}

static u64 t_args(u8 n, u16 k)
{
    u16 loc = k + 1;
    return n * mix(loc, k, n);
}

static u64 t_two_calls(u8 n, u16 k)
{
    return n * (sq1(k) + sq1(n));
}

typedef unsigned long u32;

static u64 mix32(u32 a)
{
    return (u64)a * 3 + 1;
}

/* a 32-bit source widened and pushed, then a call (the DEHL form) */
static u64 t_zext32(u32 x, u16 k)
{
    return x * mix32(x + k);
}

/* the pushed 16-bit source is read again after the call */
static u64 t_zext16_again(u16 x)
{
    return x * mix(x, x, x) + x;
}

static u64 t_noarg(u8 n)
{
    extern u64 seven(void);
    return n * seven();
}

u64 seven(void)
{
    return 7;
}

static i64 t_mod(i64 sum, u16 j)  { return sum % ((int)j * 2 - 1); }
static i64 t_div(i64 sum, u16 j)  { return sum / ((int)j * 2 - 1); }
static i64 t_both(i64 sum, u16 j)
{
    i64 r = sum % ((int)j * 2 - 1);
    i64 q = sum / ((int)j * 2 - 1);
    return q * 1000003 + r;
}
static int t_lt(i64 sum, u16 j)   { return sum < ((int)j * 2 - 1); }

/* The left operand is computed first and pushed where it is computed, so the widen must not push it again. */
int ga = 7;
static i64 __attribute__((noinline)) t_prepushed(i64 a, u16 i)    { return a / 2 - (i64)((int)i * ga + 1); }
static double __attribute__((noinline)) t_prepushed_d(double a, int i) { return a / 2 - (double)(i * ga + 1); }

void test_fact(void)
{
    Assert(fact(0) == 1, "0!");
    Assert(fact(1) == 1, "1!");
    Assert(fact(5) == 120, "5!");
    Assert(fact(10) == 3628800ULL, "10!");
    Assert(fact(20) == 2432902008176640000ULL, "20!");
}

void test_call_window(void)
{
    Assert(t_args(3, 5) == 18015009ULL, "call with three arguments read from the frame");
    Assert(t_two_calls(3, 4) == 81, "two calls between the widen and the multiply");
    Assert(t_noarg(6) == 42, "a call with no arguments");
    Assert(t_zext32(0x80000001UL, 2) == 0x80000001ULL * ((0x80000003ULL * 3) + 1), "u32 widened and pushed");
    Assert(t_zext32(7, 5) == 7ULL * ((12ULL * 3) + 1), "u32, small");
    Assert(t_zext16_again(65535) == 65535ULL * (65535ULL * 1000000ULL + 65535ULL * 1000 + 65535) + 65535, "u16 above 32767 stays zero-extended");
}

void test_divisor(void)
{
    Assert(t_mod(1234567890123LL, 700) == 62, "mod");
    Assert(t_div(1234567890123LL, 700) == 882464539LL, "div");
    Assert(t_mod(-1234567890123LL, 700) == -62, "mod, negative");
    Assert(t_div(-1234567890123LL, 700) == -882464539LL, "div, negative");
    Assert(t_both(1234567890123LL, 700) == 882467186393679LL, "div and mod together");
    Assert(t_both(-1234567890123LL, 700) == -882467186393679LL, "div and mod together, negative");
    Assert(t_both(-7, 3) == -1000005LL, "small negative");
}

void test_compare(void)
{
    Assert(t_lt(-5, 700), "negative < divisor");
    Assert(!t_lt(2000, 700), "2000 < 1399");
    Assert(t_lt(1000, 700), "1000 < 1399");
}

volatile i64 v_a = 1000;
volatile u16 v_i = 10;
volatile double v_d = 10.0;
volatile int v_di = 2;

void test_partner_already_pushed(void)
{
    i64 a = v_a;
    Assert(t_prepushed(a, v_i) == 429, "i64 a / 2 - (i64)((int)i * ga + 1)");
    Assert(t_prepushed(-a, v_i) == -571, "the same, negative");
    Assert((int)t_prepushed_d(v_d, v_di) == -10, "double a / 2 - (double)(i * ga + 1)");
}

/* Operands in frame slots are pushed straight from memory (l_80cc_i64_loadpush), not loaded into
   the accumulator and copied: as call arguments, as the pushed side of a non-commutative op,
   and as the pushed side of a compare. */
static u64 __attribute__((noinline)) add3(u64 a, u64 b, u64 c)
{
    return a * 3 + b * 5 + c;
}

static u64 t_slot_args(u64 x, u64 y)
{
    u64 z = x ^ y;
    return add3(z, x, y) + add3(y, z, x);
}

static i64 __attribute__((noinline)) t_div64(i64 a, i64 b) { return a / b; }
static i64 __attribute__((noinline)) t_mod64(i64 a, i64 b) { return a % b; }
static int __attribute__((noinline)) t_lt64(i64 a, i64 b)  { return a < b; }

volatile u64 v_x = 0x0123456789abcdefULL, v_y = 0xfedcba9876543210ULL;
volatile i64 v_n = -100000000000LL, v_m = 1000003;

void test_slot_push(void)
{
    Assert(t_slot_args(v_x, v_y) == 0x02468acf13579bd2ULL, "64-bit arguments from slots");
    Assert(t_div64(v_n, v_m) == -99999, "a / b, both from slots");
    Assert(t_mod64(v_n, v_m) == -700003, "a % b, both from slots");
    Assert(t_lt64(-5, v_m) && !t_lt64(v_m, -5), "a < b, both from slots");
    Assert(!t_lt64(0x7fffffffffffffffLL, v_n), "a < b, large positive against negative");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("wide operand widened where it is used");
    suite_add_test(test_fact);
    suite_add_test(test_call_window);
    suite_add_test(test_divisor);
    suite_add_test(test_compare);
    suite_add_test(test_partner_already_pushed);
    suite_add_test(test_slot_push);
    return suite_run();
}
