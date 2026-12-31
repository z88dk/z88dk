/* seed: 480 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static volatile uint32_t g_vol = ((uint32_t)0x55806638u);
static uint32_t g_arr[8] = { ((uint32_t)0x5ea1f39fu), ((uint32_t)0x3eaa337du), ((uint32_t)0x62ead17eu), ((uint32_t)0xf3b1795fu), ((uint32_t)0x9f832356u), ((uint32_t)0xfff446cau), ((uint32_t)0xce7538c2u), ((uint32_t)0xa6926529u) };
static uint64_t g_w64 = 0xe2ab000f0c9fda2eull;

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
    return (x >> 1u);
}

static uint32_t op1(uint32_t x) {
    return ((((uint32_t)0x1fb7e2b7u) << 2u) + (x >> 6u));
}

static uint32_t op2(uint32_t x) {
    return (((uint32_t)0x969a550cu) | (x | ((uint32_t)0x4508623fu)));
}

static uint32_t op3(uint32_t x) {
    return ((x & ((uint32_t)0x773b10f2u)) ^ (x | x));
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

    state = ((uint32_t)0x000001e0u);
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
state = ft[(state & 3u)]((((uint32_t)w64) + ((uint32_t)pun.b[2])));
/*R*/
{
    uint32_t slot;
    uint32_t *pa;
    uint32_t *pb;
    slot = state;
    pa = &slot;
    pb = pa;
    *pb = ((*pa + ((uint32_t)0x3a008a70u)) ^ tmp);
    state = (state ^ *pa);
    memcpy(&tmp, pa, sizeof tmp);
    state = (state ^ tmp);
}
/*R*/
state = (state ^ ((uint32_t)w64) ^ ((uint32_t)(w64 >> 32)));
/*R*/
state = (state ^ acc ^ inv ^ tmp ^ i);
/*R*/
state = (state ^ ((uint32_t)w64) ^ ((uint32_t)(w64 >> 32)));
/* END-REGIONS */
    printf("%08lx\n", (unsigned long)state);
    return 0;
}
