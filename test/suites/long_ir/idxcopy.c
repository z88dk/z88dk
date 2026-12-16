/* An index-register home read into DE or BC. The copy used to be `push iy; pop de`
   (25 T) on every CPU; on the CPUs with index halves z80asm spells `ld de,iy` as
   two half-register loads (16 T), elsewhere as the same push/pop. The sieve's
   inner loop keeps its running index in IY and reads it into DE every trip.
   The asm check pins the z80 build: it must use the `ld de,iy` / `ld bc,iy`
   spelling, and the code-size build must not. */
#include "test.h"

#define SIZE 600
static unsigned char flags[SIZE];

#define NI __attribute__((noinline))

NI static unsigned int sieve(unsigned int size)
{
    unsigned int i, k, prime, count = 0;

    for (i = 0; i < size; i++)
        flags[i] = 1;
    for (i = 0; i < size; i++) {
        if (flags[i]) {
            prime = i + i + 3;
            for (k = i + prime; k < size; k += prime)
                flags[k] = 0;
            count++;
        }
    }
    return count;
}

NI static unsigned int tail(unsigned int n, unsigned int step)
{
    unsigned int k, sum = 0;
    for (k = 1; k < n; k += step)
        sum += flags[k] + k;
    return sum;
}

void test_sieve(void)
{
    Assert(sieve(SIZE) == 196, "sieve(600) = 196 odd primes");
    Assert(sieve(100) == 45, "sieve(100) = 45 odd primes");
}

void test_tail(void)
{
    unsigned int expect = 0, k;
    sieve(SIZE);
    for (k = 1; k < 500; k += 7)
        expect += flags[k] + k;
    Assert(tail(500, 7) == expect, "tail(500,7)");
}

int main(void)
{
    suite_setup("idxcopy");
    suite_add_test(test_sieve);
    suite_add_test(test_tail);
    return suite_run();
}
