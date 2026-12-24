/* `inline` functions are spliced into their callers (ADR 0144).
 *
 * Every function marked inline has a noinline twin; the two must agree for
 * every input. Cases: argument and return widths, a void body, multiple
 * returns, a loop, a parameter that is assigned to, nesting, recursion (which
 * must stay a call), and an inlined call inside another call's arguments.
 */

#include "test.h"

static int g;

inline int add(int a, int b) { return a + b; }
__attribute__((noinline)) int add_n(int a, int b) { return a + b; }

inline char lo(int v) { return (char)v; }
inline unsigned char ulo(int v) { return (unsigned char)v; }
inline int widen(signed char c) { return c; }
inline long lng(long a, int b) { return a * 3 + b; }
inline int *bump(int *p) { return p + 1; }

inline int sign(int v)
{
    if (v < 0) return -1;
    if (v > 0) return 1;
    return 0;
}

inline int sum_to(int n)
{
    int s = 0;
    while (n > 0) { s += n; n--; }
    return s;
}

inline int clobber(int a) { a = a * 2; a++; return a; }
inline void setg(int v) { g = v; }
inline int twice(int x) { return add(x, x); }
inline int fact(int n) { return n <= 1 ? 1 : n * fact(n - 1); }
inline int pick(int s, int a, int b)
{
    switch (s) {
    case 0: return a;
    case 1: return b;
    default: return a + b;
    }
}

static int calls;
__attribute__((noinline)) int count(int v) { calls++; return v + 1; }
inline int viacall(int v) { return count(v) + count(v + 1); }
static inline int sq(int v) { return v * v; }
inline int arr_sum(int n)
{
    int a[4], i, s = 0;
    for (i = 0; i < 4; i++) a[i] = n + i;
    for (i = 0; i < 4; i++) s += a[i];
    return s;
}
inline int through(int *p) { int *q = p; *q = *q + 1; return *q; }
inline int jump(int v)
{
    int r = 0;
    if (v) goto yes;
    r = 1;
    goto done;
yes:
    r = 2;
done:
    return r;
}
inline int ucmp(unsigned char a, unsigned char b) { return a < b; }
__attribute__((noinline)) int noinl(int a) { return a + 100; }

static inline int tk(int v) { return v + 1; }
static inline int tk2(int v) { return v + 2; }
static inline int never(int v) { return v + 3; }
int (*tkp)(int) = tk;
static int use_ptr(void) { int (*p)(int) = tk2; return p(1); }

static void test_defer(void)
{
    Assert(tk(2) == 3, "static inline, called directly");
    Assert(tkp(1) == 2, "static inline, address in an initialiser");
    Assert(use_ptr() == 3, "static inline, address taken in a function");
    Assert(tk2(5) == 7, "static inline, called and address taken");
}

/* A store before a conditional branch is observable on the branch's exit path,
   even if the fall-through path stores to the same place again. */
static int sidecalls;
static int sideexit(void)
{
    int e = ((sidecalls++, 0)) && ((sidecalls++, 1));
    return e;
}

static void test_sideexit(void)
{
    sidecalls = 0;
    Assert(sideexit() == 0 && sidecalls == 1, "store before a short-circuit exit");
}

/* A static function with a single call is inlined however large, and a static
   function mentioned from inline assembly is never dropped. */
static int sg;
static int single_big(int a)
{
    int i, s = 0;
    for (i = 0; i < a; i++) {
        s += i * a;
        if (s > 1000) s -= 7;
        sg += s;
    }
    return s + sg;
}
static int single_twice(int a) { int i, s = 0; for (i = 0; i < a; i++) s += i * a; return s; }
static int single_ptr(int a) { int i, s = 0; for (i = 0; i < a; i++) s += i * a; return s; }
int (*single_fp)(int) = single_ptr;
static int single_loop(int a) { return a * 3 + 1; }
static void asm_only(void) { sg = 77; }

