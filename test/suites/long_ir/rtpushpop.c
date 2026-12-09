/* [rt-pushpop] The tick estimate that picks between two renders of a function
   (de-rearb and its guards) runs before copt, and copt deletes an adjacent
   `push R; pop R` (#AF). Counting that pair charged one render 21 ticks per trip
   of sieve's inner loop; the estimate then called the render that keeps i_sq in
   IY 5.9% slower, when it runs 0.5% faster, and the guard refused it. The asm
   check in the Makefile looks for `add iy,de` (i_sq in IY) on z80.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "test.h"

#define SIZE 8000

static unsigned char flags[SIZE];

static unsigned int sieve_count(void)
{
    unsigned int i, i_sq, k, count;

    memset(flags, 0, SIZE);
    count = SIZE - 2;
    i_sq = 4;
    for (i = 2; i_sq < SIZE; ++i) {
        if (!flags[i]) {
            for (k = i_sq; k < SIZE; k += i) {
                count   -= !flags[k];
                flags[k] = 1;
            }
        }
        i_sq += i + i + 1;
    }
    return count;
}

static void test_rtpushpop(void)
{
    Assert(sieve_count() == 1007U, "primes below 8000");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Estimate skips push/pop pairs");
    suite_add_test(test_rtpushpop);
    return suite_run();
}
