/* A byte written to its frame slot once and read back once, later in the same block, is
   parked on the stack (`push af` .. `pop hl; and h`) in sp mode. Checks each byte operator,
   the parked value on either side of a subtract, stack parameters read while a byte is
   parked, several parks in one function, and a value read twice (which keeps its slot). */
#include "test.h"

typedef unsigned char u8;
typedef unsigned int u16;

u8 flags[40];
const u8 bit[8] = { 1, 2, 4, 8, 16, 32, 64, 128 };
u16 words[8];

u8 test_flag(u16 i) { return flags[i >> 3] & bit[i & 7]; }
void clear_flag(u16 i) { flags[i >> 3] &= (u8)~bit[i & 7]; }
void set_flag(u16 i) { flags[i >> 3] |= bit[i & 7]; }
void flip_flag(u16 i) { flags[i >> 3] ^= bit[i & 7]; }

u8 op_add(u16 i, u16 j) { return flags[i >> 3] + bit[j & 7]; }
u8 op_sub(u16 i, u16 j) { return flags[i >> 3] - bit[j & 7]; }
u8 op_rsub(u16 i, u16 j) { u8 a = flags[i >> 3]; u8 b = bit[j & 7]; return b - a; }

/* later parameters are read at sp+N with the byte parked below them */
u8 params(u16 i, u16 j, u16 k, u16 m)
{
    u8 a = flags[i >> 1];
    u8 b = bit[(j + k - m) & 7];
    return a ^ b;
}

/* four loads: more than one park is wanted at a time */
u8 mix4(u16 i, u16 j, u16 k, u16 m)
{
    u8 a = flags[i & 31], b = flags[j & 31], c = flags[k & 31], d = flags[m & 31];
    return (u8)((a ^ b) + (c & d)) - (u8)(a | d);
}

/* a word stays alive across the parked byte */
u16 with_word(u16 i, u16 j)
{
    u16 w = words[i & 7] + words[j & 7];
    u8 a = flags[i >> 3] & bit[j & 7];
    return w + a + words[(i + j) & 7];
}

/* read twice, and across a branch */
u8 twice(u16 i, u16 j)
{
    u8 a = flags[i >> 3];
    u8 b = a & bit[j & 7];
    if (b) return a - b;
    return a + 1;
}

static void setup(void)
{
    u8 i;
    for (i = 0; i < 40; i++) flags[i] = (u8)(i * 29 + 7);
    for (i = 0; i < 8; i++) words[i] = 0x1234 * (i + 1);
}

static u8 ref(u16 i) { return (u8)(i * 29 + 7); }
static u8 rbit(u16 i) { u8 r = 1, n = (u8)i & 7; while (n) { r <<= 1; n--; } return r; }

static void test_flags(void)
{
    u16 i;
    u8 bad = 0;
    for (i = 0; i < 320; i++) {
        u8 r = ref(i >> 3), m = rbit(i);
        setup();
        if (test_flag(i) != (u8)(r & m)) bad = 1;
        clear_flag(i);
        if (flags[i >> 3] != (u8)(r & (u8)~m)) bad = 2;
        set_flag(i);
        if (flags[i >> 3] != (u8)(r | m)) bad = 3;
        flip_flag(i);
        if (flags[i >> 3] != (u8)((r | m) ^ m)) bad = 4;
    }
    Assert(bad == 0, "bit flag helpers");
}

static void test_ops(void)
{
    u16 i, j;
    u8 bad = 0;
    setup();
    for (i = 0; i < 40; i++)
        for (j = 0; j < 8; j++) {
            u8 r = ref(i), m = rbit(j);
            if (op_add(i << 3, j) != (u8)(r + m)) bad = 1;
            if (op_sub(i << 3, j) != (u8)(r - m)) bad = 2;
            if (op_rsub(i << 3, j) != (u8)(m - r)) bad = 3;
            if (params(i << 1, j, 9, 4) != (u8)(r ^ rbit(j + 5))) bad = 4;
            if (twice(i << 3, j) != ((r & m) ? (u8)(r - m) : (u8)(r + 1))) bad = 5;
        }
    Assert(bad == 0, "operators");
}

static void test_mixed(void)
{
    u16 i;
    u8 bad = 0;
    setup();
    for (i = 0; i < 32; i++) {
        u8 a = ref(i), b = ref((i + 3) & 31), c = ref((i * 5) & 31), d = ref((i ^ 9) & 31);
        u8 t = (u8)(a ^ b) + (u8)(c & d);
        u8 o = a | d;
        u16 w = 0x1234 * ((i & 7) + 1) + 0x1234 * (((i + 2) & 7) + 1);
        t -= o;
        if (mix4(i, i + 3, i * 5, i ^ 9) != t) bad = 1;
        w += (u8)(ref(i >> 3) & rbit(i + 2));
        w += 0x1234 * (((i + i + 2) & 7) + 1);
        if (with_word(i, i + 2) != w) bad = 2;
    }
    Assert(bad == 0, "several live values");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Bytes parked on the stack");
    suite_add_test(test_flags);
    suite_add_test(test_ops);
    suite_add_test(test_mixed);
    return suite_run();
}
