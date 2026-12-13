/* [pair-forms] Word values that live in BC, the DE word home and an index pair are
   compared, subtracted and swapped half by half through A, so a loop of three words
   needs no stack slot. The asm check in the Makefile looks for the byte-wise compare
   and subtract on z80. Every CPU runs the behavioural checks. */
#include "test.h"

static unsigned int gcd_swap(unsigned int a0, unsigned int b0)
{
    unsigned int a = a0, b = b0;
    while (b) { if (a > b) { unsigned int t = a; a = b; b = t; } b -= a; }
    return a;
}

static unsigned int gcd_local(void)
{
    unsigned int a = 1071, b = 462;
    while (b) { if (a > b) { unsigned int t = a; a = b; b = t; } b -= a; }
    return a;
}

static unsigned int gcd_local_big(void)
{
    unsigned int a = 65535U, b = 43690U;
    while (b) { if (a > b) { unsigned int t = a; a = b; b = t; } b -= a; }
    return a;
}

static unsigned int gcd_eq_local(void)
{
    unsigned int a = 4620, b = 1155;
    while (a != b) { if (a > b) a -= b; else b -= a; }
    return a;
}

/* the swap taken on the first trip and never again, and not at all */
static unsigned int swap_count(unsigned int a, unsigned int b)
{
    unsigned int n = 0;
    while (b) { if (a > b) { unsigned int t = a; a = b; b = t; n++; } b -= a; }
    return n * 1000U + a;
}

/* a def of the loop's word outside the loop that is not a plain load or move */
static int mod_neg(int a, int m)
{
    int neg = a < 0;
    if (neg) a = -a;
    while (a >= m) a -= m;
    return neg ? -a : a;
}

/* a helper call inside the loop, and a parameter that arrives in HL */
static unsigned gcd_mod(unsigned a, unsigned b)
{
    unsigned t;
    while (b) { t = b; b = a % b; a = t; }
    return a;
}

/* an accumulator the allocator already keeps in IY must stay there: a DE home was 10% slower */
static int sum_to(int n)
{
    int s = 0, i;
    for (i = 0; i < n; ++i) s += i;
    return s;
}

static void test_pairloop(void)
{
    Assert(gcd_local() == 21U, "gcd 1071 462");
    Assert(gcd_local_big() == 21845U, "gcd 65535 43690");
    Assert(gcd_eq_local() == 1155U, "gcd_eq 4620 1155");
    Assert(gcd_swap(84, 30) == 6U, "84,30");
    Assert(gcd_swap(30, 84) == 6U, "30,84");
    Assert(gcd_swap(7, 7) == 7U, "7,7");
    Assert(gcd_swap(5, 0) == 5U, "5,0");
    Assert(gcd_swap(65535U, 1) == 1U, "65535,1");
    Assert(swap_count(5, 3) == 3001U, "swap 5,3");
    Assert(swap_count(30, 84) == 2006U, "swap 30,84");
    Assert(sum_to(100) == 4950, "sum_to");
    Assert(mod_neg(-300, 4) == 0, "mod_neg -300");
    Assert(mod_neg(-293, 4) == -1, "mod_neg -293");
    Assert(mod_neg(293, 4) == 1, "mod_neg 293");
    Assert(gcd_mod(48u, 18u) == 6U, "gcd_mod 48,18");
    Assert(gcd_mod(17u, 5u) == 1U, "gcd_mod 17,5");
    Assert(gcd_mod(0u, 9u) == 9U, "gcd_mod 0,9");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Register pair loops");
    suite_add_test(test_pairloop);
    return suite_run();
}
