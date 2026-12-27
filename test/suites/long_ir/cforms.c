/* Valid C that the compiler used to refuse, or to read as something else:
     - `a->x` on an array of structs, `2[a]`, unary `+`
     - `((fn_t)v)(4)` and `((int *)v)[1]` on an integer variable
     - a struct or union tag declared in a block, `T:` where T is a typedef
     - `int a[]; int a[4];`, `double long`, a parameter of function type
     - a K&R function with a struct parameter (it was passed as a pointer)
     - a declaration without a type, `p++->x`, and declarators such as `(a[3])`
     - an array of characters without braces of its own in an initialiser
     - L"", u"" and U"" literals
   And two string literals that differ only after a NUL were one. */
#include "test.h"
#include <string.h>
#include <stddef.h>
#ifndef NI
#define NI __attribute__((noinline))
#endif

struct s { char pad; int x; long l; int v[3]; struct { char a, b; } in[2]; };
struct s gs[3], *ps = gs, g2[2][2];
volatile struct s vs[2];
struct box { int n; struct s e[2]; } bx, *pb = &bx;

static NI int arrow_local(int k)
{
    struct s l[2], m[2][2];

    l->x = k;
    l[1].x = 7;
    (l + 1)->l = 100000L + k;
    l->v[2] = 9;
    m[1]->x = k + 1;
    m[1][1].x = 50;
    return l->x + (l + 1)->x + (int)((l + 1)->l - 100000L) + l->v[2] + m[1]->x;
}

static NI int arrow_param(struct s a[])
{
    a->x += 5;
    a++->x++;
    return a->x;
}

void test_arrow(void)
{
    static struct s st[2];

    Assert(arrow_local(3) == 3 + 7 + 3 + 9 + 4, "l->x on local arrays");
    gs->x = 40; gs[1].x = 41; gs[2].x = 42;
    Assert(gs[0].x == 40 && (gs + 2)->x == 42 && gs->x == 40, "g->x on a global array");
    gs->l = 0x12345678L; gs->x++; gs->l += 0x10000L;
    Assert(gs[0].l == 0x12355678L && gs[0].x == 41 && gs[1].x == 41, "steps through g->x");
    Assert(arrow_param(gs) == 41 && gs[0].x == 47, "a parameter is a pointer");
    g2[1]->x = 5; g2[1][1].x = 6;
    Assert(g2[1][0].x == 5 && g2[1]->x == 5, "a row of a 2D array");
    st->x = 8; st->in->b = 3; st->in[1].b = 4;
    Assert(st[0].x == 8 && st[0].in[0].b == 3 && st->in[1].b == 4, "an array member");
    pb->e->x = 11; bx.e[1].x = 12;
    Assert(bx.e->x == 11 && pb->e[0].x == 11 && (pb->e + 1)->x == 12, "an array in a struct");
    vs->x = 6; vs->x++;
    Assert(vs[0].x == 7, "a volatile array");
    Assert(sizeof(gs->v) == 6 && &gs->x == &gs[0].x && (*gs).x == 47, "sizeof and & of a->x");
}

int ga[4] = { 10, 20, 30, 40 };
long gl[3] = { 1, 100000L, 3 };
int m23[2][3] = { { 1, 2, 3 }, { 4, 5, 6 } };
int *pga = &1[ga];

static NI int rev(int i, int *p, char c) { int l[3]; l[0] = 1; l[1] = 2; 2[l] = 3; return i[p] + 2[l] + c[l] + i[ga]; }

void test_index(void)
{
    int i = 1, j = 2, n = 0;

    Assert(rev(1, ga, 0) == 20 + 3 + 1 + 20, "i[p] and 2[l]");
    Assert(2[ga] == 30 && i[gl] == 100000L && 1[gl] == 100000L, "2[a] on globals");
    Assert(i[m23][2] == 6 && j[i[m23]] == 6 && 2[1[m23]] == 6, "two dimensions");
    Assert(i["0123"] == '1' && 3["0123"] == '3', "a string");
    3[ga] = 44; j[ga] += 4; i[ga]++;
    Assert(ga[3] == 44 && ga[2] == 34 && ga[1] == 21, "assignment through i[a]");
    Assert((n++)[ga] == 10 && n == 1, "the index is read once");
    Assert(pga == &ga[1] && *pga == 21, "a static address");
    Assert((i + 1)[ga] == 34 && 1[ps].x == gs[1].x, "an expression as the index");
}

