#include "test.h"

/* An unsigned bit-field narrower than int promotes to signed int.
   (7 - 8) < 0 is true. A 16-bit unsigned field stays unsigned, so
   65535 > 32767 is true. Each field is its own struct. */

struct Bf3 { unsigned a:3; };
struct Bf16 { unsigned b:16; };
struct Bf15 { unsigned c:15; };
struct Bf1 { unsigned d:1; };
struct BfS { signed int e:3; };

void test_bf_promote(void)
{
    struct Bf3 u3;
    struct Bf16 u16;
    struct Bf15 u15;
    struct Bf1 u1;
    struct BfS sg;

    u3.a = 7;
    Assert((u3.a - 8) < 0, "3-bit 7-8 is negative");
    Assert(~u3.a == -8, "3-bit complement is -8");
    Assert(-u3.a == -7, "3-bit negation is -7");
    u3.a += 1;
    Assert(u3.a == 0, "3-bit store wraps");

    /* A constant store of 65535 is rewritten by the peephole as the
       bytes 255,0 (signed 16-bit evaluation of that rule). The value
       has to arrive in a register. */
    {
        unsigned int v = 65535;

        u16.b = v;
    }
    Assert(u16.b > 32767, "16-bit stays unsigned");
    Assert((u16.b < 0) == 0, "16-bit is not negative");

    u15.c = 32767;
    Assert(u15.c > -1, "15-bit promotes signed");

    u1.d = 1;
    Assert((u1.d - 2) < 0, "1-bit 1-2 is negative");

    sg.e = -1;
    Assert(sg.e < 0, "signed field stays negative");
    Assert(~sg.e == 0, "signed field complement");
}

int suite_bfpromote(void)
{
    suite_setup("Bit-field promotion");
    suite_add_test(test_bf_promote);
    return suite_run();
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    exit(suite_bfpromote());
}
