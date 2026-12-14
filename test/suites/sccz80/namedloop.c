#include "test.h"
#include <stdlib.h>

/* N3355: a label on while, do, for, or switch names that statement. */

int probe(void)
{
    int n = 0;
    outer:
    for (int i = 0; i < 5; i++) {
        for (int j = 0; j < 5; j++) {
            if (j == 2)
                continue outer;
            if (i == 3)
                break outer;
            n++;
        }
    }
    return n == 6;
}

int unlabeled_break_stays_inner(void)
{
    int n = 0;

outer:
    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 4; j++) {
            if (j == 1)
                break;
            n++;
        }
    }
    return n;
}

int switch_break_stays(void)
{
    int n = 0;

outer:
    for (int i = 0; i < 4; i++) {
        switch (i) {
        case 0:
            break;
        case 1:
            break outer;
        default:
            break;
        }
        n++;
    }
    return n;
}

int switch_continue_skips(void)
{
    int n = 0;

outer:
    for (int i = 0; i < 3; i++) {
        switch (i) {
        case 0:
            continue;
        case 1:
            continue outer;
        default:
            break;
        }
        n++;
    }
    return n;
}

int break_named_switch(void)
{
    int n = 0;

sel:
    switch (1) {
    case 1:
        for (int j = 0; j < 5; j++) {
            n++;
            if (j == 1)
                break sel;
        }
        n += 10;
        break;
    }
    return n;
}

int stacked_for(void)
{
    int n = 0;

a:
b:
    for (int i = 0; i < 5; i++) {
        if (i == 1)
            continue a;
        if (i == 3)
            break b;
        n++;
    }
    return n;
}

int named_while(void)
{
    int i = 0;
    int n = 0;

w:
    while (i < 5) {
        i++;
        if (i == 2)
            continue w;
        if (i == 4)
            break w;
        n++;
    }
    return n;
}

int named_do(void)
{
    int i = 0;
    int n = 0;

d:
    do {
        i++;
        if (i == 2)
            continue d;
        if (i == 4)
            break d;
        n++;
    } while (i < 5);
    return n;
}

/* The goto label is the colon, before the init. continue would be the increment. */
int goto_before_init(void)
{
    int n;
    int saw;

    n = 0;
    saw = 0;
outer:
    for (saw = saw + 1; saw < 3; ) {
        n++;
        if (n == 1)
            goto outer;
        break;
    }
    return saw;
}

int space_name(void)
{
    int n;

    n = 0;
outer :
    for (int i = 0; i < 3; i++) {
        n++;
        if (i == 0)
            continue outer;
        break;
    }
    return n;
}

void test_named_loop(void)
{
    Assert(probe() == 1, "probe n == 6");
    Assert(unlabeled_break_stays_inner() == 2, "unlabeled break leaves the inner for");
    Assert(switch_break_stays() == 1, "unlabeled break leaves the switch, break outer leaves the for");
    Assert(switch_continue_skips() == 1, "unlabeled continue skips the switch");
    Assert(break_named_switch() == 2, "break names the switch");
    Assert(stacked_for() == 2, "both labels name the for");
    Assert(named_while() == 2, "named while");
    Assert(named_do() == 2, "named do");
    Assert(goto_before_init() == 2, "goto lands before the init");
    Assert(space_name() == 2, "space before the colon still names the for");
}

int suite_namedloop(void)
{
    suite_setup("named loop");
    suite_add_test(test_named_loop);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += suite_namedloop();
    exit(res);
}
