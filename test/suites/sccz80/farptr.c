/* A __far pointer kept in near memory is 3 bytes: a store writes 3 and no more, a step moves by the size of the
   element, and one made from a near pointer is in bank 0. Nothing here follows one, so every CPU runs it. */
#include "test.h"

typedef int * __far farp;
struct pair { farp p; char after; farp q; char last; };

#define LONG(p)  ((long)(p) & 0xffffffL)
#define HIGH     0x31234L
#define FAR(n)   ((farp)(HIGH + (n)))
#define AT(n)    (0x9000L + (n) * 2)     /* near, but negative as an int */

extern int near[4];
#asm
    PUBLIC  _near
    defc    _near = 0x9000
#endasm

static int one = 1, here[3];
static volatile long dirty, big = 0x55667788;
farp  global;            char after_global = 85;
farp  array[3];          char after_array = 85;
struct pair pair;

struct { char before; farp p; char after; } init = { 1, &here[2], 2 };
farp  inits[3] = { here, 0, &here[1] };
farp  constant = (farp)0x23456L;
char  after_constant = 77;

/* every way to store and update one */
#define UPDATE(X) \
    X = FAR(0); X++; Assert(LONG(X) == HIGH + 2, #X "++"); \
    ++X; X += 2; X += one; Assert(LONG(X) == HIGH + 10, #X " += n"); \
    X--; X -= one; X -= 2; Assert(LONG(X) == HIGH + 2, #X " -= n"); \
    r = X++; Assert(LONG(r) == HIGH + 2, "r = " #X "++"); \
    r = --X; Assert(LONG(r) == HIGH + 2, "r = --" #X); \
    r = X += 1; Assert(LONG(r) == HIGH + 4, "r = " #X " += 1"); \
    X = 0; Assert(X == 0 && LONG(X) == 0, #X " = 0"); \
    X = near + 1; Assert(LONG(X) == AT(1), #X " = near"); \
    X = FAR(6);

static void test_globals(void)
{
    farp r;

    UPDATE(global)
    Assert(after_global == 85, "after a global");
    array[1] = FAR(8);
    UPDATE(array[0])
    Assert(LONG(array[1]) == HIGH + 8, "after array[0]");
    UPDATE(array[one])
    Assert(LONG(array[0]) == HIGH + 6, "before array[1]");
    UPDATE(array[2])
    Assert(after_array == 85, "after an array");
}

static void test_members(struct pair *to)
{
    farp r;

    pair.after = 7; pair.last = 8;
    UPDATE(pair.p)
    UPDATE(pair.q)
    Assert(pair.after == 7 && pair.last == 8 && LONG(pair.p) == HIGH + 6, "after a member");
    UPDATE(to->p)
    UPDATE(to->q)
    Assert(to->after == 7 && to->last == 8 && LONG(to->p) == HIGH + 6, "after a member by pointer");
}

static void test_member(void) { test_members(&pair); }

static void test_locals(void)
{
    farp r, v;
    char c = 85;
    farp l[2];
    struct pair s;

    s.after = 9;
    UPDATE(v)
    l[1] = FAR(8);
    UPDATE(l[0])
    Assert(LONG(l[1]) == HIGH + 8 && c == 85, "after l[0]");
    UPDATE(l[one])
    UPDATE(s.p)
    Assert(s.after == 9, "after a local member");
}

static void test_initialisers(void)
{
    static farp kept = &here[1];
    int *q = near + one;
    farp list[3] = { near, q, near + 2 };
    struct { char c; farp p; char d; } s = { 1, q + 1, 2 };

    Assert(LONG(init.p) == (unsigned int)&here[2] && init.before == 1 && init.after == 2, "a static struct");
    Assert(LONG(inits[0]) == (unsigned int)here && inits[1] == 0 && LONG(inits[2]) == (unsigned int)&here[1], "a static array");
    Assert(LONG(constant) == 0x23456L && after_constant == 77 && LONG(kept) == (unsigned int)&here[1], "static scalars");
    Assert(LONG(list[0]) == AT(0) && LONG(list[1]) == AT(1) && LONG(list[2]) == AT(2), "a local array");
    Assert(LONG(s.p) == AT(2) && s.c == 1 && s.d == 2, "a local struct");
}

static farp give(int n) { dirty = big; return &near[n]; }
static farp give_pointer(int *p) { dirty = big; return p; }
static long take(farp p) { return LONG(p); }

/* dirty = big leaves the high register pair in use */
static void test_from_near(void)
{
    int *q = near + 1;
    unsigned int u = 0x9000;
    farp f = FAR(0), g;

    dirty = big; { farp p = q; Assert(LONG(p) == AT(1), "farp p = q"); }
    dirty = big; g = near; Assert(LONG(g) == AT(0), "an array");
    dirty = big; g = &near[one]; Assert(LONG(g) == AT(1), "an address");
    dirty = big; g = (farp)q; Assert(LONG(g) == AT(1), "a cast");
    dirty = big; g = (farp)u; Assert(LONG(g) == AT(0), "a cast of an int");
    dirty = big; Assert(take(q) == AT(1) && take(near) == AT(0) && take(near + 2) == AT(2), "an argument");
    dirty = big; Assert(LONG(give(2)) == AT(2) && LONG(give_pointer(q)) == AT(1), "a result");
    dirty = big; g = one ? f : q; Assert(LONG(g) == HIGH, "?: far, near");
    dirty = big; g = one ? q : f; Assert(LONG(g) == AT(1), "?: near, far");
    dirty = big; g = one > 1 ? f : near; Assert(LONG(g) == AT(0), "?: far, near array");
    dirty = big; g = one > 1 ? q : f; Assert(LONG(g) == HIGH, "?: near, far, second");
    dirty = big; g = one ? f : 0; Assert(LONG(g) == HIGH, "?: far, 0");
    g = q;
    dirty = big; Assert(g == q && q == g && g != near && f != q, "comparisons");
    g = (farp)0x10000L;
    Assert(g != 0 && g, "a far pointer with 16 low bits of 0");
}

int suite_farptr(void)
{
    suite_setup("Far pointers in near memory");
    suite_add_test(test_globals);
    suite_add_test(test_member);
    suite_add_test(test_locals);
    suite_add_test(test_initialisers);
    suite_add_test(test_from_near);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    res += suite_farptr();
    exit(res);
}
