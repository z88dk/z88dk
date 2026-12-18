/* A store after a loop must use the destination, not the pointer the loop
 * walked. The loop leaves that pointer at src+n. dst is a read-only param
 * whose only uses are the stores, so its register home used to cover the
 * same range as the walker. Both result bytes are checked: the low byte is
 * the offset-0 store, the high byte the following one. A break leaves by a
 * different block and must store to dst as well. Prefill shows a missed store.
 * The do-while and reseated-dst variants reach the same stores by other
 * exits; the reseated dst is a written param, so it cannot be treated as
 * read-only.
 */
#include "test.h"

static void word_div(unsigned char *dst, volatile unsigned char *src, unsigned int n)
{
    unsigned int i;
    unsigned int acc;
    unsigned int divs;

    acc = 1;
    for (i = 0; i < n; i++) {
        divs = (unsigned int)(src[i] & 15) + 1;
        acc = (unsigned int)((acc + src[i]) & 0xFFFF);
        acc = acc / divs;
    }
    dst[0] = (unsigned char)acc;
    dst[1] = (unsigned char)(acc >> 8);
}

static void word_div_break(unsigned char *dst, volatile unsigned char *src, unsigned int n)
{
    unsigned int i;
    unsigned int acc;
    unsigned int divs;

    acc = 1;
    for (i = 0; i < n; i++) {
        if (src[i] == 0)
            break;
        divs = (unsigned int)(src[i] & 15) + 1;
        acc = (unsigned int)((acc + src[i]) & 0xFFFF);
        acc = acc / divs;
    }
    dst[0] = (unsigned char)acc;
    dst[1] = (unsigned char)(acc >> 8);
}

static void word_div_do(unsigned char *dst, volatile unsigned char *src, unsigned int n)
{
    unsigned int i;
    unsigned int acc;

    acc = 1;
    i = 0;
    if (n) {
        do {
            acc = (unsigned int)((acc + src[i]) / ((src[i] & 15) + 1));
            i++;
        } while (i < n);
    }
    dst[0] = (unsigned char)acc;
    dst[1] = (unsigned char)(acc >> 8);
}

static void word_div_seat(unsigned char *dst, volatile unsigned char *src, unsigned int n)
{
    unsigned int i;
    unsigned int acc;

    acc = 1;
    for (i = 0; i < n; i++)
        acc = (unsigned int)((acc + src[i]) / ((src[i] & 15) + 1));
    dst = dst + 1;
    dst[0] = (unsigned char)acc;
    dst[1] = (unsigned char)(acc >> 8);
}

static void run(void)
{
    volatile unsigned char grow[] = { 240, 240 };
    volatile unsigned char more[] = { 240, 240, 15, 1 };
    volatile unsigned char early[] = { 240, 0, 240 };
    unsigned char dst[3];
    unsigned char extra;

    extra = 0x5A;
    dst[0] = 0xC7;
    dst[1] = 0xC8;
    word_div(dst, grow, 0);
    Assert(dst[0] == 1 && dst[1] == 0, "no iteration still stores the initial word");
    Assert(extra == 0x5A, "store stays inside dst");

    dst[0] = 0xC7;
    dst[1] = 0xC8;
    word_div(dst, grow, 2);
    /* (1+240)/1 = 241; (241+240)/1 = 481. */
    Assert(dst[0] == 225 && dst[1] == 1, "fall-through exit stores both bytes at dst");

    dst[0] = 0xC7;
    dst[1] = 0xC8;
    word_div(dst, more, 4);
    /* 481, then (481+15)/16 = 31, then (31+1)/2 = 16. */
    Assert(dst[0] == 16 && dst[1] == 0, "division exit stores the folded word");

    dst[0] = 0xC7;
    dst[1] = 0xC8;
    word_div_break(dst, early, 3);
    /* First byte only: (1+240)/1 = 241, then break. */
    Assert(dst[0] == 241 && dst[1] == 0, "break exit stores at dst");

    dst[0] = 0xC7;
    dst[1] = 0xC8;
    word_div_do(dst, more, 4);
    /* 481, then (481+15)/16 = 31, then (31+1)/2 = 16. */
    Assert(dst[0] == 16 && dst[1] == 0, "do-while exit stores at dst");

    dst[0] = 0xC7;
    dst[1] = 0xC8;
    word_div_seat(dst, more, 4);
    /* Reseated by one: dst[0] keeps its prefill, the word lands at dst+1. */
    Assert(dst[0] == 0xC7 && dst[1] == 16, "reseated dst stores follow the new pointer");
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    suite_setup("Exit-block destination");
    suite_add_test(run);
    return suite_run();
}
