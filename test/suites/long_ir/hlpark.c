/* A word is pushed while DE is loaded from a global, a pair or a widened byte, none of which touch HL:
   the push and the pop go (hl-park-dead). When HL is reused in between they must stay, and the words
   must be right either way. An asm block keeps its own push and pop. hlpark_asm.ok checks the text. */
#include "test.h"

typedef unsigned char u8;
typedef unsigned int u16;

u16 g_w = 0x1234;
u8 g_b = 0xf1;
signed char g_s = -3;
u8 g_tab[8] = { 3, 0x80, 7, 0xff, 1, 0, 0x7f, 9 };
u16 g_words[8] = { 1, 0x100, 0xffff, 0x8000, 3, 77, 1234, 9 };

__attribute__((noinline)) u16 hash4(const u8 *k)
{
    u16 h = 5381u;
    int i;

    for (i = 0; i < 4; i++)
        h = (u16)((h << 5) + h + k[i]);
    return h;
}

__attribute__((noinline)) u16 add_global(u16 *p, u8 n)
{
    u16 s = 0;

    while (n--) {
        s += (u16)(*p * 5u + g_w);
        s ^= (u16)(p[1] * 3u + g_b);
        s += (u16)(*p + g_s);
        p++;
    }
    return s;
}

__attribute__((noinline)) int div_mix(int a, int b)
{
    return (a + 7) / 4 + (b - 9) / 8 + (a - b) / 2;
}

__attribute__((noinline)) u16 reuse(const u16 *a, const u8 *b, u16 i)
{
    return (u16)((a[i] + b[i]) * (a[i + 1] - b[i + 1]) + (a[b[i] & 3] ^ g_w));
}

u16 asm_out;

__attribute__((noinline)) void asm_pair(void)
{
#asm
	ld	hl,4660
	ld	bc,1
	push	hl
	ld	a,(_g_b)
	cpl
	ld	d,b
	ld	e,c
	pop	hl
	add	hl,de
	ld	(_asm_out),hl
#endasm
}

static void test_values(void)
{
    volatile u16 h = 5381u, s = 0;
    volatile u8 i;
    volatile int a, b;

    for (i = 0; i < 4; i++) { h = (u16)(h * 33u); h = (u16)(h + g_tab[i]); }
    Assert(hash4(g_tab) == h, "hash");

    for (i = 0; i < 7; i++) {
        h = (u16)(g_words[i] * 5u); h = (u16)(h + g_w); s = (u16)(s + h);
        h = (u16)(g_words[i + 1] * 3u); h = (u16)(h + g_b); s = (u16)(s ^ h);
        h = (u16)(g_words[i] - 3u); s = (u16)(s + h);
    }
    Assert(add_global(g_words, 7) == s, "global operands");

    for (a = -20; a < 20; a += 3)
        for (b = -30; b < 30; b += 7) {
            volatile int x = a + 7, y = b - 9, z = a - b;
            volatile int q = x < 0 ? -((-x) / 4) : x / 4;
            volatile int r = y < 0 ? -((-y) / 8) : y / 8;
            volatile int t = z < 0 ? -((-z) / 2) : z / 2;
            Assert(div_mix(a, b) == q + r + t, "signed division");
        }

    for (i = 0; i < 7; i++) {
        volatile u16 x = g_words[i], y = g_words[i + 1], z = g_words[g_tab[i] & 3];
        x = (u16)(x + g_tab[i]); y = (u16)(y - g_tab[i + 1]);
        x = (u16)(x * y); z = (u16)(z ^ g_w);
        Assert(reuse(g_words, g_tab, i) == (u16)(x + z), "HL reused");
    }
    asm_pair();
    Assert(asm_out == 4661u, "asm");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Pushed words HL still holds");
    suite_add_test(test_values);
    return suite_run();
}
