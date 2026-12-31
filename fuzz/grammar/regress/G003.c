/* seed: 482 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static volatile uint32_t g_vol = ((uint32_t)0x685a2072u);
static uint32_t g_arr[8] = { ((uint32_t)0x17d960bcu), ((uint32_t)0x5453d79au), ((uint32_t)0x4f2a5861u), ((uint32_t)0x72b14f6au), ((uint32_t)0x72f6cf14u), ((uint32_t)0x99bd4e6cu), ((uint32_t)0xc08cc99du), ((uint32_t)0x059b8e05u) };
static uint64_t g_w64 = 0xa5327b1b8fdf2ff4ull;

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
    return ((((uint32_t)0xfef16b8bu) >> 8u) + (((uint32_t)0xc2c034a8u) | x));
}

static uint32_t op1(uint32_t x) {
    return ((((uint32_t)0x1292f201u) | ((uint32_t)0x9dfa8f10u)) << 3u);
}

static uint32_t op2(uint32_t x) {
    return ((uint32_t)0x622b91eau);
}

static uint32_t op3(uint32_t x) {
    return ((uint32_t)0x217b00d1u);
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

    state = ((uint32_t)0x000001e2u);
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
switch (state & 7u) {
    case 2u:
        state = ((((uint32_t)pun.b[3]) ^ ((uint32_t)rec.f0)) ^ (acc / (((uint32_t)pun.h[1]) | 1u)));
        break;
    case 0u:
        state = (tmp & (((uint32_t)rec.f2) >> (acc & 31u)));
        /* fall through */
    case 1u:
        state = ((rec.z % (((uint32_t)pun.b[1]) | 1u)) / ((((uint32_t)rec.f1) ^ ((uint32_t)pun.h[1])) | 1u));
        break;
    case 3u:
    case 4u:
        state = ((((uint32_t)pun.b[2]) + ((uint32_t)pun.h[0])) % ((rec.z | ((uint32_t)pun.b[2])) | 1u));
        break;
    case 6u:
        state = ((uint32_t)pun.h[1]);
        break;
default:
    state = (i & ((uint32_t)pun.b[1]));
    break;
}
/*R*/
state = ft[(state & 3u)](((uint32_t)pun.h[1]));
/* END-REGIONS */
    printf("%08lx\n", (unsigned long)state);
    return 0;
}
