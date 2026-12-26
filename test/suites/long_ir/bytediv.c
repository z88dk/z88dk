/* A byte variable that takes the result of a multiply or divide routine. The routine leaves a
   word, and the word was stored to the one-byte slot: the second byte went over whatever was
   next to it. Where the byte was the whole frame that was the return address (`v /= 13` on an
   unsigned char crashed). Found by a fuzzer. */
#include "test.h"

typedef unsigned char u8;
typedef signed char s8;
typedef unsigned int u16;

#define NI __attribute__((noinline))

static u16 seq;

NI u8 get(void) { return 200; }
NI s8 sget(void) { return -100; }
NI void note(u16 v) { seq = seq * 3 + v; }

/* v is the only thing in the frame */
NI u8 mod_k(void) { u8 v = get(); note(v); v %= 13; note(v); note(1); return v; }
NI u8 div_k(void) { u8 v = get(); note(v); v /= 13; note(v); note(1); return v; }
NI u8 mul_v(u8 b) { u8 v = get(); note(v); v *= b; note(v); note(1); return v; }
NI u8 mod_v(u8 b) { u8 v = get(); note(v); v %= b; note(v); note(1); return v; }
NI u8 div_v(u8 b) { u8 v = get(); note(v); v /= b; note(v); note(1); return v; }
NI s8 smod(s8 b) { s8 v = sget(); note(v); v %= b; note(v); note(1); return v; }
NI s8 sdiv(s8 b) { s8 v = sget(); note(v); v /= b; note(v); note(1); return v; }

/* other bytes next to it must keep their values */
NI u16 neighbours(u8 b)
{
    u8 a = get(), v = get(), c = get();
    note(a); note(v); note(c);
    v /= b;
    note(1);
    v %= 11;
    note(2);
    return a == 200 && c == 200 ? v : 999;
}

static void test_frame(void)
{
    Assert(mod_k() == 5, "200 % 13");
    Assert(div_k() == 15, "200 / 13");
    Assert(mul_v(3) == 88, "200 * 3");
    Assert(mod_v(7) == 4, "200 % 7");
    Assert(div_v(7) == 28, "200 / 7");
    Assert(smod(7) == -2, "-100 % 7");
    Assert(sdiv(7) == -14, "-100 / 7");
}

/* the division is done in the promoted type */
u8 gu = 200;
s8 gs = -100;
u16 gw = 50000;
NI u8 by300(u8 v) { note(v); v /= 300; return v; }
NI u8 mod300(u8 v) { note(v); v %= 300; return v; }
NI u8 byword(u8 v, u16 k) { note(v); v /= k; return v; }
NI u16 bylong(u16 v, long k) { note(v); v /= k; return v; }
NI s8 sbyu(s8 v, u8 k) { note(v); v /= k; return v; }
NI void globals(void) { gu %= 300; gs /= 7; gw %= 100000L; }
NI void through(s8 *p, u8 *q) { *p %= 7; *q /= 256; }

static void test_promote(void)
{
    s8 a = -100;
    u8 b = 200;
    Assert(by300(200) == 0, "200 / 300");
    Assert(mod300(200) == 200, "200 % 300");
    Assert(byword(200, 0x102) == 0, "char / word");
    Assert(bylong(50000, 65546L) == 0, "word / long");
    Assert(sbyu(-100, 7) == -14, "signed / unsigned char");
    globals();
    Assert(gu == 200 && gs == -14 && gw == 50000, "globals");
    through(&a, &b);
    Assert(a == -2 && b == 0, "through pointers");
}

static void test_neighbours(void)
{
    Assert(neighbours(7) == 6, "neighbouring bytes");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Byte results of multiply and divide routines");
    suite_add_test(test_frame);
    suite_add_test(test_promote);
    suite_add_test(test_neighbours);
    return suite_run();
}
