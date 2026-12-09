/* A relational or && / || chain used as a value and added to a counter.
 *  - A load that appears on the right of two different && chains is not hoisted
 *    to the top of the function (cse-synth-rhs): the right operand only runs when
 *    the left does not decide the result, so hoisting it computes it on every path.
 *  - `n += (a && b)` increments n on the true path instead of building a 0 or 1
 *    and adding it (cond-inc); likewise `n -= ...` and `m = n + (...)`.
 * Each result is checked against the same computation through volatiles.
 */
#include "test.h"

#define NI __attribute__((noinline))

static unsigned char cell[32];

#define ARM(k, ia, ib) \
    n += (rc == (unsigned)(k) && p[ia] == (unsigned char)(k) && p[ib] != (unsigned char)((k) + 1))

NI static unsigned int arms(unsigned char *p, unsigned int rc)
{
    unsigned int n = 0;
    ARM(0x00FF, 0, 7);  ARM(0x0000, 3, 12); ARM(0x0001, 6, 17); ARM(0x0080, 9, 22);
    ARM(0x00E5, 12, 27); ARM(0x005A, 15, 0); ARM(0x00EB, 18, 5); ARM(0x0020, 7, 8);
    return n;
}

#define RARM(k, ia, ib) \
    if (vrc == (unsigned)(k) && q[ia] == (unsigned char)(k) && q[ib] != (unsigned char)((k) + 1)) vn = vn + 1

NI static unsigned int arms_ref(unsigned char *p, unsigned int rc)
{
    volatile unsigned int vn = 0;
    volatile unsigned int vrc = rc;
    unsigned char *volatile q = p;
    RARM(0x00FF, 0, 7);  RARM(0x0000, 3, 12); RARM(0x0001, 6, 17); RARM(0x0080, 9, 22);
    RARM(0x00E5, 12, 27); RARM(0x005A, 15, 0); RARM(0x00EB, 18, 5); RARM(0x0020, 7, 8);
    return vn;
}

/* || and subtraction, a byte counter, a long counter, and a different target */
NI static int mixed(int a, int b, unsigned char c, long *lp, unsigned int *out)
{
    int n = 100;
    unsigned char k = 7;
    long l = 1000;
    n -= (a < b || c == 3);
    n += (a == b && c != 0);
    k += (c > 9 && a != 0);
    k -= (b > 5 || c < 2);
    l += (a > 0 && b > 0);
    *out = (unsigned int)n + (a != b && b != 0);
    *lp = l;
    return n * 256 + k;
}

NI static int mixed_ref(int a, int b, unsigned char c, long *lp, unsigned int *out)
{
    volatile int n = 100;
    volatile unsigned char k = 7;
    volatile long l = 1000;
    if (a < b || c == 3) n = n - 1;
    if (a == b && c != 0) n = n + 1;
    if (c > 9 && a != 0) k = k + 1;
    if (b > 5 || c < 2) k = k - 1;
    if (a > 0 && b > 0) l = l + 1;
    *out = (unsigned int)n + ((a != b && b != 0) ? 1u : 0u);
    *lp = l;
    return n * 256 + k;
}

static void test_arms(void)
{
    unsigned i, rc;
    for (i = 0; i < 32; i++) cell[i] = (unsigned char)(i * 13 + 5);
    for (rc = 0; rc < 300; rc++)
        Assert(arms(cell, rc) == arms_ref(cell, rc), "arms");
    cell[0] = 0xFF; cell[3] = 0; cell[12] = 0xE5; cell[9] = 0x80;
    for (rc = 0; rc < 300; rc++)
        Assert(arms(cell, rc) == arms_ref(cell, rc), "arms hit");
}

static void test_mixed(void)
{
    int a, b; unsigned c;
    for (a = -3; a <= 3; a++)
        for (b = -3; b <= 7; b += 2)
            for (c = 0; c < 14; c += 3) {
                long l1, l2; unsigned int o1, o2;
                int r1 = mixed(a, b, (unsigned char)c, &l1, &o1);
                int r2 = mixed_ref(a, b, (unsigned char)c, &l2, &o2);
                Assert(r1 == r2 && l1 == l2 && o1 == o2, "mixed");
            }
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("boolean value added to a counter");
    suite_add_test(test_arms);
    suite_add_test(test_mixed);
    return suite_run();
}
