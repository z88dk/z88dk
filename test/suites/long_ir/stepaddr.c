/* ++, --, op= and = through an address that is a call, a ?:, a comma or an assignment. The passes read the
   statements of a comma as if they were operands, and crashed or refused it. */
#include "test.h"

#define NI __attribute__((noinline))

struct s { char c; int n; long l; };

static int v[3], k, calls;
static struct s s[2];
static int one = 1, zero;
static int *constant = v + 2;               /* a name that starts with a keyword */

static NI int *at(void) { calls++; return v; }
static NI struct s *item(void) { calls++; return s; }
static struct s *(*item_ptr)(void) = item;

static void start(void)
{
    v[0] = 10; v[1] = 20; v[2] = 30;
    s[0].c = 1; s[0].n = 100; s[0].l = 70000;
    k = calls = 0;
}

void test_call(void)
{
    int r;

    start();
    (*at())++; ++*at(); r = (*at())--;
    Assert(v[0] == 11 && r == 12 && calls == 3, "*f()");
    ++item()->c; item()->c++; item()->n--; r = item()->l++;
    Assert(s[0].c == 3 && s[0].n == 99 && s[0].l == 70001 && calls == 7, "f()->m");
    r = item_ptr()->c--;
    Assert(r == 3 && s[0].c == 2, "a call through a pointer");
}

void test_conditional(void)
{
    int *p = v, *q = v + 1, r;

    start();
    (*(one ? p : q))++; --*(zero ? p : q); r = (*(one ? q : p))++;
    Assert(v[0] == 11 && v[1] == 20 && r == 19, "?:");
}

void test_comma(void)
{
    int *p = v, r;

    start();
    *(k++, p) = 3;
    Assert(v[0] == 3 && k == 1, "(k++, p) =");
    *(k++, p) += 4; (*(k++, p))++; r = --*(k++, p + 1);
    Assert(v[0] == 8 && v[1] == 19 && r == 19 && k == 4, "(k++, p) op=, ++, --");
    *(k++, one ? p : p + 1) = *(k++, p + 2);
    Assert(v[0] == 30 && k == 6, "both sides");
}

void test_assignment(void)
{
    int *p, *q = v + 1;

    start();
    (*(p = q))++; *(p = v) = 5;
    Assert(p == v && v[0] == 5 && v[1] == 21, "(p = q)");
    Assert(*constant == 30, "constant");
}

int suite_stepaddr(void)
{
    suite_setup("Steps through a computed address");
    suite_add_test(test_call);
    suite_add_test(test_conditional);
    suite_add_test(test_comma);
    suite_add_test(test_assignment);
    return suite_run();
}

int main(int argc, char *argv[])
{
    exit(suite_stepaddr());
}
