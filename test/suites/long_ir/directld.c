/* Loads and stores that go straight to the register that wants them.
 *
 *  fill_const    a constant byte stored through a walking pointer
 *  fill_zero     the same with zero
 *  widen_slot    a byte local widened into a word subtract (`31 - i`)
 *  bubble        a swapped compare of two array words, then a word swap
 *  sum_words     a pointer loop against a symbol bound
 *  sum_bytes     the same over bytes, the bound a constant offset
 *  swap_ptrs     a word stored through a pointer held in a slot
 *  hop_loop      an inner loop entered by a jump over the exit block
 */
#include "test.h"

#define FILL_CONST 11520
#define FILL_ZERO 0
#define WIDEN 75
#define BUBBLE 1725
#define SUM_WORDS 2040
#define SUM_BYTES 980
#define SWAP_PTRS 5
#define HOP_LOOP 175

static unsigned char bytes[64];
static short words[16];
static volatile int sink;

static int fill_const(void)
{
    int s = 0;
    for (int i = 0; i < 64; i++) bytes[i] = 0;
    for (unsigned char *p = bytes; p < bytes + 64; p++) *p = 0xb4;
    for (int i = 0; i < 64; i++) s += bytes[i] == 0xb4 ? 180 : 0;
    return s;
}

static int fill_zero(void)
{
    int s = 0;
    for (int i = 0; i < 64; i++) bytes[i] = 0xff;
    for (unsigned char *p = bytes; p < bytes + 64; p++) *p = 0;
    for (int i = 0; i < 64; i++) s += bytes[i];
    return s;
}

static int widen_slot(unsigned char n)
{
    int r = 0;
    unsigned char i = n;
    for (int k = 0; k < 3; k++) {
        r += 31 - i;
        i++;
        sink = i;
    }
    return r;
}

static void load_words(void)
{
    unsigned short seed = 12345;
    for (int i = 0; i < 16; i++) {
        seed = (unsigned short)(seed * 25173u + 13849u);
        words[i] = (short)(seed >> 4);
    }
}

static int bubble(void)
{
    load_words();
    for (int i = 0; i < 15; i++)
        for (int j = 0; j < 15 - i; j++)
            if (words[j] > words[j + 1]) {
                short t = words[j];
                words[j] = words[j + 1];
                words[j + 1] = t;
            }
    return (int)(words[0] ^ words[7] ^ words[15]);
}

static int sum_words(void)
{
    int s = 0;
    for (int i = 0; i < 16; i++) words[i] = i * 17;
    for (short *p = words; p < words + 16; p++) s += *p;
    return s;
}

static int sum_bytes(void)
{
    int s = 0;
    for (int i = 0; i < 64; i++) bytes[i] = (unsigned char)(i + 1);
    for (unsigned char *p = bytes + 4; p < bytes + 44; p++) s += *p;
    return s - 0;
}

static int swap_ptrs(void)
{
    int a = 5, b = 9;
    int *p = &a, *q = &b;
    int t = *p;
    *p = *q;
    *q = t;
    sink = a;
    return b;
}

static int hop_loop(void)
{
    int s = 0;
    for (int i = 0; i < 5; i++) {
        int j = 0;
        while (j < 7) { s += j + i; j++; }
        if (s > 10000) return -1;
    }
    return s;
}

static void check(void)
{
    assertEqual(fill_const(), FILL_CONST);
    assertEqual(fill_zero(), FILL_ZERO);
    assertEqual(widen_slot(5), WIDEN);
    assertEqual(bubble(), BUBBLE);
    assertEqual(sum_words(), SUM_WORDS);
    assertEqual(sum_bytes(), SUM_BYTES);
    assertEqual(swap_ptrs(), SWAP_PTRS);
    assertEqual(hop_loop(), HOP_LOOP);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("direct loads and stores");
    suite_add_test(check);
    return suite_run();
}
