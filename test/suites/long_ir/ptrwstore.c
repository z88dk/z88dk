/* [de-ptr-wstore] A word stored through the pointer that rides the DE home takes its value
   through DE, so it is not DE-clean: the in-place list reversal of CoreMark's
   core_list_reverse stored the previous node through the wrong address once the loop's
   own `list = tmp` and null test became register-pair forms. */
#include "test.h"

typedef struct node_s { struct node_s *next; int *info; } node;

static node *reverse(node *list)
{
    node *next = 0, *tmp;
    while (list) {
        tmp = list->next;
        list->next = next;
        next = list;
        list = tmp;
    }
    return next;
}

/* the same walk, writing a word value that is not a pointer */
static int stamp(node *list, int *v)
{
    int n = 0;
    while (list) {
        node *tmp = list->next;
        list->info = v;
        v += 1;
        list = tmp;
        n++;
    }
    return n;
}

static void test_reverse(void)
{
    node n[5];
    node *p;
    int i, cnt = 0;

    for (i = 0; i < 4; ++i) n[i].next = &n[i + 1];
    n[4].next = 0;
    p = reverse(&n[0]);
    Assert(p == &n[4], "head is the old tail");
    for (; p; p = p->next) {
        Assert(p == &n[4 - cnt], "node order");
        cnt++;
    }
    Assert(cnt == 5, "five nodes");
    Assert(n[0].next == 0, "old head ends the list");
    Assert(reverse(0) == 0, "empty list");
    n[0].next = 0;
    Assert(reverse(&n[0]) == &n[0], "single node");
}

static void test_stamp(void)
{
    node n[3];
    int v[3];
    n[0].next = &n[1]; n[1].next = &n[2]; n[2].next = 0;
    Assert(stamp(&n[0], &v[0]) == 3, "three nodes");
    Assert(n[0].info == &v[0] && n[1].info == &v[1] && n[2].info == &v[2], "stamped");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Word store through the DE pointer home");
    suite_add_test(test_reverse);
    suite_add_test(test_stamp);
    return suite_run();
}
