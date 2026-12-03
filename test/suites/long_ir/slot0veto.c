/* A LIST WALK WHOSE HOT POINTER LOSES THE TOP-OF-STACK SEED ON AN 8080-FAMILY CPU.
 *
 * The seed goes to the busiest spilled word by nesting depth, which here is a
 * counter of the set-up loops. The walks that run REPS times then read their
 * pointer from a frame slot. On 8080, 8085 and VM1 the lowerer re-renders the
 * function without the seed when the estimate says that is much faster, and the
 * two renders must agree on the result. On the eZ80 the same function checks the
 * render kept after a rejected DE home.
 */
#include <stdlib.h>
#include "test.h"

#define N     60
#define STEP  17
#define REPS  40
#define CHK   0xEC00u

typedef struct node {
    struct node *next;
    unsigned int val;
} node;

static node nodes[N];
static int  order[N];

static unsigned int walk(void)
{
    unsigned int chk = 0, seed = 0xBEEFu;
    int k, r, idx = 0;
    node *head, *p;

    for (k = 0; k < N; k++) {
        order[k] = idx;
        idx += STEP;
        if (idx >= N) idx -= N;
    }
    for (k = 0; k < N - 1; k++)
        nodes[order[k]].next = &nodes[order[k + 1]];
    nodes[order[N - 1]].next = (node *)0;
    head = &nodes[order[0]];
    for (k = 0; k < N; k++) {
        seed = (unsigned int)((seed * 25173u + 13849u) & 0xffffu);
        nodes[k].val = seed;
    }
    for (r = 0; r < REPS; r++) {
        for (p = head; p; p = p->next)
            chk = (unsigned int)((chk + p->val) & 0xffffu);
        for (p = head; p; p = p->next)
            p->val = (unsigned int)((p->val + 3u) & 0xffffu);
    }
    return chk;
}

static void walk_run(void)
{
    Assert(walk() == CHK, "list walk checksum with the seed dropped");
}

int suite_walk(void)
{
    suite_setup("Top-of-stack seed veto");
    suite_add_test(walk_run);
    return suite_run();
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    exit(suite_walk());
}