static int single_user(int x)
{
    int i, t = 0;
    for (i = 0; i < 3; i++) t += single_loop(i);
    return single_big(x) + single_twice(x) + single_twice(x + 1) + single_ptr(x) + t;
}

static void test_single(void)
{
    sg = 0;
    /* big(5) = 150 (s runs 0,5,15,30,50 and sg sums to 100), twice(5) = 50,
       twice(6) = 90, ptr(5) = 50, and the loop adds 1 + 4 + 7 */
    Assert(single_user(5) == 150 + 50 + 90 + 50 + 12,
           "single-call static, large body");
    Assert(single_fp(4) == 24, "single-call static whose address is taken");
    __asm__("call _asm_only");
    Assert(sg == 77, "static function used only from inline assembly");
}

/* __z88dk_fastcall and __z88dk_callee functions inline like any other: after the
   splice there is no call, so the convention has nothing to say. Each has a
   noinline twin and the two must agree. */
inline int fc_add(int a) __z88dk_fastcall;
inline int fc_add(int a) __z88dk_fastcall { return a * 3 + 1; }
__attribute__((noinline)) int fc_add_n(int a) __z88dk_fastcall { return a * 3 + 1; }
inline char fc_lo(int a) __z88dk_fastcall;
inline char fc_lo(int a) __z88dk_fastcall { return (char)(a >> 3); }
inline long fc_long(long a) __z88dk_fastcall;
inline long fc_long(long a) __z88dk_fastcall { return a + 100000L; }
inline int fc_two(int a, int b) __z88dk_fastcall;
inline int fc_two(int a, int b) __z88dk_fastcall { return a - b * 2; }
inline int cl_sum(int a, int b, int c) __z88dk_callee;
inline int cl_sum(int a, int b, int c) __z88dk_callee { return a + b * 2 + c * 3; }
__attribute__((noinline)) int cl_sum_n(int a, int b, int c) __z88dk_callee { return a + b * 2 + c * 3; }
inline void cl_set(int v, int *p) __z88dk_callee;
inline void cl_set(int v, int *p) __z88dk_callee { *p = v + 1; }
static int fc_static(int a) __z88dk_fastcall { return a ^ 0x55; }
static int cl_static(int a, int b) __z88dk_callee { return (a << 1) + b; }

static void test_conventions(void)
{
    int x = 7, y = 0, i;

    Assert(fc_add(x) == fc_add_n(x) && fc_add(x) == 22, "fastcall");
    Assert(fc_lo(0x1234) == 0x46, "fastcall, char return");
    Assert(fc_long(5L) == 100005L, "fastcall, long");
    Assert(fc_two(9, 3) == 3, "fastcall, two parameters");
    Assert(cl_sum(1, 2, 3) == cl_sum_n(1, 2, 3) && cl_sum(1, 2, 3) == 14, "callee");
    cl_set(41, &y);
    Assert(y == 42, "callee, pointer parameter");
    Assert(fc_static(0x0f) == 0x5a, "static fastcall");
    Assert(cl_static(5, 6) == 16, "static callee");
    for (i = 0; i < 4; i++)
        y += fc_add(i) + cl_sum(i, 1, 1);
    Assert(y == 42 + (1 + 4 + 7 + 10) + (5 + 6 + 7 + 8) + 0 * 0, "in a loop");
    Assert(add(fc_add(1), cl_sum(1, 1, 1)) == 4 + 6, "as arguments");
}

static void test_more(void)
{
    int x = 4, y;
    Assert(viacall(1) == 5 && calls == 2, "inline body that calls a function");
    Assert(sq(7) == 49, "static inline");
    Assert(arr_sum(1) == 10 && arr_sum(2) == 14, "local array, inlined twice");
    y = 9;
    Assert(through(&y) == 10 && y == 10, "pointer parameter written through");
    Assert(jump(0) == 1 && jump(1) == 2, "goto in an inlined body");
    Assert(ucmp(200, 100) == 0 && ucmp(100, 200) == 1, "unsigned byte parameters");
    Assert(noinl(1) == 101, "noinline");
    Assert(add(x, add(x, x)) == 12, "variable passed twice");
    {
        int i, t = 0;
        for (i = 0; i < 5; i++) t += sign(i - 2) + sq(i);
        Assert(t == 30, "inlined in a loop");
    }
}

