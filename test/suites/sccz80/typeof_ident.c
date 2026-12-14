/* typeof as a C99 identifier, and sizeof(typeof(...)).
   The Makefile keeps this file on sccz80. 80cc is a separate front end. */
#include "test.h"

static long l;
static int arr[3];
static char far_cell;

static void test_typeof_variable(void)
{
    int typeof;

    typeof = 1;
    Assert(typeof == 1, "a variable named typeof");
    Assert(sizeof(typeof) == sizeof(int), "sizeof a variable named typeof");
}

static void test_typeof_typedef(void)
{
    typedef int typeof;
    typeof x = 1;

    Assert(x == 1, "a typedef named typeof");
    Assert(sizeof(typeof) == sizeof(int), "sizeof a typedef named typeof");
}

static void test_sizeof_typeof(void)
{
    Assert(sizeof(typeof(long)) == sizeof(long), "sizeof typeof type");
    Assert(sizeof(typeof(l)) == sizeof(l), "sizeof typeof expression");
    Assert(sizeof(typeof(arr)) == sizeof(arr), "sizeof typeof array");
    Assert(sizeof(__typeof__(long)) == sizeof(long), "sizeof __typeof__");
    Assert(sizeof(typeof(int)) == sizeof(int), "sizeof typeof int");
}

static void test_generic_ident(void)
{
    int _Generic;

    _Generic = 1;
    Assert(_Generic == 1, "_Generic is an identifier without a parenthesis");
    Assert(sizeof(_Generic) == sizeof(int), "sizeof a variable named _Generic");
}

/* A prefix far is a specifier on the type that typeof returns.
   sizeof(far int *) is 3. The same prefix on typeof must stay 3. */
static void test_far_typeof(void)
{
    far char *fp = (far char *)&far_cell;
    far typeof(char) *tp;
    typeof(far char *) qp;
    far typeof(int) *ip;
    typeof(far int *) iq;

    Assert(sizeof(far int *) == 3, "far int pointer is 3");
    Assert(sizeof(far typeof(int) *) == sizeof(far int *), "far sizeof agrees across typeof");
    Assert(sizeof(far __typeof__(int) *) == 3, "far __typeof__ pointer is 3");
    Assert(sizeof(typeof(far int *)) == 3, "typeof keeps a far pointer");
    Assert(sizeof(typeof(ip)) == sizeof(far int *), "typeof of a far pointer object");
    Assert(sizeof(far typeof(char) *) == sizeof(far char *), "far char sizeof agrees");

    tp = fp;
    qp = tp;
    ip = (far typeof(int) *)&far_cell;
    iq = ip;
    *tp = 9;
    Assert(far_cell == 9, "store through a far typeof pointer");
    Assert(*qp == 9, "load through typeof of a far pointer");
    Assert(tp == fp && qp == fp && iq == ip, "far pointers assign through typeof");
    Assert(_Generic(tp, far char *: 1, char *: 2, default: 0) == 1, "far typeof(char) * is far");
    Assert(_Generic(qp, far char *: 1, char *: 2, default: 0) == 1, "typeof of a far pointer stays far");
    Assert(_Generic(ip, far int *: 1, int *: 2, default: 0) == 1, "far typeof(int) * is far");
    Assert(_Generic(iq, far int *: 1, int *: 2, default: 0) == 1, "typeof(far int *) is far");
    Assert(_Generic(tp, char *: 1, default: 0) == 0, "a far typeof pointer is not near");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("typeof identifier");
    suite_add_test(test_typeof_variable);
    suite_add_test(test_typeof_typedef);
    suite_add_test(test_sizeof_typeof);
    suite_add_test(test_generic_ident);
    suite_add_test(test_far_typeof);
    return suite_run();
}
