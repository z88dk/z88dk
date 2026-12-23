/* A function whose last act is a call that hands on its own trailing parameters, in order and
   untouched, jumps to the callee instead of calling it: the argument words it was given are
   already the callee's, and its caller pops them once. The tf_ functions below must do that and
   the tn_ functions must not (a swapped, changed, constant or extra argument, a converted
   result). tailforward_asm.ok checks which is which. The results are checked here, and so is the
   stack: a callee reached through a forward runs where a direct call would put it (the wrapper's
   frame and return address are gone), and the repeated calls would corrupt the caller's own
   locals if a forward left the stack off by a word.

   Every function is noinline: the compiler would otherwise inline a small one into its caller. */
#include "test.h"
#include <string.h>
#include <stdio.h>

#define NOINL __attribute__((noinline))

static int sink;

/* callees */
NOINL int ts_add3(int a, int b, int c)  { return a * 100 + b * 10 + c; }
NOINL int ts_add2(int b, int c)         { return b * 10 + c; }
NOINL int ts_one(int c)                 { return c + 1000; }
NOINL int ts_zero(void)                 { return 77; }
NOINL long ts_long(long x, int y)       { return x * 10 + y; }
NOINL int ts_sw(int b, int a)           { return b * 10 + a; }
NOINL int ts_chars(char a, char b)      { return a * 10 + b; }
NOINL void ts_void(int a, int b)        { sink = a * 10 + b; }
NOINL int ts_ll(long long a, int b)                   { return (int)(a >> 32) * 100 + (int)a * 10 + b; }
/* callees that must not be jumped to: one pops its own arguments, one takes its argument in HL (and
   sprintf, below, counts its variadic arguments in A) */
NOINL int ts_callee(int a, int b) __z88dk_callee { return a * 10 + b; }
NOINL int ts_fast(int a) __z88dk_fastcall        { return a + 5; }

/* a local's address moves with the stack pointer */
NOINL unsigned ts_probe(int a, int b, int c) { volatile char x; (void)a; (void)b; (void)c; return (unsigned)(void *)&x; }

/* forwarded: a jump */
NOINL int  tf_exact(int a, int b, int c)         { return ts_add3(a, b, c); }
NOINL unsigned tf_probe(int a, int b, int c)     { return ts_probe(a, b, c); }
NOINL unsigned tn_probe(int a, int b)            { return ts_probe(a, b, 0); }
NOINL int  tf_lead(int x, int a, int b, int c)   { return ts_add3(a, b, c); }
NOINL int  tf_suffix(int a, int b, int c)        { return ts_add2(b, c); }
NOINL int  tf_one(int a, int b, int c)           { return ts_one(c); }
NOINL int  tf_zero(int a, int b)                 { return ts_zero(); }
NOINL long tf_long(long x, int y)                { return ts_long(x, y); }
NOINL void tf_void(int a, int b)                 { ts_void(a, b); }
NOINL int  tf_ll(long long a, int b)              { return ts_ll(a, b); }
NOINL int  tf_llx(int y, long long a, int b)      { return ts_ll(a, b); }
NOINL int  tb_chars(char a, char b)              { return ts_chars(a, b); }
NOINL int  tf_chain(int a, int b, int c)         { return tf_exact(a, b, c); }
NOINL int  tf_cond(int a, int b)                 { if (a) return ts_add2(a, b); return ts_one(b); }
NOINL int  tf_frame(int a, int b)
{
    volatile int t[4];
    t[0] = a; t[1] = b;
    if (t[0] > 0) return ts_add2(a, b);
    return -1;
}
NOINL void *tf_memcpy(void *d, const void *s, unsigned int n) { return memcpy(d, s, n); }

/* a char parameter reaches the call through a conversion, so it is a call for now: results only */
/* not forwarded: a call */
NOINL int tn_swap(int a, int b)                  { return ts_sw(b, a); }
NOINL int tn_mod(int a, int b)                   { a++; return ts_add2(a, b); }
NOINL int tn_const(int a, int b)                 { return ts_add3(a, b, 5); }
NOINL int tn_conv(int a, int b)                  { return ts_add2(a, b) + 1; }
NOINL int tn_callee(int a, int b)                 { return ts_callee(a, b); }
NOINL int tn_fast(int a, int b)                   { return ts_fast(b); }
NOINL int tn_va(char *buf, const char *fmt, int x) { return sprintf(buf, fmt, x); }

static void test_tailforward(void)
{
    unsigned char src[8], dst[8];
    unsigned direct, forwarded, called;
    int canary[4];
    int i;

    canary[0] = 11; canary[1] = 22; canary[2] = 33; canary[3] = 44;

    Assert(tf_exact(1, 2, 3) == 123, "exact");
    Assert(tf_lead(9, 4, 5, 6) == 456, "extra leading parameter");
    Assert(tf_suffix(9, 7, 8) == 78, "trailing parameters only");
    Assert(tf_one(8, 8, 3) == 1003, "last parameter only");
    Assert(tf_zero(5, 6) == 77, "callee without arguments");
    Assert(tf_long(30L, 4) == 304L, "long parameter");
    tf_void(6, 7);
    Assert(sink == 67, "void forward");
    Assert(tb_chars(3, 4) == 34, "char parameters");
    Assert(tf_chain(7, 8, 9) == 789, "forward of a forward");
    Assert(tf_ll(0x0000000200000003LL, 4) == 234, "long long parameter");
    Assert(tf_llx(9, 0x0000000200000003LL, 4) == 234, "extra leading parameter before a long long");
    Assert(tf_cond(2, 3) == 23 && tf_cond(0, 3) == 1003, "forward in either branch");
    Assert(tf_frame(4, 5) == 45 && tf_frame(-1, 5) == -1, "forward from a function with a frame");

    for (i = 0; i < 8; i++) { src[i] = (unsigned char)(i * 3 + 1); dst[i] = 0; }
    Assert(tf_memcpy(dst, src, 8) == dst, "memcpy forward returns dst");
    for (i = 0; i < 8; i++) Assert(dst[i] == src[i], "memcpy forward copies");

    Assert(tn_swap(1, 2) == 21, "swapped arguments");
    Assert(tn_mod(1, 2) == 22, "modified parameter");
    Assert(tn_const(1, 2) == 125, "constant argument");
    Assert(tn_conv(1, 2) == 13, "converted result");
    Assert(tn_callee(3, 4) == 34, "callee that pops its own arguments");
    Assert(tn_fast(0, 6) == 11, "fastcall callee");
    {
        char b[8];
        Assert(tn_va(b, "%d", 42) == 2 && b[0] == '4' && b[1] == '2', "variadic callee");
    }

    direct = ts_probe(1, 2, 3);
    forwarded = tf_probe(1, 2, 3);
    called = tn_probe(1, 2);
    Assert(forwarded == direct, "a forwarded callee runs where a direct call would put it");
    Assert(called < direct, "a plain call leaves the wrapper's frame on the stack");

    for (i = 0; i < 50; i++) {
        (void)tf_exact(i, i, i); (void)tf_chain(1, 2, 3); (void)tf_frame(1, 2);
        tf_void(i, 1); (void)tf_long(1L, 2);
    }
    Assert(canary[0] == 11 && canary[1] == 22 && canary[2] == 33 && canary[3] == 44,
           "the caller's locals survive the forwards");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Tail-call forwarding");
    suite_add_test(test_tailforward);
    return suite_run();
}
