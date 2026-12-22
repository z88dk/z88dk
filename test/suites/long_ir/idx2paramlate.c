/* A pointer parameter first read after two loops that never touch it, and a loop that compares an
   index against the count parameter. The pointer used to take the index register from entry (a
   parameter is loaded in the prologue, so it must be the first occupant), which left the count to
   be compared against a frame slot on every trip. idx2paramlate_asm.ok checks the count is
   compared from a register; --opt-code-size keeps the old allocation. */
#include "test.h"

typedef unsigned char u8;
typedef unsigned int u16;

static u8 src[64];
static u8 dst[4];

static void kernel(u8 *d, const u8 *s, u16 n)
{
    u8 loc[16];
    u16 i, acc;
    u8 k;

    for (i = 0; i < 16; i++)
        loc[i] = (u8)i;
    acc = 0;
    for (i = 0; i < n; i++) {
        k = s[i] & 15;
        acc = (u16)(acc + loc[k]);
        loc[k] = (u8)(loc[k] + 1);
    }
    d[0] = (u8)acc;
    d[1] = (u8)(acc >> 8);
    d[2] = loc[15];
    d[3] = loc[0];
}

static void test_idx2paramlate(void)
{
    u16 i;

    for (i = 0; i < 64; i++) src[i] = (u8)(i * 7u + 3u);

    kernel(dst, src, 0);
    Assert(dst[0] == 0 && dst[1] == 0 && dst[2] == 15 && dst[3] == 0, "n=0");

    /* n=16: src[i]&15 visits every slot once; acc = sum of (loc[k] before bump) */
    kernel(dst, src, 16);
    Assert(dst[0] == 120 && dst[1] == 0, "n=16 acc");
    Assert(dst[2] == 16 && dst[3] == 1, "n=16 slots");

    kernel(dst, src, 64);
    Assert(dst[2] == (u8)(15 + 4) && dst[3] == (u8)(0 + 4), "n=64 slots");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Late-read parameter does not hold the index register");
    suite_add_test(test_idx2paramlate);
    return suite_run();
}
