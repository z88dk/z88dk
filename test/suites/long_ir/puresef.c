/* A call to a pure function (pure_fn: it only computes a result) counts as free of side
   effects, so `0 * f(x)` and `0 & f(x)` fold to 0 and the call is not emitted. tiny-AES's
   Multiply(x, 0x0e) has the term (y>>4 & 1) * xtime(xtime(xtime(xtime(x)))): four dead
   calls. A call that does have an effect, and an argument that does, still run. The
   Makefile counts the calls to xt in mul0e (z80): only the live terms, 1 + 2 + 3. */
#include "test.h"

typedef unsigned char u8;

static int counter;

static u8 xt(u8 x)
{
    return (u8)((x << 1) ^ (((x >> 7) & 1) * 0x1b));
}

static int impure(int v)
{
    counter++;
    return v;
}

#define MUL(x, y) ((u8)((((y) & 1) * (x)) ^ (((y) >> 1 & 1) * xt(x)) ^ (((y) >> 2 & 1) * xt(xt(x))) \
                  ^ (((y) >> 3 & 1) * xt(xt(xt(x)))) ^ (((y) >> 4 & 1) * xt(xt(xt(xt(x)))))))

u8 mul0e(u8 a) { return MUL(a, 0x0e); }
u8 mul0b(u8 a) { return MUL(a, 0x0b); }
u8 mul0d(u8 a) { return MUL(a, 0x0d); }
u8 mul09(u8 a) { return MUL(a, 0x09); }

static void test_puresef(void)
{
    unsigned sum = 0;
    int a, i = 0;

    Assert(mul0e(0x57) == 103 && mul0b(0x57) == 119 && mul0d(0x57) == 158 && mul09(0x57) == 217, "GF(2^8) products");
    for (a = 0; a < 256; a++)
        sum += mul0e((u8)a) * 1u + mul0b((u8)a) * 3u + mul0d((u8)a) * 5u + mul09((u8)a) * 7u;
    Assert((sum & 0xffff) == 63488u, "all 256 inputs, four multipliers");

    /* a call with an effect is kept, even under a zero multiplier */
    counter = 0;
    a = 0 * impure(3);
    Assert(a == 0 && counter == 1, "0 * impure() still calls it");
    a = 0 & impure(3);
    Assert(a == 0 && counter == 2, "0 & impure() still calls it");

    /* an argument with an effect is still evaluated, though the pure call is dropped */
    a = 0 * xt((u8)i++);
    Assert(a == 0 && i == 1, "the argument of a dropped pure call is evaluated");
    a = 0 & xt(xt((u8)i++));
    Assert(a == 0 && i == 2, "and in a nested call");
    a = 1 * xt(5);
    Assert(a == 10, "a live pure call is kept");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Pure calls under a zero operand");
    suite_add_test(test_puresef);
    return suite_run();
}
