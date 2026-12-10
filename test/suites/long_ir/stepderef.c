/* A pre/post step through a dereferenced pointer expression, `(*X)++`, where X
 * is not a bare local. ir_build kept an Op* to the load across the emits for the
 * add and the store; those emits can move the block's op array, so the store
 * read the load's element kind from freed memory. Linux crashed in puff.c from
 * z80-bench; macOS read the stale copy and got away with it.
 *
 * This pins the values of the shapes that reach that path. It cannot fail on macOS
 * before the fix: the stale read only crashes where freed memory is unmapped
 * (musl on Linux), so the crash itself was checked in the z88dk Linux image.
 */
#include "test.h"

struct cur { unsigned char *bp; unsigned int *wp; long *lp; };

struct huff { short count[16]; short symbol[8]; };

/* puff.c construct: step an element picked by an index read through a pointer */
void tally(struct huff *h, const short *length, int n)
{
    int symbol;
    for (symbol = 0; symbol < n; symbol++)
        (h->count[length[symbol]])++;
}

static unsigned char bytes[4] = { 10, 20, 30, 40 };
static unsigned int words[4] = { 1000, 2000, 3000, 4000 };
static long longs[2] = { 100000L, 200000L };
static unsigned char *bptrs[2];
static unsigned int *wptrs[2];

unsigned char post_byte(struct cur *c) { return (*c->bp)++; }
unsigned char pre_byte(struct cur *c) { return ++(*c->bp); }
unsigned int post_word(struct cur *c) { return (*c->wp)++; }
unsigned int pre_word(struct cur *c) { return ++(*c->wp); }
long post_long(struct cur *c) { return (*c->lp)++; }
unsigned char dec_byte_idx(int i) { return --(*bptrs[i]); }
unsigned int inc_word_idx(int i) { return (*wptrs[i])++; }

static void test_stepderef(void)
{
    struct cur c;
    c.bp = &bytes[0]; c.wp = &words[0]; c.lp = &longs[0];
    bptrs[0] = &bytes[1]; bptrs[1] = &bytes[2];
    wptrs[0] = &words[1]; wptrs[1] = &words[2];

    assertEqual(post_byte(&c), 10);
    assertEqual(bytes[0], 11);
    assertEqual(pre_byte(&c), 12);
    assertEqual(bytes[0], 12);
    assertEqual(post_word(&c), 1000);
    assertEqual(words[0], 1001);
    assertEqual(pre_word(&c), 1002);
    assertEqual(post_long(&c) == 100000L, 1);
    assertEqual(longs[0] == 100001L, 1);
    assertEqual(dec_byte_idx(1), 29);
    assertEqual(bytes[2], 29);
    assertEqual(inc_word_idx(0), 2000);
    assertEqual(words[1], 2001);
}

static void test_tally(void)
{
    struct huff h;
    short len[6] = { 3, 1, 3, 3, 0, 1 };
    int i;
    for (i = 0; i < 16; i++) h.count[i] = 0;
    tally(&h, len, 6);
    assertEqual(h.count[0], 1);
    assertEqual(h.count[1], 2);
    assertEqual(h.count[2], 0);
    assertEqual(h.count[3], 3);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("step through a dereferenced pointer expression");
    suite_add_test(test_stepderef);
    suite_add_test(test_tally);
    return suite_run();
}
