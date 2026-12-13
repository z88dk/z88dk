/* C2y named loops (N3355): a label in front of a loop or switch names it, and `break name;` /
 * `continue name;` leave or continue that statement from inside an inner one.
 */
#include "test.h"

static int find_pair(int target)
{
    int found = -1;
outer:
    for (int i = 0; i < 6; i++) {
        for (int j = 0; j < 6; j++) {
            if (i * j == target) {
                found = i * 10 + j;
                break outer;
            }
        }
    }
    return found;
}

static int skip_rows(void)
{
    int sum = 0;
rows:
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            if (j == 2)
                continue rows;
            sum += 10 * i + j;
        }
        sum += 1000;                  /* never reached: continue rows skips it */
    }
    return sum;
}

static int while_names(int n)
{
    int count = 0;
w:  while (n > 0) {
        int k = 0;
        do {
            k++;
            if (k == 3) { n -= 2; continue w; }
            if (n == 1)  break w;
            count++;
        } while (k < 10);
        n = 0;
    }
    return count * 100 + n;
}

static int switch_in_loop(int n)
{
    int r = 0;
lp:
    for (int i = 0; i < n; i++) {
sw:     switch (i) {
        case 1:
            for (int j = 0; j < 5; j++) {
                if (j == 2) break sw;     /* leaves the switch, the loop goes on */
                r += 1;
            }
            r += 1000;                    /* skipped */
            break;
        case 3:
            break lp;                     /* leaves the loop */
        default:
            r += 10;
        }
    }
    return r;
}

static int plain_still_works(void)
{
    int n = 0;
    for (int i = 0; i < 5; i++) {
        if (i == 1) continue;
        if (i == 4) break;
        n += i;
    }
    return n;
}

static int label_for_goto(void)
{
    int n = 0;
top:
    for (int i = 0; i < 3; i++) {
        n += i;
        if (n > 100) goto top;
    }
    return n;
}

static void test_namedloop(void)
{
    assertEqual(find_pair(12), 34);
    assertEqual(find_pair(99), -1);
    assertEqual(skip_rows(), 0 + 1 + 10 + 11 + 20 + 21 + 30 + 31);
    assertEqual(while_names(5), 4 * 100 + 1);
    assertEqual(switch_in_loop(10), 10 + 2 + 10);
    assertEqual(plain_still_works(), 0 + 2 + 3);
    assertEqual(label_for_goto(), 3);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("named loops");
    suite_add_test(test_namedloop);
    return suite_run();
}
