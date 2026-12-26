/* Values that must survive a call or a hoisted one. All were found by a fuzzer.
     - a long kept on the stack over a call and then added to a constant, or to itself,
       was never popped
     - a long copy whose store was dropped was read back from its slot
     - a parameter in BC was not saved when the first thing in the function was a call
     - a pure call hoisted out of `while (n--)` stepped n once too often
     - an unsigned compare in a function whose slots were not assigned yet crashed 80cc */
#include "test.h"

typedef unsigned char u8;
typedef unsigned int u16;
typedef unsigned long u32;

#define NI __attribute__((noinline))

static u16 seq;
u16 gw[8];
u32 gl;

NI void note(u16 v) { seq = seq * 31 + v; }
NI u8 get8(void) { seq = seq * 5 + 77; return (u8)(seq >> 3); }
NI u16 pure16(void) { return 0x1234; }

NI u32 long_add(u8 p) { u32 v = p; note(5); return v + 65535UL; }
NI u32 long_sub(u8 p, u8 k) { u32 v = p; gw[k & 7] ^= k; return v - 65536UL; }
NI u32 long_xor(u8 p, u8 k) { u32 v = p; note(k); return v ^ 0x12345678UL; }
NI u32 long_and(u32 p) { u32 v = p + 1; note(3); return v & 0xff00ffUL; }
NI u32 long_twice(int a) { signed char x = (signed char)a; u32 v = get8(); u16 y = (u16)a; u16 z = get8(); return v + v; }
NI u32 long_two(u8 p, u32 q) { u32 v = p; note(5); return v + q; }

/* a copy of a long whose store was dropped, and then read back from its slot */
NI u16 long_copy(int a, int b)
{
    u32 v = (u32)a;
    u8 n = (u8)a;
    u32 w = (u32)a;
    n &= 7; n += 3;
    while (n--) v = v ^ (v | w);
    note(1);
    return (u16)v;
}

NI u16 first_call(u16 a, u16 b) { u8 v = get8(); note(b * 65535u); return (u16)(a - b) + (u16)(v & 0); }
NI u16 first_call2(u16 a, u16 b, u8 n) { u8 v = get8(); while (n) { note(3 + b); n--; } return a + b + (u16)(v & 0); }

NI u16 loop_pure(u16 p, u8 n) { u8 v = (u8)p; while (n--) p = pure16(); return p + v; }
NI u16 loop_pure_w(u16 p, u16 n) { while (n--) p = pure16(); return p; }
NI u16 loop_pure_top(u16 p, u16 n) { u16 i = 0; while (i < n) { p = pure16(); i++; } return p + i; }

NI u8 cmp_no_slots(u32 p)
{
    u8 v = (u8)p;
    if ((u16)(255 - (u16)p) < (u16)256) {
        p = ~(u32)gw[1] ^ (u32)(u16)v;
        if ((u16)v >= (u16)(65535u * (u16)gl)) { }
    }
    if (p * p == (p ^ p)) { }
    return (u8)(1 + v);
}

static void test_longs(void)
{
    Assert(long_add(255) == 0x100feUL, "add a constant");
    Assert(long_sub(12, 3) == 0xffff000cUL, "subtract a constant");
    Assert(long_xor(0x49, 3) == 0x12345631UL, "xor a constant");
    Assert(long_and(0x12345677UL) == 0x340078UL, "and a constant");
    Assert(long_two(255, 0x10001UL) == 0x10100UL, "add a variable");
    seq = 0;
    Assert(long_twice(1) == 18, "add to itself");
    Assert(long_copy(32767, 1) == 32767, "copy of a long, even trips");
    Assert(long_copy(32766, 1) == 0, "copy of a long, odd trips");
}

static void test_params(void)
{
    Assert(first_call(3, 256) == (u16)(3 - 256), "parameter after a first call");
    Assert(first_call2(1000, 256, 3) == 1256, "parameter used in a loop of calls");
}

static void test_loops(void)
{
    Assert(loop_pure(5, 0) == 10, "byte count, no trips");
    Assert(loop_pure(5, 1) == 0x1239, "byte count, one trip");
    Assert(loop_pure(5, 2) == 0x1239, "byte count, two trips");
    Assert(loop_pure_w(5, 0) == 5, "word count, no trips");
    Assert(loop_pure_w(5, 1) == 0x1234, "word count, one trip");
    Assert(loop_pure_top(5, 0) == 5, "test only, no trips");
    Assert(loop_pure_top(5, 3) == 0x1237, "test only, three trips");
}

static void test_compare(void)
{
    Assert(cmp_no_slots(0x1234567UL) == 0x68, "compiles and returns");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Values kept over calls");
    suite_add_test(test_longs);
    suite_add_test(test_params);
    suite_add_test(test_loops);
    suite_add_test(test_compare);
    return suite_run();
}
