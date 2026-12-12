/* The CSE-by-alias pick (cse-alias-pick) runs the whole lowering pipeline for both
 * candidates, with and without CSE of the repeated table loads, and keeps one. A
 * bytecode interpreter whose cases index two const tables and a local register file
 * by the same pc is where the two differ most (the register file is the pointer
 * work DE re-arbitration moves into IY). Whichever is kept, the answer must be the
 * same.
 */
#include "test.h"

#define NI __attribute__((noinline))

enum { OP_LDI, OP_ADDI, OP_SUBI, OP_ADDR, OP_JNZ, OP_HALT };
static const unsigned char code[8] =
    { OP_LDI, OP_LDI, OP_LDI, OP_ADDR, OP_ADDI, OP_SUBI, OP_JNZ, OP_HALT };
static const int a1[8] = { 0, 1, 2, 1, 1, 0, 0, 0 };
static const int a2[8] = { 50, 0, 7, 2, 3, 1, 3, 0 };
static volatile unsigned char zero;

NI static unsigned int vm_run(void)
{
    unsigned int r[8];
    int pc = 0, i;
    for (i = 0; i < 8; i++) r[i] = zero;
    for (;;) {
        switch (code[pc]) {
        case OP_LDI:  r[a1[pc]] = (unsigned int)a2[pc]; pc++; break;
        case OP_ADDI: r[a1[pc]] = (r[a1[pc]] + (unsigned int)a2[pc]) & 0xffffu; pc++; break;
        case OP_SUBI: r[a1[pc]] = (r[a1[pc]] - (unsigned int)a2[pc]) & 0xffffu; pc++; break;
        case OP_ADDR: r[a1[pc]] = (r[a1[pc]] + r[a2[pc]]) & 0xffffu; pc++; break;
        case OP_JNZ:  if (r[a1[pc]]) pc = a2[pc]; else pc++; break;
        case OP_HALT: return r[1] & 0xffffu;
        }
    }
}

static void test_aliaspick(void)
{
    unsigned int n = 50, acc = 0, exp = 0, i;
    /* r1 += 7 + 3 per trip, r0 counts down from 50 */
    for (i = 0; i < n; i++) exp += 10;
    for (i = 0; i < 3; i++) acc += vm_run();
    Assert(acc == 3u * exp, "interpreter result is the same whichever render is kept");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("CSE alias pick");
    suite_add_test(test_aliaspick);
    return suite_run();
}
