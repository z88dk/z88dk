/* [bb-order] The lowerer carries HL into a block only when every predecessor is
   already lowered, and it lowers in block-id order. classify()'s digit test comes
   before the blocks that lead to it, so it used to start cold and re-read its
   argument from the stack slot (`ld hl,0; add hl,sp; ld a,(hl)`), which also forced
   the `push`/`pop` pair around the whole function. ir_opt_bb_order renumbers the
   blocks so each follows its forward predecessors, and the lowerer keeps the new
   order when its tick estimate is at least 5% faster. The asm check in the Makefile
   looks for the stack read to be gone on z80.
 */
#include "test.h"

static unsigned char src[512];

/* class: 0 = whitespace, 1 = alpha, 2 = digit, 3 = punctuation. */
static int classify(unsigned char c)
{
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r') return 0;
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_') return 1;
    if (c >= '0' && c <= '9') return 2;
    return 3;
}

static void test_bborder(void)
{
    unsigned int i, sum = 0, h[4];
    for (i = 0; i < 4; i++) h[i] = 0;
    for (i = 0; i < 512; i++) src[i] = (unsigned char)(i * 7u + (i >> 3));
    for (i = 0; i < 512; i++) { int k = classify(src[i]); h[k]++; sum += (unsigned int)k * (i + 1u); }
    Assert(classify(' ') == 0 && classify('_') == 1 && classify('7') == 2 && classify('+') == 3, "classes");
    Assert(h[0] == 8u && h[1] == 104u && h[2] == 21u && h[3] == 379u, "histogram");
    Assert(sum == 2522u, "weighted sum");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Block order for HL carry");
    suite_add_test(test_bborder);
    return suite_run();
}
