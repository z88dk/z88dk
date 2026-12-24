/* A constant-count memcpy or memset is inline, not a call: a value read before
   it must not be read again after it, or the other way round, and a store it
   reads must not be dropped. */
#include "test.h"
#include <string.h>

typedef unsigned char u8;
typedef unsigned int u16;

static u8 a[20], b[20], d[20];
static u16 w[8];

__attribute__((noinline)) u16 reread(u8 *p, const u8 *q) { u8 x = p[0]; memcpy(p, q, 16); return x * 16 + p[0]; }
__attribute__((noinline)) u16 reread_set(u8 *p) { u8 x = p[2]; memset(p, 3, 16); return x * 16 + p[2]; }
__attribute__((noinline)) void store_before(u8 *p, u8 *q) { q[0] = 5; memcpy(p, q, 16); q[0] = 6; }
__attribute__((noinline)) void store_after(u8 *p, const u8 *q) { p[1] = 9; memcpy(p, q, 16); p[1] = 9; }
__attribute__((noinline)) u8 read_before(u8 k) { u8 x = d[3]; memset(d, 0, 16); return x + k; }
__attribute__((noinline)) u16 pack(u8 *p) { u16 x = (u16)p[1] << 8; memset(p, 0, 16); return x | p[0]; }
__attribute__((noinline)) u16 word(u16 k) { u16 x = w[1]; memset(w, 0, 16); return x + k + w[1]; }
__attribute__((noinline)) int compare(u8 *p, u8 *q) { u8 x = p[0]; memcpy(p, q, 16); if (x == q[0]) return 1; return 2; }
__attribute__((noinline)) u16 zeroed(u8 k) { u8 t[12] = {0}; t[k] = 4; return t[k] + t[k + 1]; }
__attribute__((noinline)) char *find(char *s) { char *r; s[0] = 'x'; r = strchr(s, 'x'); s[0] = 'y'; return r; }
__attribute__((noinline)) u8 copied(char *p, char *s) { u8 x = p[0]; s[0] = 'q'; strcpy(p, s); s[0] = 'r'; return x + p[0]; }

static void fill(void)
{
    int i;
    for (i = 0; i < 20; i++) { a[i] = 2 + i; b[i] = 50 + i; d[i] = 40 + i; }
    for (i = 0; i < 8; i++) w[i] = 1000 + i;
}

static void test_block_ops(void)
{
    char s[4], t[4];

    fill();
    Assert(reread(a, b) == 2 * 16 + 50, "read, memcpy, read");
    fill();
    Assert(reread_set(a) == 4 * 16 + 3, "read, memset, read");
    fill();
    store_before(a, b);
    Assert(a[0] == 5 && b[0] == 6, "store, memcpy from it, store");
    fill();
    store_after(a, b);
    Assert(a[1] == 9 && a[2] == 52, "store, memcpy over it, store");
    fill();
    Assert(read_before(5) == 48 && d[3] == 0, "read before memset");
    fill();
    Assert(pack(a) == 3 << 8, "bytes packed across memset");
    Assert(word(7) == 1008, "word read before memset");
    fill();
    Assert(compare(a, b) == 2, "compare across memcpy");
    Assert(zeroed(3) == 4, "zeroed local");
    s[0] = 'a'; s[1] = 0;
    Assert(find(s) == s && s[0] == 'y', "store, strchr, store");
    t[0] = 1; t[1] = 0;
    Assert(copied(t, s) == (u8)(1 + 'q') && t[0] == 'q', "store, strcpy, store");
}

/* The word pushed is the frame's top slot, written through (ix+d) before it is
   read back: that `pop hl` is a load (hl-park-dead). */
static unsigned long gl;
__attribute__((noinline)) unsigned long ext(unsigned long v) { gl ^= v; return v + gl; }
__attribute__((noinline)) unsigned long slot_loop(u16 x, u16 y, u8 c)
{
    unsigned long p = x * 3UL + y, q = p ^ 0x5a5a1234UL, l = 1;
    u16 k = y, j = 3;
    u8 e = c ^ 7, i;
    for (i = 0; i < 3; i++) { p = (p >> 1) + p; q = ext(p); }
    return p + q * 3 + l + x + y * 5 + k + c + e + j;
}

static void test_top_slot(void)
{
    gl = 7;
    Assert(slot_loop(1234, 56789U, 17) == 0xef3d4UL, "top slot changed through ix");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("block operations and memory");
    suite_add_test(test_block_ops);
    suite_add_test(test_top_slot);
    return suite_run();
}
