/* long-zx-fold reads the bytes of a zero-extended word where the word lives in the
   frame. v1 is a constant whose slot was taken away after the fold was chosen, so
   the or read a byte below the frame (z180 and ez80 with a frame pointer). */
#include "test.h"

#define NI __attribute__((noinline))

static unsigned char gx = 2;
static unsigned int seq;
static NI unsigned char get8(void) { return gx; }
static NI void note(unsigned int x) { seq = seq * 31 + x; }

static NI unsigned int masked(void)
{
    unsigned char v0 = 15, v2 = 15;
    unsigned int v1 = 256, v3 = get8();
    {
        unsigned long ml[2][4] = {{100000UL, 2, 4294967295UL, 4}, {250, 70000UL}};

        ml[0][0] = (v2 != v0) ? (unsigned long)v3 : 65536UL;
        ml[0][0] += (v2 <= v0) ? 65535UL : (unsigned long)v3;
        **ml &= (unsigned long)v0 | (unsigned long)v1;
        note((unsigned int)ml[0][0] + (unsigned int)(ml[0][0] >> 16) * 3
             + (unsigned int)ml[0][1] * 5 + (unsigned int)(ml[1][3] >> 8));
    }
    return v2 + v0;
}

void test_constant_word(void)
{
    seq = 0;
    Assert(masked() == 30, "result");
    Assert(seq == 281, "mask of two zero-extended constants");
}

int main(int argc, char *argv[])
{
    suite_setup("long-zx-fold of a constant");
    suite_add_test(test_constant_word);
    return suite_run();
}
