/* Pointer arithmetic on arrays: the sum is a pointer to the element, so the
   array type must decay to a pointer before member access / dereference /
   sizeof, and `int + ptr` scales by the pointee size just like `ptr + int`.

   Pre-fix, `(ga + i)->y` was rejected ("not a pointer") because result() kept
   the array type, and the `i + p` form both failed to compute a usable type and
   omitted the pointee-size scale in plnge2b. */
#include "test.h"

struct S { int x; int y; };

static struct S ga[4] = { {1, 2}, {3, 4}, {5, 6}, {7, 8} };
static int gi[4] = { 10, 20, 30, 40 };

static int g_member_r(int i) { return (ga + i)->y; }
static int g_member_l(int i) { return (i + ga)->x; }
static int g_const_r(void) { return (ga + 2)->y; }
static int g_ptr_r(int i) { struct S *p = ga + i; return p->x; }
static int g_ptr_l(int i) { struct S *p = i + ga; return p->y; }
static int g_int_r(int i) { int *p = gi + i; return *p; }
static int g_int_l(int i) { int *p = i + gi; return *p; }
static int g_deref_l(int i) { return *(i + gi); }
static int g_decay_size(void)
{
    return (int)sizeof(ga + 1) == (int)sizeof(struct S *)
        && (int)sizeof(gi + 1) == (int)sizeof(int *);
}

static unsigned int local_sum(void)
{
    struct S la[3];
    struct S *p;
    unsigned int i, sum = 0;

    for (i = 0; i < 3; i++) {
        la[i].x = 9 + 2 * (int)i;
        la[i].y = 10 + 2 * (int)i;
    }
    for (i = 0; i < 3; i++) {
        sum += (unsigned int)(la + i)->y;
        sum += (unsigned int)(i + la)->x;
        p = i + la;
        sum += (unsigned int)p->x;
    }
    return sum + (sizeof(la + 1) == sizeof(struct S *) ? 1U : 0U);
}

static void check(void)
{
    int i;

    for (i = 0; i < 4; i++) {
        assertEqual(g_member_r(i), ga[i].y);
        assertEqual(g_member_l(i), ga[i].x);
        assertEqual(g_ptr_r(i), ga[i].x);
        assertEqual(g_ptr_l(i), ga[i].y);
        assertEqual(g_int_r(i), gi[i]);
        assertEqual(g_int_l(i), gi[i]);
        assertEqual(g_deref_l(i), gi[i]);
    }
    assertEqual(g_const_r(), 6);
    assertEqual(g_decay_size(), 1);
    /* y sum 36 + x sum 33 + one more x sum 33 + size flag 1 = 103 */
    assertEqual(local_sum(), 103U);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("array decay and symmetric pointer scaling");
    suite_add_test(check);
    return suite_run();
}
