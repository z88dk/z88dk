/* A long long plus or minus 1 is l_i64_inc / l_i64_dec in every spelling: binary, either operand
   order, compound and ++/--, on locals, globals, array elements, members and through pointers. Each
   value crosses a carry or borrow through several bytes. i64step_asm.ok checks the text. */
#include "test.h"

#define NI __attribute__((noinline))

typedef long long s64;
typedef unsigned long long u64;

struct box { u64 v; };

static u64 g;
static u64 ga[2];
static u64 gb[2];

NI static u64 add1(u64 x) { return x + 1; }
NI static u64 rev1(u64 x) { return 1 + x; }
NI static u64 sub1(u64 x) { return x - 1; }
NI static u64 addm1(u64 x) { return x + -1; }
NI static u64 subm1(u64 x) { return x - -1; }
NI static s64 sdec(s64 x) { return x - 1LL; }
NI static void cadd(u64 *p) { *p += 1; }
NI static void csub(u64 *p) { *p -= 1ull; }
NI static void member(struct box *b) { b->v += 1; b->v -= 1; b->v -= 1; }
NI static u64 locals(u64 x) { x += 1; x += 1; x -= 1; ++x; x++; --x; return x; }
/* global elements: a local u64 array written from a parameter is miscompiled (separate) */
NI static u64 arr(u64 x) { gb[0] = x; gb[1] = x; gb[1] -= 1; gb[0] += 1; return gb[0] + gb[1]; }
NI static u64 glob(void) { g -= 1; ga[1] += 1; return g; }
NI static unsigned int popcount(u64 u)
{
    unsigned int n = 0;
    while (u) { u = u & (u - 1ull); n++; }
    return n;
}

static void test_i64step(void)
{
    struct box b;
    u64 v;

    Assert(add1(0x00000000ffffffffULL) == 0x0000000100000000ULL, "add 1");
    Assert(rev1(0x0000ffffffffffffULL) == 0x0001000000000000ULL, "1 add");
    Assert(sub1(0x0000000100000000ULL) == 0x00000000ffffffffULL, "sub 1");
    Assert(sub1(0) == 0xffffffffffffffffULL, "sub 1 wraps");
    Assert(add1(0xffffffffffffffffULL) == 0, "add 1 wraps");
    Assert(addm1(0x0100000000000000ULL) == 0x00ffffffffffffffULL, "add -1");
    Assert(subm1(0x00ffffffffffffffULL) == 0x0100000000000000ULL, "sub -1");
    Assert(sdec(0) == -1, "signed dec");
    v = 0xffffffULL;
    cadd(&v);
    Assert(v == 0x1000000ULL, "compound add through pointer");
    csub(&v);
    Assert(v == 0xffffffULL, "compound sub through pointer");
    b.v = 0x100000000ULL;
    member(&b);
    Assert(b.v == 0xffffffffULL, "member");
    Assert(locals(0xfffffffeULL) == 0x100000000ULL, "locals");
    Assert(arr(0x200000000ULL) == 0x400000000ULL, "array elements");
    g = 0x10000000000ULL;
    ga[1] = 0xffffULL;
    Assert(glob() == 0xffffffffffULL && ga[1] == 0x10000ULL, "globals");
    Assert(popcount(0xfffffffffffffffeULL) == 63 && popcount(0x8000000000000001ULL) == 2, "popcount");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Long long steps by one");
    suite_add_test(test_i64step);
    return suite_run();
}
