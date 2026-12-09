/* [nop-drop] The IR_NOPs the passes leave are removed before allocation, so a
   word whose one reader sat behind a NOP rides HL instead of a frame slot.
   `d = stick(k); switch (d)` is the shape found in examples/msx/ex6.c; pick()
   reads the value twice. The run must not change: idxderef's fpcalls_sum is the
   test for the BC-homed sum that nop-drop exposed (home-dst-live).
 */
#include "test.h"

#define NI __attribute__((noinline))

static int xs, ys;
static int tab[8] = { 3, 1, 4, 1, 5, 9, 2, 6 };

NI int stick(int k) { return (k * 5 + 3) & 7; }

NI static void move(int k)
{
    int d = stick(k);
    switch (d) {
    case 0: xs = 0;   ys = 0;   break;
    case 1: xs = 0;   ys = -16; break;
    case 2: xs = 16;  ys = -16; break;
    case 3: xs = 16;  ys = 0;   break;
    case 4: xs = 16;  ys = 16;  break;
    case 5: xs = 0;   ys = 16;  break;
    case 6: xs = -16; ys = 16;  break;
    default: xs = -16; ys = 0;  break;
    }
}

NI static int pick(int k)
{
    int i = stick(k);
    return tab[i] * 7 + i;
}

static void test_move(void)
{
    int k, sx = 0, sy = 0;
    for (k = 0; k < 16; k++) {
        move(k);
        sx += xs;
        sy += ys * (k + 1);
    }
    Assert(sx == 32, "x sum");
    Assert(sy == 320, "y sum");
}

static void test_pick(void)
{
    int k, s = 0;
    for (k = 0; k < 8; k++) s += pick(k);
    Assert(s == 245, "pick sum");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("NOPs dropped before allocation");
    suite_add_test(test_move);
    suite_add_test(test_pick);
    return suite_run();
}
