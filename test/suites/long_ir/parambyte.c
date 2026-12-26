/* A parameter has a value on entry as well as the one assigned to it later.
   A byte copied from a parameter that is assigned later: `u8 v = (u8)p; p = get(); use(v)`.
   The byte clean-up took the later assignment for the parameter's only definition, not
   counting the value it has on entry, and read the new value for v. Found by a fuzzer. */
#include "test.h"

typedef unsigned char u8;
typedef unsigned int u16;
typedef unsigned long u32;

#define NI __attribute__((noinline))

static u8 seq;
NI u8 get(void) { seq += 7; return seq; }

NI u16 word_param(u16 p, u8 n) { u8 v = (u8)p; while (n) { p = get(); n--; } return (u16)(v * 256u) + p; }
NI u8 maybe(u16 p, u8 k) { u8 v = (u8)p; if (k) p = get(); return (u8)(p + v); }
NI u8 long_param(u32 p, u8 n) { while (n) { if (n == 1) p = get(); n--; } return (u8)p; }

/* other passes that look for a value with one definition */
static u16 sum;
static char sym1[4] = "abc";
u32 gl;
NI void note(u16 v) { sum = sum * 31 + v; }
NI u16 pure16(void) { return 0x1234; }
NI u16 hoist_const(u16 p, u8 n) { sum = 0; while (n--) { note(p); p = 5; } return sum + p; }
NI u16 hoist_call(u16 p, u16 n) { u16 s = 0, i = 0; while (i < n) { s += p; p = pure16(); i++; } return s; }
NI u32 mul_const(u16 p, u16 q) { u32 r = (u32)p * q; note(1); p = 3; return r + p; }
NI u16 same_sym(const char *p, u8 n) { u16 s = 0; while (n--) { s += p[0]; p = sym1; } return s; }
NI u16 swap2(u16 p) { u16 y = (p << 8) | (p >> 8); p = 7; y = (y << 8) | (y >> 8); return y + p; }
NI u32 mul_long(u32 p, u32 q) { u32 r = p * q; p = 5; gl = r; return p; }

static void test_single_def(void)
{
    Assert(hoist_const(9, 2) == 289, "constant assigned in a loop");
    Assert(hoist_call(1, 2) == 0x1235, "pure call assigned in a loop");
    Assert(mul_const(1000, 1000) == 1000003UL, "operand replaced by a constant");
    Assert(same_sym("A", 2) == 'A' + 'a', "address assigned in a loop");
    Assert(swap2(0x1234) == 0x123B, "double byte swap");
    Assert(mul_long(100000UL, 7) == 5 && gl == 700000UL, "long operand replaced");
}

static void test_param(void)
{
    seq = 0;
    Assert(word_param(0x1234, 1) == 0x3407, "word parameter");
    Assert(word_param(0x1234, 0) == (u16)(0x3400 + 0x1234), "word parameter, not assigned");
    Assert(maybe(0x1234, 0) == 0x68, "conditional, not taken");
    Assert(maybe(0x1234, 1) == (u8)(0x34 + 14), "conditional, taken");
    Assert(long_param(0x12345678UL, 0) == 0x78, "long parameter, not assigned");
    Assert(long_param(0x12345678UL, 2) == 21, "long parameter, assigned");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Byte taken from a parameter that is assigned later");
    suite_add_test(test_param);
    suite_add_test(test_single_def);
    return suite_run();
}
