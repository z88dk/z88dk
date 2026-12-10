/* A word at the top of the stack read by one move and overwritten by the next
 * (`t = b; b = a; a += t`) is a `pop` and a `push` (tos-swap in gen_mov).
 * Rotating pairs, three-way rotations, swaps and Euclid steps, each checked
 * against the same arithmetic done through volatile locals, which never
 * keep a value in a register.
 */
#include "test.h"

#define NI __attribute__((noinline))

NI static unsigned fib(int n)
{
    int i; unsigned a = 0, b = 1, c;
    for (i = 0; i < n; i++) { c = b; b = a; a += c; }
    return a;
}
NI static unsigned fib_ref(int n)
{
    volatile int i; volatile unsigned a = 0, b = 1, c;
    for (i = 0; i < n; i++) { c = b; b = a; a = a + c; }
    return a;
}

/* the second value is read again after the step */
NI static unsigned fib_sum(int n)
{
    int i; unsigned a = 0, b = 1, c, s = 0;
    for (i = 0; i < n; i++) { c = b; b = a; a += c; s += b; }
    return s ^ a;
}
NI static unsigned fib_sum_ref(int n)
{
    volatile int i; volatile unsigned a = 0, b = 1, c, s = 0;
    for (i = 0; i < n; i++) { c = b; b = a; a = a + c; s = s + b; }
    return s ^ a;
}

/* a plain swap, and a three-way rotation */
NI static unsigned swap3(int n, unsigned x, unsigned y, unsigned z)
{
    int i; unsigned t;
    for (i = 0; i < n; i++) { t = x; x = y; y = z; z = t + i; }
    return x * 7u + y * 3u + z;
}
NI static unsigned swap3_ref(int n, unsigned x, unsigned y, unsigned z)
{
    volatile int i; volatile unsigned t, vx = x, vy = y, vz = z;
    for (i = 0; i < n; i++) { t = vx; vx = vy; vy = vz; vz = t + i; }
    return vx * 7u + vy * 3u + vz;
}

/* Euclid: (a, b) = (b, a % b) */
NI static unsigned gcd(unsigned a, unsigned b)
{
    unsigned t;
    while (b) { t = b; b = a % b; a = t; }
    return a;
}

/* the old value is still needed after the overwrite: not a swap */
NI static unsigned keep(int n)
{
    int i; unsigned a = 1, b = 2, t, u = 0;
    for (i = 0; i < n; i++) { t = b; b = a; a += t; u += t; }
    return u + b;
}
NI static unsigned keep_ref(int n)
{
    volatile int i; volatile unsigned a = 1, b = 2, t, u = 0;
    for (i = 0; i < n; i++) { t = b; b = a; a = a + t; u = u + t; }
    return u + b;
}

static void test_fib(void)
{
    int n;
    for (n = -1; n <= 24; n++) Assert(fib(n) == fib_ref(n), "fib");
    Assert(fib(10) == 55u, "fib 10");
    Assert(fib(24) == 46368u, "fib 24");
}

static void test_sum(void)
{
    int n;
    for (n = 0; n <= 20; n++) Assert(fib_sum(n) == fib_sum_ref(n), "fib_sum");
}

static void test_rotate(void)
{
    int n;
    for (n = 0; n <= 12; n++) {
        Assert(swap3(n, 1u, 2u, 3u) == swap3_ref(n, 1u, 2u, 3u), "swap3 small");
        Assert(swap3(n, 40000u, 5u, 65535u) == swap3_ref(n, 40000u, 5u, 65535u), "swap3 large");
    }
}

static void test_other(void)
{
    int n;
    Assert(gcd(48u, 18u) == 6u, "gcd");
    Assert(gcd(17u, 5u) == 1u, "gcd coprime");
    Assert(gcd(0u, 9u) == 9u, "gcd zero");
    for (n = 0; n <= 16; n++) Assert(keep(n) == keep_ref(n), "keep");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("a stack word read then overwritten");
    suite_add_test(test_fib);
    suite_add_test(test_sum);
    suite_add_test(test_rotate);
    suite_add_test(test_other);
    return suite_run();
}
