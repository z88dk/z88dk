/* C99 compound literals: (type){ ... } for structs and arrays, with
 * designators, address-of, member access, indexing, and as arguments.
 * Each is a block-scope object; its initialiser runs before the statement
 * that uses it. */
#include "test.h"

struct Pt { int x, y; };
struct Rect { struct Pt a, b; };

static int dot(const struct Pt *p) { return p->x * 10 + p->y; }
static int sumv(const int *v, int n) { int s = 0; while (n--) s += *v++; return s; }
static int area(struct Rect *r) { return (r->b.x - r->a.x) * (r->b.y - r->a.y); }
static struct Pt *keep;

static void structs(void)
{
    struct Pt p = (struct Pt){ 3, 4 };
    assertEqual(p.x, 3); assertEqual(p.y, 4);
    assertEqual(dot(&(struct Pt){ 5, 6 }), 56);
    assertEqual(dot(&(struct Pt){ .y = 7 }), 7);
    assertEqual(dot(&(struct Pt){ .y = 1, .x = 2 }), 21);
    assertEqual(((struct Pt){ 8, 9 }.y), 9);
    assertEqual(area(&(struct Rect){ .b = { 4, 5 }, .a = { 1, 2 } }), 9);
    keep = &(struct Pt){ 1, 2 };
    assertEqual(keep->x + keep->y, 3);
}

static void arrays(void)
{
    int *p = (int[]){ 1, 2, 3 };
    assertEqual(p[0], 1); assertEqual(p[2], 3);
    assertEqual(sumv((int[]){ 10, 20, 30, 40 }, 4), 100);
    assertEqual(sumv((int[5]){ [3] = 7 }, 5), 7);
    assertEqual(((int[]){ 4, 5, 6 }[1]), 5);
}

static void variables(void)
{
    int a = 5, b = 6;
    struct Pt p = (struct Pt){ a, b };
    assertEqual(p.x + p.y, 11);
    assertEqual(dot(&(struct Pt){ b, a }), 65);
}

static int twice(int x) { return x * 2; }

/* C99: elements of an automatic aggregate initialiser may be run-time values */
static void runtime_init(int a, int b)
{
    struct Pt p = { a, b + 1 };
    int v[3] = { a, twice(b), a + b };
    struct Rect r = { { a, a }, { .y = b, .x = twice(a) } };
    char c[2] = { (char)a, (char)b };
    assertEqual(p.x, 3); assertEqual(p.y, 5);
    assertEqual(v[0], 3); assertEqual(v[1], 8); assertEqual(v[2], 7);
    assertEqual(r.a.y, 3); assertEqual(r.b.x, 6); assertEqual(r.b.y, 4);
    assertEqual(c[0], 3); assertEqual(c[1], 4);
}

static void runtime(void)
{
    runtime_init(3, 4);
}

static void scalars(void)
{
    assertEqual((int){ 7 }, 7);
    assertEqual((char){ 300 }, 44);
}

static void loops(void)
{
    int i, total = 0;
    for (i = 1; i <= 3; i++)
        total += sumv((int[]){ 1, 2, 3 }, 3);
    assertEqual(total, 18);
    if (dot(&(struct Pt){ 1, 1 }) == 11)
        total = 0;
    assertEqual(total, 0);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Compound literals");
    suite_add_test(structs);
    suite_add_test(arrays);
    suite_add_test(variables);
    suite_add_test(runtime);
    suite_add_test(scalars);
    suite_add_test(loops);
    return suite_run();
}
