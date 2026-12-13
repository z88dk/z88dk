/* [slot0-adjacent] Offset 0 (the `pop hl; push hl` slot in sp mode) goes to the
   word with the most slot accesses. A call's result arrives in HL, and the op
   right after the call reads its first operand from there, so that read is not
   counted. lexbench's lex() tests the class from classify() straight after the
   call and in the arms of an if-chain, and reads the buffer pointer on every
   trip: the pointer gets offset 0. The asm check in the Makefile looks for
   `pop hl; push hl; ld a,(hl)` before the call.
 */
#include "test.h"

#define BUF   480
#define REPS  2

static unsigned char src[BUF];
/* class: 0 = whitespace, 1 = alpha, 2 = digit, 3 = punctuation. */
static int classify(unsigned char c)
{
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r') return 0;
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_') return 1;
    if (c >= '0' && c <= '9') return 2;
    return 3;
}

static unsigned int lex(void)
{
    unsigned int toks = 0, chk = 0;
    int run_cls = -1;                 /* class of the run in progress, -1 = none */
    unsigned int run_len = 0;
    int i;
    for (i = 0; i < BUF; i++) {
        int cls = classify(src[i]);
        if (cls == 1 || cls == 2) {           /* alpha/digit: extend or start a run */
            if (cls == run_cls) { run_len++; continue; }
            if (run_cls >= 0) {               /* flush the previous run */
                toks++;
                chk = (unsigned int)((chk + (unsigned int)run_cls * 31u + run_len) & 0xffffu);
            }
            run_cls = cls; run_len = 1;
            continue;
        }
        if (run_cls >= 0) {                   /* ws/punct ends any run */
            toks++;
            chk = (unsigned int)((chk + (unsigned int)run_cls * 31u + run_len) & 0xffffu);
            run_cls = -1; run_len = 0;
        }
        if (cls == 3) {                       /* punctuation is its own token */
            toks++;
            chk = (unsigned int)((chk + src[i]) & 0xffffu);
        }
    }
    if (run_cls >= 0) {
        toks++;
        chk = (unsigned int)((chk + (unsigned int)run_cls * 31u + run_len) & 0xffffu);
    }
    return (unsigned int)((chk * 7u + toks) & 0xffffu);
}

static unsigned int lex_compute(void)
{
    unsigned int chk = 0, seed = 0x1234u;
    int r, i;
    for (i = 0; i < BUF; i++) {
        seed = (unsigned int)((seed * 25173u + 13849u) & 0xffffu);
        src[i] = (unsigned char)(0x20u + (seed % 95u));
    }
    for (r = 0; r < REPS; r++)
        chk = (unsigned int)((chk + lex()) & 0xffffu);
    return chk & 0xffffu;
}

static void test_lex(void)
{
    Assert(lex_compute() == 44346u, "lexer checksum");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("offset 0 for the pointer read every trip");
    suite_add_test(test_lex);
    return suite_run();
}
