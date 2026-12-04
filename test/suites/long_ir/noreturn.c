/* [[noreturn]] calls end the block: nothing after them runs, and the
 * caller drops the code (stack clean-up, epilogue) that follows. The behaviour
 * is checked through longjmp, which the header marks noreturn. */
#include "test.h"
#include <setjmp.h>
#include <stdlib.h>

static jmp_buf jb;
static int reached;

[[noreturn]] static void bail(int v) { longjmp(jb, v); }
static _Noreturn void bail2(int a, int b) { longjmp(jb, a + b); }
extern void __attribute__((noreturn)) bail3(int v);
void bail3(int v) { longjmp(jb, v); }

static int try1(int x)
{
    int r = setjmp(jb);
    if (r == 0) {
        if (x) bail(x);
        reached = 1;
        return 0;
    }
    return r;
}

static int try2(int x, int y)
{
    int r = setjmp(jb);
    if (r == 0) {
        reached = 0;
        if (x > y) bail2(x, y);
        reached = 1;
        return -1;
    }
    return r;
}

static int try3(int x)
{
    int r = setjmp(jb);
    if (r == 0) {
        if (x) { bail3(x); reached = 99; }
        reached = 2;
        return 0;
    }
    return r;
}

static int pick(int x)
{
    /* both arms never return, so the function needs no return of its own */
    if (x) bail(10);
    bail2(1, 2);
}

static int use_pick(int x)
{
    int r = setjmp(jb);
    if (r == 0) {
        pick(x);
        reached = 77;
    }
    return r;
}

static void noreturn_calls(void)
{
    reached = 0;
    assertEqual(try1(5), 5);
    assertEqual(reached, 0);
    assertEqual(try1(0), 0);
    assertEqual(reached, 1);
    assertEqual(try2(9, 4), 13);
    assertEqual(reached, 0);
    assertEqual(try2(1, 4), -1);
    assertEqual(reached, 1);
    assertEqual(try3(6), 6);
    assertEqual(try3(0), 0);
    assertEqual(reached, 2);
    reached = 0;
    assertEqual(use_pick(1), 10);
    assertEqual(use_pick(0), 3);
    assertEqual(reached, 0);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("noreturn");
    suite_add_test(noreturn_calls);
    return suite_run();
}
