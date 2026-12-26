/* Values that must survive a call or a hoisted one. All were found by a fuzzer.
     - a long kept on the stack over a call and then added to a constant, or to itself,
       was never popped
     - a long copy whose store was dropped was read back from its slot
     - a parameter in BC was not saved when the first thing in the function was a call
     - a pure call hoisted out of `while (n--)` stepped n once too often
     - a byte pushed by a truncation was not popped by the store after it
     - a variable set to a constant was read from the register with its old value
     - v + v on a long read a copy that was not made
     - a call that returns a char became the tail call of a function that returns an int
     - a counter stepped by `while (v--)` was taken to fit a byte
     - an OR of two chars was compared as a signed byte
     - a XOR of a constant and a char took the high byte from the char
     - DE was still believed to hold a word after a long was loaded over it (Rabbit)
     - BC was restored over a call's char result in B
     - `t + t`, for a value t used nowhere else, had one operand renamed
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

/* a byte truncated from a word and stored, where truncating it loads the word into BC */
u8 gb[8];
NI u16 trunc_store(u8 a, u8 b, int c, signed char d)
{
    u8 i = get8();
    u16 v = (u16)get8();
    if ((signed char)1 == (signed char)(u8)gw[7]) {
    } else {
        gb[i & 7] = (u8)v;
        v &= 7; v += 3;
    }
    c = (int)get8();
    return v;
}

/* a variable set to a constant while another register still held its old value */
u8 g8;
NI u16 const_over(void)
{
    u16 v = (u16)get8();
    g8 = (u8)v;
    v = (u16)(v - v);
    if (v >= (u16)1) {
    }
    return (u16)(!v);
}

/* v + v on a long, as the only reader of a fresh value */
NI u16 long_double(void) { u32 v = (u32)get8(); v += v; return (u16)v; }
NI u32 long_div_double(signed char a)
{
    u8 i = get8();
    u32 v = (u32)get8();
    gb[i & 7] = i;
    v /= 7;
    return v + v;
}

/* a char function's result returned as an int: H is not set by the callee */
NI u8 get_dirty(void) { static u16 h = 0xAB00; h += 0x100; return get8(); }
NI int byte_result(signed char a, signed char b, u8 c, u8 d)
{
    c = get_dirty();
    return (int)((u16)255 & (u16)c);
}
NI u16 byte_result2(void) { u8 c = get_dirty(); return c; }

/* `while (v--)` leaves v at 0xFFFF, which does not fit a byte */
NI u16 counted_out(u8 a)
{
    u16 v = 3;
    if ((u8)1 != a) {
        while (v--) {
        }
    }
    return v >> 4;
}

/* two chars ORed and compared as an int: 128 and up are not negative */
NI u8 or_compare(u8 p)
{
    u8 a = (u8)p;
    u8 b = get8();
    u8 r = 1;
    if ((int)((u16)a - (u16)a) < (int)((u16)b | (u16)a)) {
        note((u16)b);
        r = 2;
    }
    return r;
}
NI u8 or_compare5(u8 a, u8 b) { return (int)((u16)a | (u16)b) > 5; }
NI u8 or_compare_int(u8 a, u8 b, int c) { return (int)((u16)a | (u16)b) < c; }

/* a constant with bits in both bytes, XORed with a char: the high byte is the constant's */
u16 last;
NI void keep(u16 v) { last = v; }
NI u8 xor_const(u8 p, u8 n, u8 m)
{
    u8 k = get8();
    int c = -1;
    do {
        do {
            keep((u16)((u16)p - (u16)k) % (u16)((u16)c ^ (u16)p));
        } while (n && --n);
    } while (m && --m);
    note(1);
    return (u8)(n & 128);
}

/* the low word of a long added to a word */
NI u16 low_word(void)
{
    int a = (int)get8();
    u32 b = (u32)get8();
    gw[1] ^= (u16)a;
    return (u16)((u16)a + (u16)b);
}

/* a char result kept in B, where BC was saved for an argument already pushed */
NI u8 twice_plus(u8 a, u8 b) { return (u8)(a * 3 + b); }
NI u16 result_in_b(u8 p)
{
    u8 a = get8();
    u8 n = (u8)0;
    n &= 7; n += 3;
    while (n--) {
        u8 i;
        for (i = 0; i < a; i++) {
            p = (u8)twice_plus((u8)a, (u8)a);
            gb[(u8)(!i) & 7] = (u8)p;
        }
    }
    return 1;
}

NI u16 four_times(u16 a) { u16 v = a; v = (v + v) + (v + v); return v; }
NI u16 four_times_byte(void) { u16 v = gb[2]; v = (v + v) + (v + v); return v; }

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

static void test_bytes(void)
{
    seq = 0;
    Assert(or_compare(127) == 2, "or of chars against 0");
    seq = 0;
    Assert(or_compare(200) == 2, "or of chars against 0, large");
    Assert(or_compare5(128, 1) == 1, "or of chars against a constant");
    Assert(or_compare5(4, 1) == 0, "or of chars against a constant, small");
    Assert(or_compare_int(128, 1, 130) == 1, "or of chars against an int");
    Assert(or_compare_int(128, 1, -130) == 0, "or of chars against a negative int");
    seq = 0;
    xor_const(127, 2, 2);
    Assert(last == 118, "xor of a constant and a char");
    seq = 0;
    xor_const(0, 0, 0);
    Assert(last == 65527u, "xor of a constant and a char, no carry");
    seq = 0;
    Assert(low_word() == 66, "low word of a long");
    seq = 0;
    gb[0] = gb[1] = 0;
    result_in_b(7);
    Assert(gb[0] == 36 && gb[1] == 36, "char result of a call");
    gb[2] = 10;
    Assert(four_times(7) == 28 && four_times_byte() == 40, "sum added to itself");
}

static void test_compare(void)
{
    seq = 0;
    gw[7] = 0;
    Assert(trunc_store(0, 31, 300, 1) == 4, "truncate and store");
    Assert(gb[1] == 57, "the byte stored");
    seq = 0;
    Assert(const_over() == 1, "constant over an old value");
    seq = 0;
    Assert(long_double() == 18, "long added to itself");
    seq = 0;
    Assert(long_div_double(1) == 16, "quotient added to itself");
    seq = 0;
    Assert(byte_result(1, 2, 3, 4) == 9, "char result as an int");
    seq = 0;
    Assert(byte_result2() == 9, "char result widened");
    Assert(counted_out(0) == 0xFFF, "counter after the loop");
    Assert(counted_out(1) == 0, "counter without the loop");
    Assert(cmp_no_slots(0x1234567UL) == 0x68, "compiles and returns");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Values kept over calls");
    suite_add_test(test_longs);
    suite_add_test(test_params);
    suite_add_test(test_loops);
    suite_add_test(test_bytes);
    suite_add_test(test_compare);
    return suite_run();
}
