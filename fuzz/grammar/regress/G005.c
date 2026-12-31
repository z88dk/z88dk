/* seed: 1180 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static volatile uint32_t g_vol = ((uint32_t)0x7cd7152fu);
static uint32_t g_arr[8] = { ((uint32_t)0x4a02261fu), ((uint32_t)0x6a96e338u), ((uint32_t)0x2e4222b4u), ((uint32_t)0xf4daf30cu), ((uint32_t)0x9738f3ffu), ((uint32_t)0x464e58c9u), ((uint32_t)0x980a3623u), ((uint32_t)0xa312b5efu) };
static uint64_t g_w64 = 0xe2fab78517e0766aull;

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






int main(void) {
    uint32_t state;
    uint32_t acc;
    uint32_t inv;
    uint32_t tmp;
    uint32_t i;
    struct Rec rec;
    union Pun pun;
    uint64_t w64;

    state = ((uint32_t)0x0000049cu);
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
state = (((inv >> (((uint32_t)pun.b[1]) & 31u)) | (acc & tmp)) / (((((uint32_t)pun.b[0]) | inv) + (((uint32_t)rec.y) >> 29u)) | 1u));
/*R*/
state = (state ^ ((uint32_t)w64) ^ ((uint32_t)(w64 >> 32)));
/*R*/
g_arr[(i & 7u)] = ((((uint32_t)w64) + ((uint32_t)pun.b[3])));
/*R*/
state = (state ^ g_arr[(i & 7u)] ^ g_arr[((i + 1u) & 7u)]);
/*R*/
state = (state ^ acc ^ inv ^ tmp ^ i);
/* END-REGIONS */
    printf("%08lx\n", (unsigned long)state);
    return 0;
}