char gc = -3;
unsigned char guc = 250;
int kplus = +7, kp2 = -+3;
enum { EPLUS = +4 };

void test_plus(void)
{
    int a = -9;
    long l = 70000L;
    unsigned u = 60000U;

    Assert(+a == -9 && +l == 70000L && +u == 60000U && +gc == -3 && +guc == 250, "the value");
    Assert(sizeof(+gc) == 2 && sizeof(+l) == 4 && sizeof(+'a') == 2, "the promoted type");
    Assert(kplus == 7 && kp2 == -3 && EPLUS == 4, "constants");
    Assert(a + +a == -18 && a - +a == 0 && - +a == 9 && +-a == 9, "with other operators");
    Assert(_Generic(+guc, int: 1, default: 0) == 1, "an int");
    Assert(+1.5f + 1 == 2.5f, "a float");
}

typedef int (*fn_t)(int);
typedef long (*lfn_t)(long, char);
static NI int dbl(int a) { return a * 2; }
static NI long ladd(long a, char b) { return a + b; }
int gv;
unsigned long gvl;

static NI int via(int v, unsigned u) { return ((fn_t)v)(4) + (*(fn_t)u)(5) + ((int (*)(int))u)(6); }
static NI int viap(void *p) { return ((fn_t)p)(8); }

void test_castcall(void)
{
    int  arr[3], v;
    char raw[4];

    Assert(via((int)dbl, (unsigned)dbl) == 30, "calls through an integer parameter");
    gv = (int)ladd;
    Assert(((lfn_t)gv)(100000L, 5) == 100005L, "arguments converted to the parameters");
    Assert(viap(dbl) == 16, "through void *");
    v = (int)arr; arr[1] = 77; arr[2] = 78;
    Assert(((int *)v)[1] == 77 && 2[(int *)v] == 78 && *((int *)v + 1) == 77, "subscript of a cast");
    ((int *)v)[0] = 5;
    Assert(arr[0] == 5, "a store through a cast");
    gvl = (unsigned long)(unsigned)raw;
    ((char *)gvl)[2] = 9;
    Assert(raw[2] == 9, "a long as the address");
}

struct t { int a; };
struct fwd;
struct t *file_t;

static NI int tags(int k)
{
    struct t before;
    int      r;

    before.a = k;
    {
        struct t { long b; char c; } z;

        z.b = 100000L; z.c = 3;
        r = sizeof(struct t) + z.c + (z.b == 100000L);
        {
            union t { char c[9]; int i; } u;

            u.i = 1;
            r += sizeof(u) * 10 + u.i;
        }
        r += sizeof(z) + sizeof(struct t);
    }
    return r + sizeof(struct t) * 100 + before.a;
}

static NI int tags2(void)
{
    int r = 0;

    { struct q { int i; } m; m.i = 5; r += m.i + sizeof(struct q); }
    { struct q { char c; } m; m.c = 6; r += m.c + sizeof(struct q); }
    { enum q { QA = 3 } e = QA; r += e; }
    return r;
}

static NI int tags3(void)
{
    struct list { int v; struct list *next; } a, b;     /* names itself */
    struct t;                                           /* a new one, not the file's */
    struct holder { struct t *p; int n; } h;
    struct t { char pad[3]; int far_in; } x;
    typedef struct list list_t;
    list_t *p = &a;
    int     r = 0;

    a.v = 1; b.v = 2; a.next = &b; b.next = 0;
    for ( ; p; p = p->next )
        r = r * 10 + p->v;
    h.p = &x;
    x.far_in = 30;
    return r + h.p->far_in + sizeof(*h.p) * 100;
}

