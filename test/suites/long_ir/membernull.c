/* A compound literal has no symbol. A second member is reached after
   the first member cleared the symbol the debug line would load.
   Both are valid C. */
#include "test.h"

struct Pt { int x, y; };
struct node { struct node *l; long item; };

static struct node n[4];

static long item_of(struct node *t)
{
    return t->item + (t->l ? t->l->item : 0);
}

static void test_members(void)
{
    int i;

    assertEqual(((struct Pt){ 8, 9 }.y), 9);
    assertEqual(((struct Pt){ 8, 9 }.x), 8);
    for (i = 0; i < 4; i++) {
        n[i].item = i;
        n[i].l = (i < 3) ? &n[i + 1] : (struct node *)0;
    }
    assertEqual(item_of(n), 1);
    assertEqual(n[0].l->item, 1);
}

int main(void)
{
    suite_setup("member access with no symbol");
    suite_add_test(test_members);
    return suite_run();
}
