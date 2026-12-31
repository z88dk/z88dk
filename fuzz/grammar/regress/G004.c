/* seed: 1010 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static volatile uint32_t g_vol = ((uint32_t)0x728b6e96u);
static uint32_t g_arr[8] = { ((uint32_t)0xaafaf8e6u), ((uint32_t)0x10ed8930u), ((uint32_t)0xcd4a73cbu), ((uint32_t)0xb860edc5u), ((uint32_t)0x9abd1f5bu), ((uint32_t)0x1a7ebe42u), ((uint32_t)0xa092f5a4u), ((uint32_t)0x1b3555d2u) };
static uint64_t g_w64 = 0x591533e3d312398dull;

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

    state = ((uint32_t)0x000003f2u);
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
w64 = (0x369adb3dce1da7c9ull + (w64 - 0xa7bedf9c89f6aba8ull));
/* END-REGIONS */
    printf("%08lx\n", (unsigned long)state);
    return 0;
}
