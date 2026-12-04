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
    return suite_run();
}
