/* Nested loops with an induction variable folded into a checksum. */
#include <stdio.h>
#include <stdint.h>

int main(void)
{
    uint32_t h = 0;
    uint32_t i;

    for (i = 0; i < 40; i++) {
        uint32_t j;

        h += i * i;
        for (j = 0; j < i; j++) {
            h ^= (j + 3u);
            h = (h << 1) | (h >> 31);
        }
    }
    printf("%08lx\n", (unsigned long)h);
    return 0;
}
