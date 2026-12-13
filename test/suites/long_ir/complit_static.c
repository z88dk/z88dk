/* C99/C23 compound literals with static storage: any compound literal at file scope, and `(static T){...}`
 * in a block. Each is an anonymous static object, so its address is a constant and it keeps its value.
 */
#include "test.h"

struct S { int a; char b; };

static int  *gp = (int[]){ 1, 2, 3 };
static struct S *gs = &(struct S){ 7, 8 };
static const char *name = (const char[]){ 'h', 'i', 0 };
static int  *unsized = (int[]){ 10, 20, 30, 40 };
static char *gstr = (char[]){ "abc" };
static int *at_two = &(int[]){ 5, 6, 7 }[2];

static int sum(void) { return gp[0] + gp[1] + gp[2]; }

static int counter(void)
{
    int *p = (static int[]){ 10 };
    (*p)++;
    return *p;
}

static int *same_object(void)
{
    return (static int[]){ 1, 2, 3 };
}

static int sizeof_static(void)
{
    return sizeof((static int[]){ 1, 2, 3, 4 });
}

static void test_file_scope(void)
{
    assertEqual(sum(), 6);
    assertEqual(gs->a, 7);
    assertEqual(gs->b, 8);
    assertEqual(name[0], 'h');
    assertEqual(name[1], 'i');
    assertEqual(name[2], 0);
    assertEqual(unsized[3], 40);
    assertEqual(gstr[2], 'c');
    gp[1] = 20;                       /* not const: the literal is an ordinary object */
    assertEqual(sum(), 24);
    assertEqual(*at_two, 7);
}

static void test_block_static(void)
{
    assertEqual(counter(), 11);
    assertEqual(counter(), 12);       /* the same object each time */
    assertEqual(counter(), 13);
    assertEqual(sizeof_static(), 8);
    assertEqual(same_object() != 0, 1);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("static compound literals");
    suite_add_test(test_file_scope);
    suite_add_test(test_block_static);
    return suite_run();
}
