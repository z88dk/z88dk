#include "test.h"
#include <stdlib.h>

/* A tag in a block hides an outer tag of the same name.
   An enumerator declared in that block hides an outer A and
   then goes away with the block.
   80cc still has one tag scope, so this file is not on that leg. */

struct S { int a; };

static int test_e12(void)
{
    struct S x;

    x.a = 1;
    {
        struct S { int b; int c; } y;

        y.b = 2;
        y.c = 3;
        if (sizeof y != 2 * sizeof(int))
            return 1;
    }
    if (sizeof x != sizeof(int))
        return 2;
    return x.a == 1 ? 0 : 3;
}

static int test_g06(void)
{
    struct Local { int a; int b; } x;

    x.a = 1;
    x.b = 2;
    if (x.a + x.b != 3)
        return 1;
    {
        struct Local { int c; } y;

        y.c = 4;
        if (sizeof y != sizeof(int))
            return 2;
    }
    return 0;
}

static int test_m15(void)
{
    struct S *p;

    {
        struct S { int b; } x;

        x.b = 2;
        if (sizeof x != sizeof(int))
            return 1;
    }
    p = 0;
    (void)p;
    return sizeof(struct S) == sizeof(int) ? 0 : 2;
}

/* A bare forward starts the inner tag. The pointer binds that tag,
   and the later definition completes it. */
static int test_r14b(void)
{
    struct S;
    struct S *q;
    struct S { int b; int c; } inner;

    inner.b = 5;
    inner.c = 6;
    q = &inner;
    if (q->b != 5 || q->c != 6)
        return 1;
    if (sizeof inner != 2 * sizeof(int))
        return 2;
    return 0;
}

static int test_r14_nested(void)
{
    struct S outer;

    outer.a = 1;
    {
        struct S;
        struct S *q;
        struct S { int b; int c; } inner;

        inner.b = 2;
        inner.c = 3;
        q = &inner;
        if (q->b != 2 || q->c != 3)
            return 1;
    }
    return outer.a == 1 ? 0 : 2;
}

/* The sibling block has no bare forward, so it keeps the outer tag. */
static int test_r14_sibling(void)
{
    {
        struct S;
        struct S { int b; int c; } inner;

        inner.c = 3;
        if (inner.c != 3)
            return 1;
    }
    {
        struct S *p;
        struct S x;

        x.a = 7;
        p = &x;
        if (p->a != 7)
            return 2;
        if (sizeof x != sizeof(int))
            return 3;
    }
    return 0;
}

union U { int a; };

static int test_r14_union(void)
{
    union U;
    union U *q;
    union U { int b; int c; } inner;

    inner.c = 6;
    q = &inner;
    if (q->c != 6 || q->b != 6)
        return 1;
    return 0;
}

static int test_r14_union_outer(void)
{
    union U x;

    x.a = 4;
    return x.a == 4 ? 0 : 1;
}

enum E { A = 1 };

/* A prototype parameter tag ends with the declarator. The later
   definition is a new file-scope tag. */
void proto_ps(struct PS { int a; } *p);
struct PS { int b; int c; } gx_ps;

static int def_fd(struct FD { int a; } *p)
{
    struct FD q;

    q.a = 3;
    (void)p;
    return q.a == 3 ? 0 : 1;
}

/* The definition's parameter tag is not visible here. */
struct FD { int b; int c; } gx_fd;

enum TagE { TagA = 1 };
struct TagS { int a; };

static int test_r14_enum(void)
{
    enum E;
    enum E { B = 4, C = 5 };
    enum E x = B;

    if (B != 4 || C != 5 || x != 4)
        return 1;
    if (A != 1)
        return 2;
    return 0;
}

static int test_r14_enum_sib(void)
{
    {
        enum E;
        enum E { B = 9 };

        if (B != 9)
            return 1;
    }
    {
        enum E x = A;

        if (x != 1 || A != 1)
            return 2;
    }
    return 0;
}

static int test_t03(void)
{
    int E = 5;
    enum E x = A;

    return (E == 5 && x == 1) ? 0 : 1;
}

static int test_proto_redef(void)
{
    gx_ps.b = 1;
    gx_ps.c = 2;
    return (gx_ps.b + gx_ps.c == 3 && sizeof gx_ps == 2 * sizeof(int)) ? 0 : 1;
}

static int test_block_proto(void)
{
    void pf(struct PB { int a; } *p);
    struct PB { int b; int c; } x;

    (void)pf;
    x.b = 1;
    x.c = 2;
    return x.b + x.c == 3 ? 0 : 1;
}

static int test_def_tag_hidden(void)
{
    gx_fd.b = 1;
    gx_fd.c = 2;
    if (sizeof gx_fd != 2 * sizeof(int))
        return 1;
    return def_fd(0) == 0 ? 0 : 2;
}

static int test_struct_over_enum(void)
{
    {
        struct TagE;
        struct TagE *p;
        struct TagE { int x; } s;

        s.x = 5;
        p = &s;
        if (p->x != 5 || sizeof s != sizeof(int))
            return 1;
    }
    return TagA == 1 ? 0 : 2;
}