static void test_basic(void)
{
    Assert(add(3, 4) == 7, "add");
    Assert(add(-3, 4) == 1, "add negative");
    Assert(add(1000, 2000) == add_n(1000, 2000), "add == add_n");
}

static void test_widths(void)
{
    int x = 0x1234;
    Assert(lo(x) == 0x34, "char return");
    Assert(ulo(0x1ff) == 0xff, "unsigned char return");
    Assert(widen(-5) == -5, "signed char arg widened");
    Assert(widen((signed char)200) == -56, "signed char param truncates");
    Assert(lng(100000L, 7) == 300007L, "long arg and return");
    {
        int a[3];
        Assert(bump(&a[0]) == &a[1], "pointer arg and return");
    }
}

static void test_flow(void)
{
    Assert(sign(-9) == -1 && sign(0) == 0 && sign(9) == 1, "multiple returns");
    Assert(sum_to(10) == 55, "loop");
    Assert(sum_to(0) == 0, "loop zero trips");
    Assert(pick(0, 3, 4) == 3 && pick(1, 3, 4) == 4 && pick(2, 3, 4) == 7,
           "switch");
}

static void test_args(void)
{
    int v = 5;
    Assert(clobber(v) == 11, "assigned parameter");
    Assert(v == 5, "argument not changed");
    setg(42);
    Assert(g == 42, "void body");
    Assert(twice(21) == 42, "nested inline");
    Assert(fact(5) == 120, "recursion stays a call");
    Assert(add(add(1, 2), add(3, 4)) == 10, "inline in inline arguments");
    Assert(add(sign(-4), sign(4)) == 0, "branching inline in arguments");
    Assert(add_n(2, sign(7)) == 3, "branching inline inside a real call");
}

/* An array argument decays to a pointer, so it does not stop the inlining.
   The Makefile checks that no call to an arr_* function is left. */
static unsigned char arr_tab[3][4] = { {1,2,3,4}, {5,6,7,8}, {9,10,11,12} };
struct arr_box { int tag; unsigned char key[4]; };

static inline int arr_eq(const unsigned char *a, const unsigned char *b)
{
    int i;
    for (i = 0; i < 4; i++)
        if (a[i] != b[i]) return 0;
    return 1;
}
static inline void arr_bump(unsigned char *a) { a[1] += 10; }
/* not marked: static with a single call */
static int arr_first(const unsigned char *a) { return a[0]; }

static void test_array_args(void)
{
    unsigned char local[4];
    struct arr_box box;
    int i, row = 1;

    for (i = 0; i < 4; i++) { local[i] = 5 + i; box.key[i] = 9 + i; }
    Assert(arr_eq(arr_tab[row], local) == 1, "global row and local array");
    Assert(arr_eq(arr_tab[2], box.key) == 1, "global row and member array");
    Assert(arr_eq(arr_tab[0], local) == 0, "arrays differ");
    Assert(arr_eq(arr_tab[0], (const unsigned char *)"\1\2\3\4") == 1, "row and string");
    arr_bump(local);
    Assert(local[1] == 16, "write through a local array");
    arr_bump(arr_tab[row]);
    Assert(arr_tab[1][1] == 16, "write through a global row");
    Assert(arr_first(box.key) == 9, "single call, not marked");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("inline functions");
    suite_add_test(test_basic);
    suite_add_test(test_more);
    suite_add_test(test_defer);
    suite_add_test(test_sideexit);
    suite_add_test(test_single);
    suite_add_test(test_conventions);
    suite_add_test(test_widths);
    suite_add_test(test_flow);
    suite_add_test(test_args);
    suite_add_test(test_array_args);
    return suite_run();
}
