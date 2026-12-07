/* [hcall-const-hl] `x = ...; K = const; helper(x, K)`: the constant load is moved
   up to a block boundary and emits nothing, and x goes into the helper in HL
   instead of through a frame slot (helpers take x in HL, K in DE). Each shape
   below is checked against values computed on the host: a sum divided, a load
   taken modulo, a difference multiplied, a loop whose value chain the moved
   constant must not split, and a constant read by two helper calls.
   [fc1-const-hl] The same for a __z88dk_fastcall(1) call: x goes to DE through
   HL (`ex de,hl`), then `ld hl,K` (maskbench's `look(key, 0x7ff)`).
 */
#include "test.h"

#define NI __attribute__((noinline))

static unsigned int g[8] = { 11, 222, 3333, 4444, 55, 606, 7070, 65535 };

NI unsigned int sumdiv(unsigned int a, unsigned int b) { return (a + b) / 10u; }
NI unsigned int loadmod(unsigned int *p, unsigned char i) { return p[i] % 7u; }
NI int diffmul(int a, int b) { return (a - b) * 1234; }
NI unsigned int loopdiv(unsigned int n)
{
    unsigned int s = 0, i;
    for (i = 0; i < n; i++) s += (g[i & 7] ^ i) / 3u;
    return s;
}
NI unsigned int twice(unsigned int a, unsigned int b)
{
    unsigned int x = (a ^ b) / 13u;
    unsigned int y = (a + b) % 13u;
    return x + y;
}

NI static unsigned int masked(unsigned int key, unsigned int mask) __z88dk_fastcall(1)
{
    return (unsigned int)(key & mask) + (unsigned int)(key >> 11);
}
NI unsigned int fc1loop(unsigned int n)
{
    unsigned int lcg = 0x51EDu, s = 0, i;
    for (i = 0; i < n; i++) {
        lcg = (unsigned int)(lcg * 181u + 17u);
        s += masked((unsigned int)(lcg ^ 0x1234u), 0x7ffu);
    }
    return s;
}

static void test_shapes(void)
{
    Assert(sumdiv(1234, 4321) == 555, "sumdiv");
    Assert(sumdiv(65535, 1) == 0, "sumdiv wrap");
    Assert(loadmod(g, 2) == 1, "loadmod 2");
    Assert(loadmod(g, 7) == 1, "loadmod 7");
    Assert(diffmul(100, 37) == 12206, "diffmul");
    Assert(diffmul(-5, 3) == -9872, "diffmul neg");
    Assert(loopdiv(20) == 56830u, "loopdiv");
    Assert(twice(40000, 12345) == 3403u, "twice");
    Assert(fc1loop(50) == 43506u, "fastcall(1) loop");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("a helper's HL argument behind a constant");
    suite_add_test(test_shapes);
    return suite_run();
}
