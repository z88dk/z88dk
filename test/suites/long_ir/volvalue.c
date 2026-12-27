/* The values read and written through a pointer to a volatile, when an access is
   repeated. Such an access is marked for copt, and a rule that must not match the
   operand `(de)` did match the marked one: on the 8085 the second read here was made
   at the wrong address. */
#include "test.h"
#ifndef NI
#define NI __attribute__((noinline))
#endif

typedef unsigned char u8;
typedef unsigned int u16;
typedef unsigned long u32;

u8 b[3] = { 1, 0x92, 3 };
u16 w[3] = { 0x1111, 0x8234, 0x3333 };
u32 l[3] = { 0x11111111UL, 0x89abcdefUL, 0x33333333UL };
volatile u8 *pb = b + 1;
volatile u16 *pw = w + 1;
volatile u32 *pl = l + 1;
u8 calls;

NI void note(void) { calls++; }

NI u8 read_b(u8 x, int k) { if (k) { x = *pb; x = *pb; note(); } return x; }
NI u16 read_w(u16 x, int k) { if (k) { x = *pw; x = *pw; note(); } return x; }
NI u32 read_l(u32 x, int k) { if (k) { x = *pl; x = *pl; note(); } return x; }
NI u16 sum_w(void) { return *pw + *pw; }
NI u32 sum_l(void) { return *pl + *pl; }
NI u16 param_w(volatile u16 *p) { u16 x = p[1]; x = p[1]; p[0]; return x; }
NI void write_b(u8 x) { *pb = x; *pb = x; }
NI void write_w(u16 x) { *pw = 0; *pw = x; }
NI void write_l(u32 x) { *pl = 0; *pl = x; }

NI u8 step_b(volatile u8 *p) { (*p)++; (*p)++; return *p; }
NI u16 step_w(volatile u16 *p) { ++*p; (*p) *= 3; return (*p)--; }
NI u32 step_l(volatile u32 *p) { (*p)++; *p += 0x10000UL; return *p; }
struct F { u8 a; unsigned f:3; unsigned g:4; } fl2;
NI u8 field(volatile struct F *p) { p->f = 5; p->g = 9; p->f = 2; p->f++; return p->f * 16 + p->g; }

static void test_steps(void)
{
    b[1] = 0xfe; Assert(step_b(b + 1) == 0 && b[0] == 1 && b[1] == 0 && b[2] == 3, "byte");
    w[1] = 0x00ff; Assert(step_w(w + 1) == 0x300 && w[1] == 0x2ff && w[2] == 0x3333, "word");
    l[1] = 0xffffUL; Assert(step_l(l + 1) == 0x20000UL && l[2] == 0x33333333UL, "long");
    Assert(field(&fl2) == 0x39, "bit-fields");
}

static void test_reads(void)
{
    Assert(read_b(5, 1) == 0x92 && read_b(5, 0) == 5, "byte");
    Assert(read_w(5, 1) == 0x8234 && read_w(5, 0) == 5, "word");
    Assert(read_l(5, 1) == 0x89abcdefUL && read_l(5, 0) == 5, "long");
    Assert(sum_w() == 0x0468, "two words");
    Assert(sum_l() == 0x13579bdeUL, "two longs");
    Assert(param_w(w) == 0x8234, "a parameter");
}

static void test_writes(void)
{
    write_b(0xa5); Assert(b[0] == 1 && b[1] == 0xa5 && b[2] == 3, "byte");
    write_w(0xa5b6); Assert(w[0] == 0x1111 && w[1] == 0xa5b6 && w[2] == 0x3333, "word");
    write_l(0xa5b6c7d8UL);
    Assert(l[0] == 0x11111111UL && l[1] == 0xa5b6c7d8UL && l[2] == 0x33333333UL, "long");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Volatile values");
    suite_add_test(test_reads);
    suite_add_test(test_writes);
    suite_add_test(test_steps);
    return suite_run();
}
