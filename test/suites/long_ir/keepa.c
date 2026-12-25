/* A byte in A is kept, not stored and reloaded, across code that only changes HL (keep-a), and is
   not trusted after A or the value has changed: by inline asm, by a new value made in HL, by a step
   of the byte itself, or on the other path of a branch. keepa_asm.ok checks `unpack` on z80. */
#include "test.h"

typedef unsigned char u8;

static u8 out[64], in[16];
static u8 *gp;

/* the byte is computed in A, then a pointer in memory is stepped */
__attribute__((noinline)) u8 *unpack(u8 *d, const u8 *s, int n)
{
    int x;
    for (x = 0; x < n; x++) {
        *d++ = (*s >> 6) & 3;
        *d++ = (*s >> 4) & 3;
        *d++ = (*s >> 2) & 3;
        *d++ = *s++ & 3;
    }
    return d;
}

/* the same byte is used again after the store, and through a global pointer */
__attribute__((noinline)) unsigned int twice(u8 *d, u8 c, int n)
{
    unsigned int s = 0;
    while (n--) { u8 t = (c ^ 0x5a) + 3; *d++ = t; *gp++ = t; s += t; c = t; }
    return s;
}

/* the byte changes after it was in A */
__attribute__((noinline)) unsigned int redefine(u8 *d, u8 a, int k)
{
    u8 t = a ^ 0x33, old = t;
    unsigned int w;
    *d++ = t;
    w = k * 5 + t;
    t = (u8)w;
    *d++ = t;
    t++;
    *d++ = t;
    *d++ = t--;
    *d = t;
    return old * 256u + t;
}

__attribute__((noinline)) u8 step_index(u8 *d, u8 i)
{
    d[i++] = i;
    d[i++] = i;
    d[i--] = 7;
    return i;
}

__attribute__((noinline)) u8 across_asm(u8 *d, u8 a)
{
    u8 t = a + 9;
    *d++ = t;
#asm
    ld a,0x77
#endasm
    *d = t;
    return t;
}

__attribute__((noinline)) u8 branch(u8 *d, u8 a, int k)
{
    u8 t = a & 0x7f;
    *d++ = t;
    if (k > 3) { t = (u8)(k + 1); d++; }
    *d = t;
    return t;
}

static u8 calls;
__attribute__((noinline)) u8 bump(u8 v) { calls += v; return v ^ 0xff; }
__attribute__((noinline)) unsigned int across_call(u8 *d, u8 a)
{
    u8 t = a * 3;
    u8 r;
    *d++ = t;
    r = bump(t);
    *d++ = t;
    *d = r;
    return t + r;
}

/* signed bytes and bytes widened around address arithmetic */
__attribute__((noinline)) int table(signed char *d, const signed char *t, u8 i)
{
    signed char v = t[i] - 5;
    d[i + 2] = v;
    d[i + 3] = -v;
    return v + d[i + 2] + t[(u8)(i + 1)];
}

static void test_store(void)
{
    volatile u8 i;
    for (i = 0; i < 16; i++) in[i] = (u8)(i * 37 + 11);
    Assert(unpack(out, in, 16) == out + 64, "end pointer");
    for (i = 0; i < 64; i++) if (out[i] != ((in[i >> 2] >> (6 - 2 * (i & 3))) & 3)) break;
    Assert(i == 64, "unpacked");
    gp = out + 32;
    Assert(twice(out, 0x10, 6) == 293u, "sum");
    for (i = 0; i < 6; i++) if (out[i] != out[32 + i]) break;
    Assert(i == 6 && out[5] == 22, "two pointers");
}

static void test_change(void)
{
    static const signed char t[] = { 1, -100, 127, 4 };
    Assert(redefine(out, 0x41, 1000) == 29434u, "redefined");
    Assert(out[0] == 0x72 && out[1] == 0xfa && out[2] == 0xfb && out[3] == 0xfb && out[4] == 0xfa, "redefined bytes");
    Assert(step_index(out, 3) == 4 && out[3] == 4 && out[4] == 5 && out[5] == 7, "index");
    Assert(across_asm(out, 0x20) == 0x29 && out[0] == 0x29 && out[1] == 0x29, "asm");
    Assert(branch(out, 0x9c, 9) == 10 && out[0] == 0x1c && out[2] == 10, "branch taken");
    Assert(branch(out, 0x9c, 1) == 0x1c && out[1] == 0x1c, "branch not taken");
    calls = 0;
    Assert(across_call(out, 0x15) == 0xff && calls == 0x3f, "call");
    Assert(out[0] == 0x3f && out[1] == 0x3f && out[2] == 0xc0, "call bytes");
    Assert(table((signed char *)out, t, 1) == -83, "signed");
    Assert(out[3] == (u8)-105 && out[4] == 105, "signed bytes");
}

int main(void)
{
    suite_setup("A byte kept in A over HL work");
    suite_add_test(test_store);
    suite_add_test(test_change);
    return suite_run();
}
