#include "test.h"

struct S { int x; int a[2]; };
union U { int x; char c[2]; };
struct P { char *p; };

static int plain(void)
{
    struct S s;

    s.x = 1;
    s.a[0] = 2;
    s.a[1] = 3;
    s.x++;
    s.a[0] = 5;
    return s.x == 2 && s.a[0] == 5 && s.a[1] == 3;
}

static int uni(void)
{
    union U u;

    u.x = 2;
    return u.x == 2;
}

static int via(void)
{
    struct S s;
    struct S *p;

    s.x = 1;
    s.a[0] = 2;
    p = &s;
    (*p).x = 7;
    p->a[0] = 8;
    return s.x == 7 && s.a[0] == 8;
}

static int arrelem(void)
{
    struct S arr[1];

    arr[0].x = 9;
    arr[0].a[1] = 6;
    return arr[0].x == 9 && arr[0].a[1] == 6;
}

static int const_pointer(void)
{
    struct S s;
    struct S * const p = &s;

    s.x = 1;
    p->x = 4;
    return s.x == 4;
}

static int copy_from_const(void)
{
    const struct S s = {1, {2, 3}};
    struct S t;

    t = s;
    return t.x == 1 && t.a[0] == 2 && t.a[1] == 3;
}

static char shared[2];
static const struct P sp = { shared };

static int through_pointer_member(void)
{
    shared[0] = 0;
    sp.p[0] = 'q';
    return shared[0] == 'q';
}

void test_constagg(void)
{
    Assert(plain(), "member stores");
    Assert(uni(), "union member store");
    Assert(via(), "pointer member stores");
    Assert(arrelem(), "array element member store");
    Assert(const_pointer(), "const pointer to a mutable struct");
    Assert(copy_from_const(), "copy from a const struct");
    Assert(through_pointer_member(), "write through a const struct's pointer");
}

int main(void)
{
    suite_setup("const aggregate");
    suite_add_test(test_constagg);
    exit(suite_run());
}
