/* struct/union returned BY VALUE, and struct copy-initialisation.
 *
 * The caller passes a hidden last argument, the address of the destination
 * (`t = f()`, `struct S t = f()`, `return f()` build the result in place; a
 * temporary only when the call has no destination). The callee copies the
 * `return` operand through it and hands the pointer back in HL.
 */

#include "test.h"

struct two { int x; int y; };
struct big { char a; int b; long c; };
struct two gt;

struct two mk(int x, int y) { struct two r; r.x = x; r.y = y; return r; }
struct two mk2(int x) { return mk(x, x + 1); }
struct big  mkbig(char a, int b, long c) { struct big r; r.a = a; r.b = b; r.c = c; return r; }
struct two pass(struct two p) { return p; }
struct two pick(int which, struct two a, struct two b) { if (which) return a; return b; }
struct two mkf0(void) __z88dk_fastcall;
struct two mkf1(int x) __z88dk_fastcall;
struct two mkf0(void) __z88dk_fastcall { struct two r; r.x = 40; r.y = 41; return r; }
struct two mkf1(int x) __z88dk_fastcall { struct two r; r.x = x; r.y = x * 2; return r; }
struct two mkc(int x, int y) __z88dk_callee;
struct two mkc(int x, int y) __z88dk_callee { struct two r; r.x = x; r.y = y; return r; }
int sumtwo(struct two p) { return p.x + p.y; }

static void test_return(void)
{
    struct two t;
    t = mk(3, 4);
    Assert(t.x == 3 && t.y == 4, "t = f()");
    gt = mk(5, 6);
    Assert(gt.x == 5 && gt.y == 6, "global = f()");
    t = mk2(10);
    Assert(t.x == 10 && t.y == 11, "return f() forwards the destination");
}

static void test_init(void)
{
    struct two t = mk(7, 8);
    struct two u = t;
    struct big b = mkbig(1, 200, 30000L);
    Assert(t.x == 7 && t.y == 8, "struct S t = f()");
    Assert(u.x == 7 && u.y == 8, "struct S u = t (copy-init)");
    Assert(b.a == 1 && b.b == 200 && b.c == 30000L, "odd-size mixed struct result");
}

static void test_alias(void)
{
    struct two t = mk(1, 2);
    t = pass(t);
    Assert(t.x == 1 && t.y == 2, "t = pass(t)");
    t = pick(0, mk(9, 9), mk(4, 5));
    Assert(t.x == 4 && t.y == 5, "struct arguments built from calls");
}

static void test_nodest(void)
{
    struct two t = mk(1, 2);
    mk(8, 8);                       /* result discarded */
    Assert(sumtwo(mk(20, 30)) == 50, "f() as a by-value argument");
    Assert(t.x == 1, "discarded result left t alone");
}

static void test_fastcall(void)
{
    struct two t = mkf1(6);
    Assert(t.x == 6 && t.y == 12, "__z88dk_fastcall, one parameter");
    t = mkf0();
    Assert(t.x == 40 && t.y == 41, "__z88dk_fastcall, no parameter");
}

static void test_callee_fnptr(void)
{
    struct two (*fp)(int, int) = mk;
    struct two t = mkc(2, 3);
    Assert(t.x == 2 && t.y == 3, "__z88dk_callee struct return");
    t = fp(11, 12);
    Assert(t.x == 11 && t.y == 12, "call through a function pointer");
    struct two u = fp(1, 2);
    Assert(u.x == 1 && u.y == 2, "struct S u = fp()");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("struct return by value, struct copy-init");
    suite_add_test(test_return);
    suite_add_test(test_init);
    suite_add_test(test_alias);
    suite_add_test(test_nodest);
    suite_add_test(test_fastcall);
    suite_add_test(test_callee_fnptr);
    return suite_run();
}
