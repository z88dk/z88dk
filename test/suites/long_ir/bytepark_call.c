/* A byte that is live across a call is parked on the stack in sp mode: `push hl` (a call
   result, in L) or `push af`, then a pop at its one read. Checks each kind of reader, calls
   that push arguments above the parked byte, calls whose arguments were pushed before it,
   signed widening, two bytes at once, stack parameters read while it is parked, and that a
   byte is not parked across setjmp. */
#include "test.h"
#include <setjmp.h>

typedef unsigned char u8;
typedef signed char s8;
typedef unsigned int u16;
typedef unsigned long u32;

#define NI __attribute__((noinline))

u8 g8;
u16 g16;
u32 g32;
u8 arr[4];
static u8 seq;
static u16 junk;

/* Use the stack below the caller, so a byte left under sp would be lost. */
NI void ping(void) { volatile u8 a[12]; u8 i; for (i = 0; i < 12; i++) a[i] = 0xA5; junk += a[3]; }
NI void two(int a, int b) { ping(); junk = a * 100 + b; }
NI void callee2(int a, int b) __z88dk_callee { ping(); junk = a * 100 + b; }
NI u8 get(void) { ping(); seq += 0x37; return seq; }
NI s8 sget(s8 v) { ping(); return v; }
NI u8 xf(u8 a, u8 b) { ping(); return a * 2 + b; }
NI u16 three(u16 a, u8 b, u16 c) { ping(); return a * 4 + b * 2 + c; }

NI void f_store8(void) { u8 c = get(); ping(); g8 = c; }
NI void f_storep(u8 *p) { u8 c = get(); ping(); p[1] = c; }
NI void f_store32(void) { u8 c = get(); ping(); g32 = c; }
NI u8 f_ret(void) { u8 c = get(); ping(); return c; }
NI long f_sx32(s8 v) { s8 c = sget(v); ping(); return c; }
NI int f_sx16(s8 v) { s8 c = sget(v); ping(); return c; }
NI u8 f_args(void) { u8 c = get(); two(3, 4); return c + 3; }
NI u8 f_callee(void) { u8 c = get(); callee2(5, 6); return c - 3; }
NI u8 f_two(void) { u8 a = get(); u8 b = get(); ping(); return a - b; }
NI u8 f_arg(void) { u8 a = get(); ping(); return xf(a, 5); }
NI u8 f_nest(void) { return xf(get(), get()); }
NI u16 f_inner(u16 x) { return three(x, get(), get()); }
NI u8 f_cmp(void) { u8 a = get(); ping(); if (a == 7) return 1; return 2; }
NI u8 f_lt(void) { u8 a = get(); ping(); if (a < 100) return 1; return 2; }
NI u16 f_add(void) { u8 a = get() & 31; ping(); return g16 + a; }
NI u8 f_shift(u16 x) { u8 a = x >> 4; ping(); return a | 1; }
NI u8 f_param(u8 *p, u8 k) { u8 a = p[2]; ping(); return a ^ k; }
NI u8 f_fnptr(void (*fn)(void)) { u8 a = get(); fn(); return a + 1; }

static jmp_buf env;
NI u8 f_setjmp(u8 v)
{
    u8 c = v + 1;
    setjmp(env);
    g8 = c;
    if (seq++ < 3) { ping(); two(1, 2); longjmp(env, 1); }
    return g8;
}

static void test_readers(void)
{
    seq = 0; f_store8(); Assert(g8 == 0x37, "store8");
    seq = 0; f_storep(arr); Assert(arr[1] == 0x37, "store through pointer");
    seq = 0x90; f_store32(); Assert(g32 == 0xC7UL, "store32");
    seq = 0x90; Assert(f_ret() == 0xC7, "return");
    Assert(f_sx32(-5) == -5L, "signed to long");
    Assert(f_sx32(100) == 100L, "signed to long, positive");
    Assert(f_sx16(-128) == -128, "signed to int");
    seq = 0xD0; Assert(f_cmp() == 1, "equal");
    seq = 0; Assert(f_cmp() == 2, "not equal");
    seq = 0; Assert(f_lt() == 1, "less");
    seq = 0x90; Assert(f_lt() == 2, "not less");
    seq = 0; g16 = 0x1F0; Assert(f_add() == 0x1F0 + 0x17, "word add");
    Assert(f_shift(0x1230) == 0x23, "computed byte");
}

static void test_calls(void)
{
    seq = 0; Assert(f_args() == 0x3A, "arguments above");
    Assert(junk == 304, "arguments arrive");
    seq = 0; Assert(f_callee() == 0x34, "callee cleanup");
    Assert(junk == 506, "callee arguments arrive");
    seq = 0; Assert(f_two() == (u8)(0x37 - 0x6E), "two bytes");
    seq = 0; Assert(f_arg() == (u8)(0x37 * 2 + 5), "later argument");
    seq = 0; Assert(f_nest() == (u8)(0x37 * 2 + 0x6E), "nested calls");
    seq = 0; Assert(f_inner(1000) == 4000 + 0x37 * 2 + 0x6E, "argument pushed before");
    arr[2] = 0x5A; Assert(f_param(arr, 0x0F) == 0x55, "stack parameter");
    seq = 0; Assert(f_fnptr(ping) == 0x38, "function pointer");
}

static void test_setjmp(void)
{
    seq = 0; Assert(f_setjmp(0x41) == 0x42, "byte live across setjmp");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Bytes parked across a call");
    suite_add_test(test_readers);
    suite_add_test(test_calls);
    suite_add_test(test_setjmp);
    return suite_run();
}
