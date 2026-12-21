/* An indirect call through a function-pointer table with a stacked byte argument, in a loop. The
   argument push rebuilds HL from the byte, so the call target (which can sit in BC when the
   allocator moves the loop pointer elsewhere) must be loaded into HL again before `call l_jphl`;
   a stale belief that HL still held it jumped to the byte. fnptrbyte_veto.ok forces each single
   vreg of `kernel` out of its register home in turn and runs the result. */
#include "test.h"

typedef unsigned char u8;
typedef unsigned int u16;

static u8 acc;

static void arm0(u8 b) { (void)b; acc = (u8)(acc + 1); }
static void arm1(u8 b) { acc = (u8)(acc + b); }
static void arm2(u8 b) { (void)b; acc ^= 0x5A; }
static void arm3(u8 b) { (void)b; acc = (u8)(acc << 1); }
static void arm4(u8 b) { (void)b; acc = (u8)(acc - 7); }
static void arm5(u8 b) { (void)b; acc |= 0x01; }
static void arm6(u8 b) { (void)b; acc &= 0xF0; }
static void arm7(u8 b) { (void)b; acc = (u8)(acc + 3); }

static void (*const tab[8])(u8) = { arm0, arm1, arm2, arm3, arm4, arm5, arm6, arm7 };

void kernel(u8 *dst, u8 *src, u16 n)
{
    u16 i;

    acc = 0;
    for (i = 0; i < n; i++)
        tab[src[i] & 7](src[i]);
    dst[0] = acc;
}

static u8 ref(const u8 *src, u16 n)
{
    u16 i;
    u8 a = 0;

    for (i = 0; i < n; i++) {
        switch (src[i] & 7) {
        case 0: a = (u8)(a + 1); break;
        case 1: a = (u8)(a + src[i]); break;
        case 2: a ^= 0x5A; break;
        case 3: a = (u8)(a << 1); break;
        case 4: a = (u8)(a - 7); break;
        case 5: a |= 0x01; break;
        case 6: a &= 0xF0; break;
        default: a = (u8)(a + 3); break;
        }
    }
    return a;
}

static u8 buf[64], out[1];

static void test_fnptrbyte(void)
{
    u16 i;

    for (i = 0; i < 64; i++) buf[i] = (u8)(i * 37u + 11u);
    kernel(out, buf, 64);
    Assert(out[0] == ref(buf, 64), "64 calls");
    kernel(out, buf, 1);
    Assert(out[0] == ref(buf, 1), "1 call");
    kernel(out, buf, 0);
    Assert(out[0] == 0, "no calls");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Indirect call with a stacked byte argument");
    suite_add_test(test_fnptrbyte);
    return suite_run();
}