void test_tags(void)
{
    struct t o;

    Assert(tags(1) == 5 + 3 + 1 + 91 + 10 + 200 + 1, "each block has its own tag");
    Assert(tags2() == 7 + 7 + 3, "sibling blocks");
    Assert(tags3() == 12 + 30 + 500, "a tag that names itself, and one completed later");
    o.a = 6; file_t = &o;
    Assert(sizeof(struct t) == 2 && file_t->a == 6, "the file's tag is as it was");
}

typedef int T;

static NI int label(int x)
{
    T y = 1;

    if ( x > 5 ) goto T;
    y = 2;
T:  x = y;
    { T T = 4; y += T; }
    return x * 10 + y;
}

void test_label(void)
{
    Assert(label(9) == 15 && label(1) == 26, "a label named as a typedef");
}

int ten1[], after = 5;
int ten1[4];
int ten2[4], ten2[];
extern int ten3[];
int ten3[3] = { 7, 8, 9 };
extern int ten3[];
int ten4[];
int ten4[] = { 1, 2, 3 };
int ten5[5];
int ten5[] = { 1, 2 };
extern char ten6[6];
extern char ten6[];
char ten6[6];
double long dl = 2.5;
long double ld = 2.5;

void test_decls(void)
{
    Assert(sizeof(ten1) == 8 && sizeof(ten2) == 8 && sizeof(ten3) == 6 && sizeof(ten4) == 6, "completed arrays");
    Assert(sizeof(ten5) == 10 && ten5[1] == 2 && ten5[4] == 0 && sizeof(ten6) == 6, "the size of the other declaration");
    memset(ten1, 0xff, sizeof(ten1));
    memset(ten2, 0xff, sizeof(ten2));
    Assert(after == 5 && ten3[0] == 7 && ten3[2] == 9 && ten4[2] == 3, "storage for all of them");
    Assert(sizeof(dl) == sizeof(ld) && dl == ld, "double long");
}

typedef int F(int);
static NI int app(int g(int), int x) { return g(x) + (*g)(1); }
static NI int app2(F g, int x) { return g(x); }
static NI int appl(long g(long, char), int x) { return (int)(g(100000L, x) - 100000L); }
static int unnamed(int (int), int);
static NI int unnamed(int g(int), int x) { return g(x); }
static NI int krfn(g, x) int g(); int x; { return g(x); }

void test_fnparam(void)
{
    int (*p)(int(int), int) = app;

    Assert(app(dbl, 5) == 12 && app2(dbl, 6) == 12 && appl(ladd, 7) == 7, "a function parameter");
    Assert(unnamed(dbl, 7) == 14 && p(dbl, 2) == 6 && krfn(dbl, 4) == 8, "unnamed, by pointer, K&R");
}

int (pa1[3]) = { 1, 2, 3 }, ((pa2)) = 4, (*pp1), pa3 = 5;
long (pl[2])[3];
static int (((pf))(int));
static NI int pf(int a) { return a + 1; }

void test_declarators(void)
{
    int  (l[2]), (*q) = l, ((*fp))(int) = pf, last = 6;
    char *s = "xyz", *t = s;

    l[1] = 9; pp1 = pa1;
    Assert(sizeof(pa1) == 6 && pa1[2] == 3 && pa2 == 4 && pa3 == 5 && pp1[1] == 2, "in parentheses, file scope");
    Assert(sizeof(pl) == 24 && sizeof(pl[0]) == 12 && sizeof(l) == 4, "sizes");
    Assert(q[1] == 9 && fp(3) == 4 && last == 6, "locals");
    Assert(q++[1] == 9 && q-- == l + 1 && t++[1] == 'y' && *t == 'y', "a step, then a subscript");
}

struct k { int a; long b; char c; };
static NI long krs(x, y) struct k x; int y; { x.a += y; return x.a + x.b + x.c; }
static NI int kr2(c, s, d) char c; struct t s; char d; { return c * 100 + s.a * 10 + d; }

