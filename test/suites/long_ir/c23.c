/* C23 features in 80cc: [[attributes]] / __attribute__ on declarations,
 * statements and function types, bool/true/false/nullptr, constexpr,
 * static_assert, digit separators. The z88dk attributes map onto the
 * __z88dk_* / __LIB__ keyword modifiers; the Makefile rule also diffs the
 * asm of the attribute spelling against the keyword spelling. */
#include "test.h"

static_assert(sizeof(int) == 2 || sizeof(int) == 4);
_Static_assert(1, "still accepted");

constexpr int K = 3;
static int arr[K];

[[nodiscard]] static int plus1(int x) { return x + 1; }
[[maybe_unused, deprecated("unused")]] static int never_called(void) { return 0; }
[[vendor::unknown(1, (2), "x")]] static int vendor_attr;
static int after_name [[maybe_unused]] = 5;
static int __attribute__((unused)) gnu_unused = 6;

[[noreturn]] static void stop(void) { for (;;) ; }

/* Definitions carrying a calling-convention attribute */
[[z88dk::fastcall]] static int fc_twice(int x) { return x + x; }
static int fc_thrice(int x) [[z88dk::fastcall]] { return x + x + x; }
static int __attribute__((fastcall)) fc_four(int x) { return x * 4; }

static void attributes(void)
{
    [[maybe_unused]] int unused = 1;
    int v = 2;
    switch (v) {
    case 2: v++; [[fallthrough]];
    case 3: v++; break;
    }
    assertEqual(v, 4);
    assertEqual(plus1(1), 2);
    assertEqual(after_name, 5);
    assertEqual(gnu_unused, 6);
    assertEqual(fc_twice(4), 8);
    assertEqual(fc_thrice(3), 9);
    assertEqual(fc_four(3), 12);
    (void)stop; (void)vendor_attr;
}

static bool g_true = true;
static char *g_null = nullptr;
static struct { char *p; int b; } g_s = { nullptr, true };

static void keywords(void)
{
    assertEqual(g_true, 1);
    assertEqual(g_null == nullptr, 1);
    assertEqual(g_s.b, 1);
    bool t = true, f = false;
    char *p = nullptr;
    void (*fp)(void) = nullptr;
    assertEqual(t, 1);
    assertEqual(f, 0);
    assertEqual(p == nullptr, 1);
    assertEqual(fp == nullptr, 1);
    assertEqual(!p, 1);
    assertEqual(sizeof(bool), 1);
    assertEqual((int)sizeof(arr) / (int)sizeof(arr[0]), K);
}

#if 1'000 == 1000
static const int sep_in_if = 1;
#else
static const int sep_in_if = 0;
#endif

enum Small : unsigned char { S0, S1 = 200 };
enum Big : long { B0 = 70000L };
enum Neg : signed char { N0 = -3 };
enum Fwd : unsigned char;
enum Fwd : unsigned char { F0 = 9 };
struct Packed { enum Small a; enum Small b; };

/* enum E : type gives the enum its own size and signedness */
static void enums(void)
{
    enum Small s = S1;
    enum Big b = B0;
    enum Neg n = N0;
    struct Packed p = { S0, S1 };
    assertEqual((int)sizeof(enum Small), 1);
    assertEqual((int)sizeof(enum Big), 4);
    assertEqual((int)sizeof(struct Packed), 2);
    assertEqual((int)s, 200);
    assertEqual((int)(b / 1000), 70);
    assertEqual((int)n, -3);
    assertEqual(p.b, 200);
    assertEqual(F0, 9);
}

enum Plain { PL0, PL1 = 200 };

/* enum constants and the C23 constants inside a local aggregate initialiser */
static void local_constants(void)
{
    struct { int a, b; } e = { PL0, PL1 };
    int arr[3] = { PL1, PL0, PL1 };
    struct { char *p; int b; bool t; } c = { nullptr, true, false };
    assertEqual(e.a, 0); assertEqual(e.b, 200);
    assertEqual(arr[0], 200); assertEqual(arr[1], 0); assertEqual(arr[2], 200);
    assertEqual(c.p == nullptr, 1); assertEqual(c.b, 1); assertEqual(c.t, 0);
}

static bool g_big = 256;                     /* low byte is 0, but the value is true */
static bool g_five = 5;
static bool g_zero = 0;
static bool g_ptr_t = (bool)(void *)0x1234;

static bool to_bool(int x) { return x; }
static int  from_bool(bool b) { return b; }
static bool pass_bool(bool b) { return b; }

/* Converting to bool gives 0 or 1, not the low byte of the value */
static void bool_conversion(void)
{
    bool a = 256, b = 5, c = 0, d;
    int  big = 512;
    long lg = 65536L;
    char *p = "x", *np = nullptr;
    struct { bool f; int pad; } s;
    bool arr[2] = { 3, 0 };

    assertEqual(a, 1); assertEqual(b, 1); assertEqual(c, 0);
    d = 768;                 assertEqual(d, 1);
    d = big;                 assertEqual(d, 1);
    d = lg;                  assertEqual(d, 1);
    d = p;                   assertEqual(d, 1);
    d = np;                  assertEqual(d, 0);
    d = 0;                   assertEqual(d, 0);
    s.f = 7;                 assertEqual(s.f, 1);
    arr[1] = 256;            assertEqual(arr[1], 1);
    assertEqual(arr[0], 1);
    assertEqual((bool)256, 1);
    assertEqual((bool)big, 1);
    assertEqual((bool)np, 0);
    assertEqual(to_bool(256), 1);
    assertEqual(to_bool(0), 0);
    assertEqual(from_bool(256), 1);
    assertEqual(from_bool(0), 0);
    assertEqual(pass_bool(512), 1);
    assertEqual(g_big, 1); assertEqual(g_five, 1); assertEqual(g_zero, 0);
    assertEqual(g_ptr_t, 1);
}

static void literals(void)
{
    assertEqual(sep_in_if, 1);
    assertEqual(1'000, 1000);
    assertEqual(0x7'F, 127);
    assertEqual(0b1'01, 5);
    assertEqual((long)1'000'000L, 1000000L);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("C23 features");
    suite_add_test(attributes);
    suite_add_test(keywords);
    suite_add_test(literals);
    suite_add_test(bool_conversion);
    suite_add_test(enums);
    suite_add_test(local_constants);
    return suite_run();
}
