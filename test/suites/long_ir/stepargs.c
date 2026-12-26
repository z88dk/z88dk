/* A pointer that is stepped where it is used.
     - `while (n--) f("%d", *p++);`: BC was saved before the first argument and restored
       after the call, which undid the step
     - `x = *p++; *p = x;` stored through a copy of p from before the step
     - `(*(&a[1] + 0))++` was refused */
#include "test.h"

typedef unsigned char u8;
#ifndef NI
#define NI __attribute__((noinline))
#endif

u8 m[8], a[3];
unsigned h;

NI void take(int k, int v) { h = h * 7 + v * k; }
NI void take3(int k, int v, int w) { h = h * 7 + v * k + w; }
static void fill(void) { u8 i; for (i = 0; i < 8; i++) m[i] = i + 1; h = 0; }

NI void two(u8 *p, int n) { while (n--) take(2, *p++); }
NI void three(u8 *p, int n) { while (n) { n--; take3(1, *p++, n); } }
NI void index_step(int n) { u8 i = 0; while (n--) take(3, m[i++]); }
NI void down(u8 *p, u8 n) { do { take(1, *p--); } while (--n); }
NI int count_up(int n) { int k = 0; while (n--) take(1, ++k); return k; }

static void test_arguments(void)
{
    fill(); two(m, 4); Assert(h == ((2 * 7 + 4) * 7 + 6) * 7 + 8, "two arguments");
    fill(); three(m, 3); Assert(h == ((1 + 2) * 7 + 2 + 1) * 7 + 3, "three arguments");
    fill(); index_step(3); Assert(h == (3 * 7 + 6) * 7 + 9, "index");
    fill(); down(m + 3, 3); Assert(h == (4 * 7 + 3) * 7 + 2, "downwards");
    fill(); Assert(count_up(3) == 3 && h == (1 * 7 + 2) * 7 + 3, "counter");
}

NI u8 shift_on(u8 n) { u8 x = 0; while (n--) { u8 *q = &m[2]; x = *q++; *q = x; } return x; }
NI u8 shift_back(u8 n) { u8 x = 0; while (n--) { u8 *q = &m[5]; x = *q--; *q = x + 1; } return x; }
NI void ripple(u8 n) { u8 *q = m; while (n--) { u8 x = *q++; *q += x; } }

static void test_store_after_step(void)
{
    fill(); Assert(shift_on(3) == 3 && m[2] == 3 && m[3] == 3 && m[4] == 5, "forwards");
    fill(); Assert(shift_back(2) == 6 && m[4] == 7 && m[5] == 6, "backwards");
    fill(); ripple(4); Assert(m[1] == 3 && m[2] == 6 && m[3] == 10 && m[4] == 15 && m[5] == 6, "in a loop");
}

static void test_forms(void)
{
    a[0] = 1; a[1] = 2; a[2] = 3;
    (*(&a[1] + 0))++; --*(&a[2] + 0);
    Assert(a[0] == 1 && a[1] == 3 && a[2] == 2, "step of an address sum");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Pointers stepped where they are used");
    suite_add_test(test_arguments);
    suite_add_test(test_store_after_step);
    suite_add_test(test_forms);
    return suite_run();
}
