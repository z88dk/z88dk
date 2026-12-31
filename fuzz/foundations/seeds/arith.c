/* 32-bit and 64-bit unsigned arithmetic. Prints one %08lx checksum. */
#include <stdio.h>
#include <stdint.h>

static uint32_t mix(uint32_t h, uint32_t v)
{
    h ^= v;
    h *= 0x01000193u;
    return h;
}

int main(void)
{
    uint32_t a = 0x12345678u;
    uint32_t b = 0x9abcdef0u;
    uint64_t w = ((uint64_t)a << 32) | (uint64_t)b;
    uint64_t q = w * 0x100000001ull;
    uint32_t h = 0x811c9dc5u;

    h = mix(h, a + b);
    h = mix(h, a - b);
    h = mix(h, a * b);
    h = mix(h, (uint32_t)(q >> 32));
    h = mix(h, (uint32_t)q);
    h = mix(h, (uint32_t)(w / 7ull));
    h = mix(h, (uint32_t)((w >> 3) ^ (w << 1)));
    printf("%08lx\n", (unsigned long)h);
    return 0;
}