void test_kr(void)
{
    struct k q;
    struct t r;

    q.a = 1; q.b = 100000L; q.c = 3; r.a = 5;
    Assert(krs(q, 2) == 100006L && q.a == 1, "a K&R struct parameter is a copy");
    Assert(kr2(1, r, 7) == 157, "between two others");
}

imp1(a) { return a + 1; }
static imp2(void) { return 6; }
static imp3(int a, char b) { return a - b; }
ivar = 3, *iptr = &ivar;
iarr[2] = { 4, 5 };
static siv = 9;
const icon = 12;
extern later;
later = 21;

static NI int implicit_locals(int n)
{
    register i, *ip = &ivar;
    auto j;
    const k = 2;
    static calls;
    register c = 1;

    j = 5;
    calls++;
    for ( i = 0; i < n; i++ )
        j += k;
    return j * 10 + calls + *ip + c;
}

void test_implicit(void)
{
    auto typed = 100000L;

    Assert(imp1(4) == 5 && imp2() == 6 && imp3(9, 2) == 7, "functions without a type");
    Assert(ivar == 3 && *iptr == 3 && iarr[1] == 5 && siv == 9 && icon == 12 && later == 21, "objects");
    Assert(implicit_locals(3) == 115 && implicit_locals(0) == 56, "locals");
    Assert(typed == 100000L && sizeof(typed) == 4, "auto with a value is still typed by it");
}

struct n3 { char n[3]; int v; };
char bc[2][3] = { 'a', 'b', 'c', 'd', 'e', 'f' };
char bs[2][4] = { "ab", { 'x', 'y' } };
struct n3 bn[2] = { 'a', 'b', 'c', 1, 'd', 'e', 'f', 2 };
struct n3 bstr = { "ab", 3 }, bpar = { ("xy"), 4 }, bbr = { { 'q' }, 5 };
struct n3 bz[2] = { 0, 1, 2, 300, 4 }, bz1[2] = { 0 };
char b3[2][2][2] = { 1, 2, 3, 4, 5, 6, 7 };
struct { int a; char c[2][2]; int z; } bmix = { 1, 'a', 'b', 'c', 'd', 9 };
struct s2 { int a, b; } bp[2] = { 0, 1, 2, 3 };

static NI int braces_local(int k)
{
    char      l[2][3] = { 'a', 'b', 'c', 'd', 'e', 'f' };
    struct n3 m[2] = { 'a', 'b', 'c', 1, 'd', 'e', k, 2 };
    char      d[2][3] = { "ab", "cd" };

    return l[1][1] == 'e' && l[0][2] == 'c' && m[0].v == 1 && m[1].v == 2 && m[1].n[2] == k && d[1][1] == 'd' && d[0][2] == 0;
}

void test_braces(void)
{
    Assert(memcmp(bc, "abcdef", 6) == 0 && memcmp(bs, "ab\0\0xy\0\0", 8) == 0, "char arrays in an array");
    Assert(memcmp(bn[0].n, "abc", 3) == 0 && bn[0].v == 1 && memcmp(bn[1].n, "def", 3) == 0 && bn[1].v == 2, "in structs");
    Assert(strcmp(bstr.n, "ab") == 0 && bstr.v == 3 && strcmp(bpar.n, "xy") == 0 && bpar.v == 4 && bbr.n[0] == 'q' && bbr.v == 5,
           "a string or braces as before");
    Assert(bz[0].n[0] == 0 && bz[0].n[2] == 2 && bz[0].v == 300 && bz[1].n[0] == 4 && bz[1].v == 0 && bz1[1].v == 0, "a zero first");
    Assert(b3[1][0][0] == 5 && b3[1][1][0] == 7 && b3[1][1][1] == 0, "three dimensions");
    Assert(bmix.a == 1 && bmix.c[1][0] == 'c' && bmix.z == 9 && bp[0].b == 1 && bp[1].a == 2 && bp[1].b == 3, "mixed");
    Assert(braces_local('z'), "local arrays");
}

