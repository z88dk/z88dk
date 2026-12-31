/* Calls through a table of function pointers. */
#include <stdio.h>
#include <stdint.h>

typedef uint32_t (*op_t)(uint32_t, uint32_t);

static uint32_t add(uint32_t a, uint32_t b)
{
    return a + b;
}

static uint32_t mul(uint32_t a, uint32_t b)
{
    return a * b;
}

static uint32_t bitxor(uint32_t a, uint32_t b)
{
    return a ^ b;
}

int main(void)
{
    op_t ops[3];
    uint32_t h = 0x1234u;
    uint32_t i;

    ops[0] = add;
    ops[1] = mul;
    ops[2] = bitxor;
    for (i = 0; i < 12; i++) {
        op_t f = ops[i % 3u];
        h = f(h, i + 1u);
    }
    printf("%08lx\n", (unsigned long)h);
    return 0;
}
