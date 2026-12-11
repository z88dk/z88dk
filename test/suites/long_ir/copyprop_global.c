/* A copy of an unwritten parameter is propagated across blocks. `Ch_1_Loc = Ch_1_Par_Val;` used in
 * two blocks used to keep the copy and give it a frame slot (Dhrystone Func_1). The cases below that
 * must NOT propagate are the point of the test: a parameter written after the copy, one whose address
 * is taken, a copy redefined in a loop, and a pointer parameter stepped through.
 */
#include "test.h"

static char glob;

int across_blocks(char par, char other)
{
    char loc = par;
    char loc2 = loc;
    if (loc2 != other)
        return 0;
    glob = loc;
    return 1;
}

int pointer_copy(const char *p, int n)
{
    const char *q = p;
    int sum = 0;
    if (n > 0)
        sum += q[0];
    if (n > 1)
        sum += q[1];
    return sum;
}

/* the source is written after the copy: the copy must keep the OLD value */
int written_after(char par)
{
    char old = par;
    par++;
    if (par > 3)
        return old * 10 + par;
    return old;
}

/* the source is written in a loop: the copy is of the value at that point */
int written_in_loop(char par)
{
    char snap = par;
    int sum = 0;
    for (int i = 0; i < 3; i++) {
        par = par + 1;
        sum += par - snap;
    }
    return sum;
}

static char *held;
int address_taken(char par)
{
    char keep = par;
    held = &par;
    *held = 9;
    if (keep != 9)
        return keep * 10 + par;
    return -1;
}

int stepped_pointer(const char *p)
{
    const char *start = p;
    int n = 0;
    while (*p++ != 0)
        n++;
    return (int)(p - start) * 10 + n;
}

int two_copies(char par)
{
    char a = par, b = par;
    int r = 0;
    if (a == 5) r += 1;
    if (b == 5) r += 2;
    if (par == 5) r += 4;
    return r;
}

static void test_copyprop_global(void)
{
    glob = 0;
    assertEqual(across_blocks('x', 'x'), 1);
    assertEqual(glob, 'x');
    assertEqual(across_blocks('x', 'y'), 0);
    assertEqual(pointer_copy("AB", 2), 'A' + 'B');
    assertEqual(pointer_copy("AB", 1), 'A');
    assertEqual(written_after(2), 2);
    assertEqual(written_after(3), 3 * 10 + 4);
    assertEqual(written_in_loop(10), 1 + 2 + 3);
    assertEqual(address_taken(4), 4 * 10 + 9);
    assertEqual(stepped_pointer("abc"), 4 * 10 + 3);
    assertEqual(two_copies(5), 7);
    assertEqual(two_copies(6), 0);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("global copy propagation of a parameter copy");
    suite_add_test(test_copyprop_global);
    return suite_run();
}
