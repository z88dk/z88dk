/* seed: 8 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static volatile uint32_t g_vol = ((uint32_t)0xea40a322u);
static uint32_t g_arr[8] = { ((uint32_t)0x7a43dc49u), ((uint32_t)0x7769dce8u), ((uint32_t)0x1e8b2f79u), ((uint32_t)0x002b69e0u), ((uint32_t)0xbf774cf0u), ((uint32_t)0xd391251bu), ((uint32_t)0x2ea20c17u), ((uint32_t)0xaac6b96fu) };
static uint64_t g_w64 = 0x63cb6af52ea4e322ull;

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

    state = ((uint32_t)0x00000008u);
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
state = (state + tmp);
/*R*/
state = (state ^ tmp);
/*R*/
for (i = 0u; i < 5u; i = i + 1u) {
    acc = (acc + inv);
}
state = (state + acc);
/*R*/
state = (state ^ g_arr[(i & 7u)] ^ g_arr[((i + 1u) & 7u)]);
/*R*/
state = (state ^ ((uint32_t)w64) ^ ((uint32_t)(w64 >> 32)));
/*R*/
{
    uint32_t slot;
    uint32_t *pa;
    uint32_t *pb;
    slot = state;
    pa = &slot;
    pb = pa;
    *pb = ((*pa + ((uint32_t)0x00b7fb58u)) ^ tmp);
    state = (state ^ *pa);
    memcpy(&tmp, pa, sizeof tmp);
    state = (state ^ tmp);
}
/*R*/
w64 = ((uint64_t)tmp);
/*R*/
state = (state ^ ((uint32_t)w64) ^ ((uint32_t)(w64 >> 32)));
/*R*/
state = (state ^ tmp);
/*R*/
state = (state ^ acc ^ inv ^ tmp ^ i);
/* END-REGIONS */
    printf("%08lx\n", (unsigned long)state);
    return 0;
}
