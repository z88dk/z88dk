/* Alias through memcpy and an unsigned char union member. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

union word {
    uint32_t u;
    unsigned char b[4];
};

int main(void)
{
    union word p;
    unsigned char raw[8];
    uint32_t a;
    uint32_t b;
    uint32_t h;

    p.u = 0x04030201u;
    memcpy(raw, p.b, 4);
    raw[4] = (unsigned char)(raw[0] ^ 0xffu);
    raw[5] = raw[1];
    raw[6] = raw[2];
    raw[7] = raw[3];
    memcpy(&a, raw, 4);
    memcpy(&b, raw + 4, 4);
    p.b[0] = (unsigned char)(p.b[0] ^ 0x0fu);

    h = 0x811c9dc5u;
    h ^= a;
    h *= 0x01000193u;
    h ^= b;
    h *= 0x01000193u;
    h ^= p.u;
    h *= 0x01000193u;
    printf("%08lx\n", (unsigned long)h);
    return 0;
}
