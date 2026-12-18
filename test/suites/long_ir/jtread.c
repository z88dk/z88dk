/* Jump-table arms must not inherit HL from the dispatch block.
 *
 * A dense `switch (op & 7)` is `jp (hl)`. HL held the address of a local
 * before the index sequence, and each arm reads the neighbouring local.
 * The bounds-check edge (the default, when it is not also a table hole)
 * still has that address; every `jp (hl)` target does not. Case 1 adds the
 * original byte, not the masked index. The hole switch leaves case 3 out,
 * so the default is reached both by `jp nc` and by a table entry.
 *
 * The word switch is the same residency rule on the word `jp (hl)` path.
 *
 * The sparse int switch takes the l_case helper on z80. Its loop bound is
 * homed in IX (read only by the header compare, in IX itself) and the byte
 * it reads took the IXL half-home: residency windows defined by first/last
 * IR use missed the bound across the body, so each iteration overwrote the
 * bound's low byte and the loop exited after the first byte.
 */
#include "test.h"

static void switch_op(unsigned char *dst, volatile unsigned char *src, unsigned int n)
{
    unsigned int i;
    unsigned char acc;
    unsigned char op;

    acc = 0;
    for (i = 0; i < n; i++) {
        op = src[i];
        switch (op & 7) {
        case 0: acc = (unsigned char)(acc + 1); break;
        case 1: acc = (unsigned char)(acc + op); break;
        case 2: acc ^= 0x5A; break;
        case 3: acc = (unsigned char)(acc << 1); break;
        case 4: acc = (unsigned char)(acc - 7); break;
        case 5: acc |= 0x01; break;
        case 6: acc &= 0xF0; break;
        default: acc = (unsigned char)(acc + 3); break;
        }
    }
    dst[0] = acc;
}

static void switch_hole(unsigned char *dst, volatile unsigned char *src, unsigned int n)
{
    unsigned int i;
    unsigned char acc;
    unsigned char op;

    acc = 0;
    for (i = 0; i < n; i++) {
        op = src[i];
        switch (op & 7) {
        case 0: acc = (unsigned char)(acc + 1); break;
        case 1: acc = (unsigned char)(acc + op); break;
        case 2: acc ^= 0x5A; break;
        case 4: acc = (unsigned char)(acc - 7); break;
        case 5: acc |= 0x01; break;
        case 6: acc &= 0xF0; break;
        default: acc = (unsigned char)(acc + 3); break;
        }
    }
    dst[0] = acc;
}

static int word_fold(int sel, int acc)
{
    switch (sel) {
    case 10: acc = acc + 1; break;
    case 11: acc = acc + sel; break;
    case 12: acc = acc ^ 0x5A; break;
    case 13: acc = acc << 1; break;
    case 14: acc = acc - 7; break;
    case 15: acc = acc | 1; break;
    case 16: acc = acc & 0xF0; break;
    default: acc = acc + 3; break;
    }
    return acc;
}

static void switch_sparse(unsigned char *dst, volatile unsigned char *src, unsigned int n)
{
    unsigned int i;
    unsigned char acc;
    unsigned char op;
    int accw;

    acc = 0;
    accw = 0;
    for (i = 0; i < n; i++) {
        op = src[i];
        switch ((int)op) {
        case 0: acc = (unsigned char)(acc + 1); break;
        case 40: acc = (unsigned char)(acc + op); break;
        case 80: acc = (unsigned char)(acc ^ 0x5A); break;
        case 120: acc = (unsigned char)(acc << 1); break;
        case 160: accw = accw + (int)op; break;
        case 200: acc = (unsigned char)(acc - 7); break;
        case 240: acc = (unsigned char)(acc | 1); break;
        default: acc = (unsigned char)(acc + 3); break;
        }
    }
    dst[0] = acc;
    dst[1] = (unsigned char)accw;
    dst[2] = (unsigned char)(accw >> 8);
}

static void run(void)
{
    volatile unsigned char seq[] = { 0, 1, 2, 3, 4, 5, 6, 7, 9 };
    volatile unsigned char hole[] = { 0, 3, 8, 11 };
    volatile unsigned char sparse[] = { 0, 40, 80, 120, 160, 200, 240, 41, 1, 255, 39 };
    volatile int wsel[] = { 10, 11, 12, 13, 14, 15, 16, 9, 17 };
    unsigned char dst[3];
    unsigned int i;
    int acc;

    dst[0] = 0xC7;
    switch_op(dst, seq, 9);
    Assert(dst[0] == 0xAC, "char jump table reads the neighbouring local");

    dst[0] = 0xC7;
    switch_hole(dst, hole, 4);
    /* 0 → 1; hole 3 → 4; 8 → 5; 11 (case 3) → 8. */
    Assert(dst[0] == 8, "table hole and bounds check share the default arm");

    acc = 0;
    for (i = 0; i < 9; i++)
        acc = word_fold(wsel[i], acc);
    Assert(acc == 166, "word jump table arms keep the accumulator");

    dst[0] = 0xC7;
    dst[1] = 0xC8;
    dst[2] = 0xC9;
    switch_sparse(dst, sparse, sizeof(sparse));
    /* acc: 1, 41, 0x73, 0xE6, 0xE6, 0xDF, 0xDF, 0xE2, 0xE5, 0xE8, 0xEB;
       accw = 160. A bound overwritten by the byte home stops after byte 0. */
    Assert(dst[0] == 0xEB && dst[1] == 160 && dst[2] == 0,
           "sparse switch loop runs every iteration");
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    suite_setup("Jump-table arm residency");
    suite_add_test(run);
    return suite_run();
}
