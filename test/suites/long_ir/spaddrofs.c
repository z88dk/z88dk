/* Constant field and element offsets from a local whose address is taken. The offset used to be
   stepped on after the stack address was formed (`ld hl,2; add hl,sp; inc hl` or
   `ld de,4; add hl,de`); it is now part of the first load. spaddrofs_asm.ok checks the text. */
#include "test.h"

typedef unsigned char u8;

struct state {
    u8 (*input)(void);
    u8 escape;
    u8 left;
    u8 buffer;
    u8 pad[9];
    unsigned int word;
};

static const u8 *in;

static u8 readb(void) { return *in++; }

static inline u8 step(struct state *s)
{
    u8 next;

    if (s->left == 0) {
        next = s->input();
        if (next != s->escape)
            return next;
        s->left = s->input();
        s->buffer = s->input();
    }
    s->left--;
    return s->buffer;
}

static void kernel(u8 *dst, const u8 *src, unsigned int n)
{
    struct state st;
    unsigned int i;

    in = src + 1;
    st.input = readb;
    st.escape = src[0];
    st.left = 0;
    st.buffer = 0;
    st.pad[8] = 0x5a;
    st.word = 0x1234;
    for (i = 0; i < n; i++)
        dst[i] = step(&st);
    dst[n] = st.pad[8];
    dst[n + 1] = (u8)st.word;
    dst[n + 2] = (u8)(st.word >> 8);
}

static const u8 src[] = { 0xee, 1, 2, 0xee, 3, 7, 4 };
static u8 dst[12];

static void test_spaddrofs(void)
{
    static const u8 want[] = { 1, 2, 7, 7, 7, 4, 0x5a, 0x34, 0x12 };
    u8 i;

    kernel(dst, src, 6);
    for (i = 0; i < sizeof want; i++)
        Assert(dst[i] == want[i], "decoded byte");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Constant offsets from a stack address");
    suite_add_test(test_spaddrofs);
    return suite_run();
}
