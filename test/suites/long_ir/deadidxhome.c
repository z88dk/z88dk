/* A word temporary live across a byte load gets an IX/IY home, but every read of it is served by HL.
   The copy into the home, and the save and restore of the register, must go (dead-idx-home) and the
   values must stay right; keep_home reads its home back after HL is reused, so it must keep it.
   deadidxhome_asm.ok checks the index register is absent from hash_key. */
#include "test.h"

typedef unsigned char u8;
typedef unsigned int u16;

static u8 key[8] = { 'a', 'k', 0, 255, 'z', 1, 128, 7 };
static u16 tab[8];

__attribute__((noinline)) u16 hash_key(const u8 *k)
{
    u16 h = 5381u;
    int i;

    for (i = 0; i < 4; i++)
        h = (u16)(((h << 5) + h + k[i]) & 0xffffu);
    return h;
}

/* The caller holds values across the call: IX and IY must come back unchanged. */
__attribute__((noinline)) u16 hash_all(const u8 *k, u16 n)
{
    u16 i, s = 0;

    for (i = 0; i < n; i++)
        s = (u16)(s * 3u + hash_key(k + i));
    return s;
}

__attribute__((noinline)) u16 keep_home(const u16 *a, u16 *d, u16 n)
{
    u16 i, s = 1;

    for (i = 0; i < n; i++) {
        u16 t = (u16)((s << 3) + s + a[i]);
        d[i] = (u16)(t ^ a[(i + 1) & 7]);
        s = (u16)(t + d[i]);
    }
    return s;
}

static u16 ref_hash(const volatile u8 *k)
{
    volatile u16 h = 5381u;
    volatile u8 i;

    for (i = 0; i < 4; i++) {
        h = (u16)(h * 33u);
        h = (u16)(h + k[i]);
    }
    return h;
}

static void test_hash(void)
{
    u8 i;
    volatile u16 s = 0;

    for (i = 0; i < 5; i++)
        Assert(hash_key(key + i) == ref_hash(key + i), "hash");
    for (i = 0; i < 5; i++)
        s = (u16)(s * 3u + ref_hash(key + i));
    Assert(hash_all(key, 5) == s, "hash across calls");
}

static void test_keep(void)
{
    static u16 a[8] = { 1, 500, 0xffff, 0x8000, 3, 77, 1234, 9 };
    volatile u16 s = 1, t, x;
    volatile u8 i;
    u16 r = keep_home(a, tab, 8);

    for (i = 0; i < 8; i++) {
        t = (u16)(s * 9u + a[i]);
        x = (u16)(t ^ a[(i + 1) & 7]);
        Assert(tab[i] == x, "stored value");
        s = (u16)(t + x);
    }
    Assert(r == s, "carried value");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Index homes that are never read");
    suite_add_test(test_hash);
    suite_add_test(test_keep);
    return suite_run();
}
