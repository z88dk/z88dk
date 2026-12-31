/* seed: 1473 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static volatile uint32_t g_vol = ((uint32_t)0x57b9550du);
static uint32_t g_arr[8] = { ((uint32_t)0x1d67f15cu), ((uint32_t)0x347c7ab4u), ((uint32_t)0x92d241c7u), ((uint32_t)0xd6ca068du), ((uint32_t)0x12a3b5c9u), ((uint32_t)0x3737141cu), ((uint32_t)0xa787c7f2u), ((uint32_t)0x000ab804u) };
static uint64_t g_w64 = 0xf4ce2ec83e47afd9ull;

struct Rec {
    uint32_t x;
    unsigned f0 : 3;
    unsigned f1 : 5;
    unsigned f2 : 4;
    uint16_t y;
    uint32_t z;
};

union Pun {
    uint32_t w;
    uint16_t h[2];
    uint8_t b[4];
};

static uint32_t op0(uint32_t x) {
    return ((((uint32_t)0xe437a7e0u) + x) + (((uint32_t)0x03be7718u) + ((uint32_t)0xf4426316u)));
}

static uint32_t op1(uint32_t x) {
    return ((uint32_t)0x2085f249u);
}

static uint32_t op2(uint32_t x) {
    return ((((uint32_t)0xa4e4237fu) >> 0u) & (x >> 9u));
}

static uint32_t op3(uint32_t x) {
    return ((uint32_t)0x8b03a5f6u);
}

static uint32_t (*const ft[4])(uint32_t) = { op0, op1, op2, op3 };

int main(void) {
    uint32_t state;
    uint32_t acc;
    uint32_t inv;
    uint32_t tmp;
    uint32_t i;
    struct Rec rec;
    union Pun pun;
    uint64_t w64;

    state = ((uint32_t)0x000005c1u);
    acc = 0u;
    inv = 1u;
    tmp = 0u;
    i = 0u;
    rec.x = 0u;
    rec.f0 = 0u;
    rec.f1 = 0u;
    rec.f2 = 0u;
    rec.y = 0u;
    rec.z = 0u;
    pun.w = 0u;
    w64 = g_w64;
/* BEGIN-REGIONS */
/*R*/
tmp = g_vol;
/*R*/
g_vol = (state ^ ((uint32_t)0u));
/*R*/
state = (state + tmp);
/*R*/
tmp = g_vol;
/*R*/
state = (state ^ tmp);
/*R*/
inv = (state | 1u);
/*R*/
state = (((((uint32_t)rec.y) | acc) > ((uint32_t)rec.f2)) ? ((uint32_t)0u) : (((inv > ((uint32_t)0u))) ? ((uint32_t)rec.y) : (((uint32_t)0u) + ((uint32_t)w64))));
/*R*/
state = ft[(state & 3u)]((rec.z ^ rec.z));
/* END-REGIONS */
    printf("%08lx\n", (unsigned long)state);
    return 0;
}
