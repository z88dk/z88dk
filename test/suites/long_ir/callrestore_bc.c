/* A loop counter held in BC across a call that returns a word the loop then
 * accumulates on (IY on kc160). The `pop bc` after the call restores the counter;
 * a copt rule that read it as a discarded stack word turned `pop bc; push hl;
 * pop iy` into `ld (sp+0),hl; pop iy` and left BC clobbered (stdcbench's
 * insertion sort on kc160).
 *
 *  run        100 steps: y = get(i % 20), every 8th adds 30, y++, store, sort
 */
#include "test.h"

struct spr { unsigned char y, x, name, tag; };
static struct spr sprites[20];
static unsigned char order[20];

static volatile unsigned char touch;

static int get_y(const struct spr *s)
{
    unsigned char k;
    for (k = 0; k < s->tag; k++)
        touch = k;
    __asm__("ld\tbc,0");                /* the callee is free to use BC */
    if (s->y > 255 - 32)
        return (int)s->y - 256;
    return s->y;
}

static void set_y(struct spr *s, int y)
{
    if (y > 207) y = 207;
    if (y < -32) y = -32;
    if (y < 0) y += 256;
    s->y = y;
}

/* Insertion sort of order[] by sprite y. */
static void sort(void)
{
    unsigned char i, j, t;
    for (i = 1; i < 20; i++) {
        j = i;
        t = order[j];
        while (j && get_y(&sprites[t]) < get_y(&sprites[order[j - 1]])) {
            order[j] = order[j - 1];
            j--;
        }
        order[j] = t;
    }
}

static void run(void)
{
    unsigned char i;
    for (i = 0; i < 20; i++) {
        sprites[i].tag = 1 + i % 3;
        set_y(&sprites[i], (i * 37) % 200 - 10);
        order[i] = i;
    }
    for (i = 0; i < 100; i++) {
        int y = get_y(&sprites[i % 20]);

        if (!(i % 8))
            y += 30;
        y++;
        set_y(&sprites[i % 20], y);
        sort();
    }
}

static void check(void)
{
    unsigned char i;
    run();
    for (i = 1; i < 20; i++)
        Assert(get_y(&sprites[order[i - 1]]) <= get_y(&sprites[order[i]]), "sorted");
    assertEqual(get_y(&sprites[0]), 85);
    assertEqual(order[0], 11);
    assertEqual(order[19], 16);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("counter kept across a call that feeds an accumulator");
    suite_add_test(check);
    return suite_run();
}
