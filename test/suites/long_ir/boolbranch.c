/* A pointer tested for zero and then dereferenced. Rabbit's `ld a,h / or l`
 * pair may become `bool hl` only when the code after the branch does not read
 * HL: `bool hl` leaves HL at 0 or 1, so a chase through (hl+2) walked from
 * address 1 (CoreMark's core_list_find on r2ka).
 *
 *  find       CoreMark's core_list_find: two while (p && cond) loops
 */
#include "test.h"

struct info { int data16; int idx; };
struct node { struct node *next; struct info *info; };

static struct info infos[4];
static struct node nodes[4];

/* Two loops that end in the same return: tail merging and jump threading
   change the layout, which is what exposed the rule. */
static struct node *find(struct node *p, struct info *key)
{
    if (key->idx >= 0) {
        while (p && p->info->idx != key->idx)
            p = p->next;
        return p;
    } else {
        while (p && (p->info->data16 & 0xff) != key->data16)
            p = p->next;
        return p;
    }
}

static void build(void)
{
    int i;
    for (i = 0; i < 4; i++) {
        infos[i].idx = 10 + i;
        infos[i].data16 = 0x100 + 20 + i;
        nodes[i].info = &infos[i];
        nodes[i].next = i < 3 ? &nodes[i + 1] : 0;
    }
}

static void test_idx(void)
{
    struct info k;
    build();
    k.data16 = 0;
    k.idx = 10; Assert(find(&nodes[0], &k) == &nodes[0], "first");
    k.idx = 12; Assert(find(&nodes[0], &k) == &nodes[2], "third");
    k.idx = 13; Assert(find(&nodes[0], &k) == &nodes[3], "last");
    k.idx = 99; Assert(find(&nodes[0], &k) == 0, "absent");
}

static void test_data(void)
{
    struct info k;
    build();
    k.idx = -1;
    k.data16 = 20; Assert(find(&nodes[0], &k) == &nodes[0], "d first");
    k.data16 = 22; Assert(find(&nodes[0], &k) == &nodes[2], "d third");
    k.data16 = 99; Assert(find(&nodes[0], &k) == 0, "d absent");
}

static void test_null_head(void)
{
    struct info k;
    k.idx = 10; k.data16 = 0;
    Assert(find(0, &k) == 0, "empty");
    k.idx = -1;
    Assert(find(0, &k) == 0, "empty data");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("zero test then dereference");
    suite_add_test(test_idx);
    suite_add_test(test_data);
    suite_add_test(test_null_head);
    return suite_run();
}
