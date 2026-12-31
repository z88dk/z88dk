/* Dense case labels over a numeric range. sccz80 rejects GNU case lo ... hi. */
#include <stdio.h>
#include <stdint.h>

static uint32_t bucket(uint32_t n)
{
    switch (n) {
    case 0:
        return 1u;
    case 1:
    case 2:
    case 3:
    case 4:
        return 10u;
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
        return 20u;
    case 10:
    case 11:
        return 30u;
    default:
        return n ^ 0x55u;
    }
}

int main(void)
{
    uint32_t h = 0;
    uint32_t i;

    for (i = 0; i < 16; i++)
        h = h * 33u + bucket(i);
    printf("%08lx\n", (unsigned long)h);
    return 0;
}
