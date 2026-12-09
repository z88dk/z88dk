/* [switch-table-speed] CoreMark's state switch: seven cases over the values 0, 2..7. An indexed
   table is one byte bigger than `call l_case` plus its table, but dispatches in about 100 T
   against l_case's 83 T for every entry it scans past. Unless --opt-code-size is given the
   table is taken. The results are checked either way; the Makefile counts what was emitted. */
#include "test.h"

#define NI __attribute__((noinline))

NI static int state(int s)
{
    switch (s) {
    case 0: return 10;
    case 2: return 12;
    case 3: return 13;
    case 4: return 14;
    case 5: return 15;
    case 6: return 16;
    case 7: return 17;
    }
    return -1;
}

static void test_switchspeed(void)
{
    static const int probes[] = { -32767, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 255, 256, 32767 };
    unsigned i;

    for (i = 0; i < sizeof probes / sizeof probes[0]; i++) {
        int v = probes[i];
        int want = (v == 0 || (v >= 2 && v <= 7)) ? 10 + v : -1;
        Assert(state(v) == want, "state switch");
    }
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Seven-case state switch");
    suite_add_test(test_switchspeed);
    return suite_run();
}