wchar_t         wa[] = L"abc", wfix[5] = L"xy", wrow[2][3] = { L"ab", L"c" }, wone[] = { L"q" };
const wchar_t  *wp = L"hello", *wp2 = L"hello" + 1, *wtab[] = { L"one", L"two" };
wchar_t         wc = L'a';
unsigned short  ua[] = u"h\u00e9\u20ac";
unsigned long   Ua[] = U"a\U0001F600";
unsigned short  sur[] = u"\U0001F600";
wchar_t         joined[] = L"ab" L"cd" "ef", j2[] = "ab" L"cd";
struct { wchar_t n[3]; int v; } ws = { L"no", 6 };

static NI int wlen(const wchar_t *p) { int n = 0; while ( *p++ ) n++; return n; }

void test_wide(void)
{
    wchar_t        l[] = L"loc", l4[4] = L"z";
    const wchar_t *p = L"ptr";

    Assert(sizeof(wa) == 8 && wa[0] == 'a' && wa[2] == 'c' && wa[3] == 0, "wchar_t w[] = L\"abc\"");
    Assert(wfix[1] == 'y' && wfix[2] == 0 && wfix[4] == 0 && wrow[1][0] == 'c' && wrow[0][1] == 'b' && wone[0] == 'q', "arrays");
    Assert(wp[4] == 'o' && *wp2 == 'e' && wtab[1][2] == 'o' && wlen(wtab[0]) == 3, "pointers");
    Assert(wc == 'a' && L'\x1234' == 0x1234 && sizeof(L'a') == 2 && sizeof(U'a') == 4 && u'\xffff' == 0xffffU, "characters");
    Assert(L'\u20ac' == 0x20ac && L'é' == 0xe9, "past ASCII");
    Assert(ua[1] == 0xe9 && ua[2] == 0x20ac && ua[3] == 0 && sizeof(ua) == 8, "u\"\"");
    Assert(Ua[1] == 0x1F600UL && Ua[2] == 0 && sizeof(Ua) == 12, "U\"\"");
    Assert(sur[0] == 0xD83DU && sur[1] == 0xDE00U && sizeof(sur) == 6, "a surrogate pair");
    Assert(wlen(joined) == 6 && joined[5] == 'f' && wlen(j2) == 4 && j2[1] == 'b' && j2[2] == 'c', "joined literals");
    Assert(ws.n[1] == 'o' && ws.v == 6, "in a struct");
    Assert(l[2] == 'c' && sizeof(l) == 8 && l4[0] == 'z' && l4[3] == 0 && p[2] == 'r' && L"abc"[1] == 'b', "locals");
    Assert(wlen(L"four") == 4 && sizeof(L"abc") == 8 && sizeof(U"abc") == 16 && sizeof("a" L"b") == 6, "arguments and sizeof");
}

static NI int at(const char *p, int i) { return p[i]; }
const char *nul1 = "a\0b", *nul2 = "a\0c";

void test_nul(void)
{
    Assert(at("k\0x", 2) == 'x' && at("k\0y", 2) == 'y' && at("k", 0) == 'k', "literals that differ after a NUL");
    Assert(nul1[2] == 'b' && nul2[2] == 'c', "the same in initialisers");
}

int main(int argc, char *argv[])
{
    suite_setup("C forms that were refused");
    suite_add_test(test_arrow);
    suite_add_test(test_index);
    suite_add_test(test_plus);
    suite_add_test(test_castcall);
    suite_add_test(test_tags);
    suite_add_test(test_label);
    suite_add_test(test_decls);
    suite_add_test(test_fnparam);
    suite_add_test(test_declarators);
    suite_add_test(test_kr);
    suite_add_test(test_implicit);
    suite_add_test(test_braces);
    suite_add_test(test_wide);
    suite_add_test(test_nul);
    return suite_run();
}