static int test_enum_over_struct(void)
{
    struct TagS s;

    s.a = 7;
    {
        enum TagS;
        enum TagS { TagQ = 4 };

        if (TagQ != 4)
            return 1;
    }
    return (s.a == 7 && sizeof s == sizeof(int)) ? 0 : 2;
}

/* A nested block may define the parameter tag again.
   The binding outside that block is the parameter tag. */
static int nest_param_tag(struct NP { int a; } *p)
{
    struct NP outer;

    outer.a = 1;
    {
        struct NP { int a; int b; } q;

        q.a = 2;
        q.b = 3;
        if (sizeof q != 2 * sizeof(int) || q.a + q.b != 5)
            return 1;
    }
    (void)p;
    if (sizeof outer != sizeof(int) || outer.a != 1)
        return 2;
    return 0;
}

/* The parameter tag hides the file tag for the whole function.
   The file tag is visible again after the definition. */
struct HS { int a; int b; };

static int shadow_param_tag(struct HS { int c; } *p)
{
    struct HS q;

    q.c = 3;
    (void)p;
    return (sizeof q == sizeof(int) && q.c == 3) ? 0 : 1;
}

static int test_file_tag_restored(void)
{
    struct HS gx;

    gx.a = 1;
    gx.b = 2;
    if (sizeof gx != 2 * sizeof(int) || gx.a + gx.b != 3)
        return 1;
    return shadow_param_tag(0);
}

/* An implicit-int K&R list tag is visible in the body. */
kr_param_tag(p)
struct KV { int a; } *p;
{
    struct KV q;

    q.a = 4;
    (void)p;
    return (sizeof q == sizeof(int) && q.a == 4) ? 0 : 1;
}

/* A bare forward in the outermost body redeclares the parameter tag. */
static int bare_param_tag(struct BF { int a; } *p)
{
    struct BF;
    struct BF local;

    local.a = 7;
    (void)p;
    return (sizeof local == sizeof(int) && local.a == 7) ? 0 : 1;
}

/* The same redeclaration on a typed K&R definition. */
static int bare_kr_tag(a)
struct BK { int a; } *a;
{
    struct BK;
    struct BK local;

    local.a = 7;
    (void)a;
    return (sizeof local == sizeof(int) && local.a == 7) ? 0 : 1;
}

/* The same redeclaration on an implicit-int K&R definition. */
bare_kri(a)
struct BI { int a; } *a;
{
    struct BI;
    struct BI local;

    local.a = 7;
    (void)a;
    return (sizeof local == sizeof(int) && local.a == 7) ? 0 : 1;
}

/* An incomplete parameter tag is completed in the body, not redefined. */
static int complete_param_tag(struct IW *p)
{
    struct IW { int a; } q;

    q.a = 6;
    (void)p;
    return (sizeof q == sizeof(int) && q.a == 6) ? 0 : 1;
}

static int test_t05_inner(void)
{
    enum E x = A;

    {
        enum E { A = 2, B = 3 };

        if (A != 2 || B != 3)
            return 1;
        (void)x;
    }
    if (A != 1)
        return 2;
    return 0;
}

void test_tagblock(void)
{
    Assert(test_e12() == 0, "inner struct tag hides the outer one");
    Assert(test_g06() == 0, "nested blocks each define struct Local");
    Assert(test_m15() == 0, "a use keeps the outer struct");
    Assert(test_r14b() == 0, "a bare forward struct is completed in this block");
    Assert(test_r14_nested() == 0, "a nested bare forward hides the outer struct");
    Assert(test_r14_sibling() == 0, "a sibling use keeps the outer struct");
    Assert(test_r14_union() == 0, "a bare forward union is completed in this block");
    Assert(test_r14_union_outer() == 0, "the outer union is restored");
    Assert(test_r14_enum() == 0, "a bare forward enum is completed in this block");
    Assert(test_r14_enum_sib() == 0, "a sibling enum use keeps the outer enum");
    Assert(test_t03() == 0, "an enum tag and a variable share a name");
    Assert(test_t05_inner() == 0, "an inner enum restores the outer enumerator");
    Assert(test_proto_redef() == 0, "a prototype parameter tag does not leak");
    Assert(test_block_proto() == 0, "a block prototype tag does not leak");
    Assert(test_def_tag_hidden() == 0, "a definition parameter tag stays in the body");
    Assert(nest_param_tag(0) == 0, "a nested block may redefine a parameter tag");
    Assert(test_file_tag_restored() == 0, "the file tag returns after the definition");
    Assert(kr_param_tag(0) == 0, "a K&R parameter tag stays in the body");
    Assert(complete_param_tag(0) == 0, "the body completes an incomplete parameter tag");
    Assert(bare_param_tag(0) == 0, "a body bare forward reuses the parameter tag");
    Assert(bare_kr_tag(0) == 0, "a K&R bare forward reuses the parameter tag");
    Assert(bare_kri(0) == 0, "an implicit K&R bare forward reuses the parameter tag");
    Assert(test_struct_over_enum() == 0, "a bare struct forward hides an outer enum");
    Assert(test_enum_over_struct() == 0, "a bare enum forward hides an outer struct");
}

int suite_tagblock(void)
{
    suite_setup("Tag block scope");
    suite_add_test(test_tagblock);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += suite_tagblock();
    exit(res);
}
