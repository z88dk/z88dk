/* C23 features in 80cc: [[attributes]] / __attribute__ on declarations,
 * statements and function types, bool/true/false/nullptr, constexpr,
 * static_assert, digit separators. The z88dk attributes map onto the
 * __z88dk_* / __LIB__ keyword modifiers; the Makefile rule also diffs the
 * asm of the attribute spelling against the keyword spelling. */
#include "test.h"
#include <string.h>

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

static bool g_flag;
static bool g_arr[3];

/* b op= x and ++b / b-- on a bool leave 0 or 1 */
static void bool_update(void)
{
    bool b = 0, c = 1;
    struct { bool f; int pad; } s = { 0, 0 };
    bool *p = &b;
    int  big = 256, i = 1;

    b += 256;      assertEqual(b, 1);
    b = 0; b += 2; assertEqual(b, 1);
    b = 0; b |= 256; assertEqual(b, 1);
    b = 1; b &= 256; assertEqual(b, 0);
    b = 1; b ^= 1;  assertEqual(b, 0);
    b = 1; b ^= 256; assertEqual(b, 1);
    b = 1; b -= 1;  assertEqual(b, 0);
    b = 0; b -= 1;  assertEqual(b, 1);
    b = 1; b *= 256; assertEqual(b, 1);
    b = 1; b *= 0;   assertEqual(b, 0);
    b = 1; b *= 3;  assertEqual(b, 1);
    b = 1; b /= 2;  assertEqual(b, 0);
    b = 1; b <<= 8; assertEqual(b, 1);
    b = 1; b >>= 1; assertEqual(b, 0);
    b = 0; b += big; assertEqual(b, 1);

    b = 0; ++b;    assertEqual(b, 1);
    ++b;           assertEqual(b, 1);
    b = 0; b++;    assertEqual(b, 1);
    b = 1; --b;    assertEqual(b, 0);
    b = 1; b--;    assertEqual(b, 0);
    b = 0; b--;    assertEqual(b, 1);
    c = 0; assertEqual(++c, 1);

    s.f = 0; s.f += 256; assertEqual(s.f, 1);
    s.f++;               assertEqual(s.f, 1);
    g_flag = 0; g_flag += 512; assertEqual(g_flag, 1);
    g_arr[i] = 0; g_arr[i] += 256; assertEqual(g_arr[1], 1);
    g_arr[i]--; assertEqual(g_arr[1], 0);
    *p = 0; *p += 256; assertEqual(b, 1);
}

struct Ty { int a; char b; };
static int ty_global = 3;
static long ty_lglobal = 4;

/* typeof takes the type of a type name or of an unevaluated expression */
static void typeof_types(void)
{
    int a = 5; long l = 6; char c = 7; const int k = 8;
    int arr[4];
    struct Ty s = { 1, 2 };
    int side = 0;
    typeof(a) t1 = 9;
    typeof(l) t2 = 9;
    typeof(c) t3 = 9;
    typeof(a + l) t4 = 9;
    typeof(&a) t5 = &a;
    typeof(s) t6;
    typeof(int) t7 = 4;
    typeof(ty_global) t8 = 8;
    typeof(a * 2L) t9 = 3;
    typeof(arr) t10;
    typeof(k) t11 = 1;              /* keeps the const of k */
    typeof_unqual(k) t12 = 2;
    __typeof__(l) t13 = 2;
    typeof(side++) t14 = 0;

    t6.a = 1;
    assertEqual((int)sizeof(t1), 2); assertEqual((int)sizeof(t2), 4);
    assertEqual((int)sizeof(t3), 1); assertEqual((int)sizeof(t4), 4);
    assertEqual((int)sizeof(t5), 2); assertEqual((int)sizeof(t6), 3);
    assertEqual((int)sizeof(t7), 2); assertEqual((int)sizeof(t8), 2);
    assertEqual((int)sizeof(t9), 4); assertEqual((int)sizeof(t10), 8);
    assertEqual((int)sizeof(t12), 2); assertEqual((int)sizeof(t13), 4);
    assertEqual(*t5, 5);
    assertEqual(t1 + t2, 18);
    assertEqual(side, 0);           /* the expression is not evaluated */
    t12 = 3;                        /* unqualified: assignable */
    assertEqual(t12, 3);
    (void)t11; (void)t14; (void)ty_lglobal;
}

/* auto: the variable takes the type of its initialiser */
static void auto_inference(void)
{
    int a = 5; long l = 6; char c = 7;
    auto x1 = 1;
    auto x2 = 100000L;
    auto x3 = 'c';
    auto x4 = &a;
    auto x5 = l;
    auto x6 = c;
    auto x7 = (char)3;
    auto x8 = a + l;
    auto x9 = (unsigned char)200;
    assertEqual((int)sizeof(x1), 2); assertEqual((int)sizeof(x2), 4);
    assertEqual((int)sizeof(x3), 2); assertEqual((int)sizeof(x4), 2);
    assertEqual((int)sizeof(x5), 4); assertEqual((int)sizeof(x6), 1);
    assertEqual((int)sizeof(x7), 1); assertEqual((int)sizeof(x8), 4);
    assertEqual(x1, 1); assertEqual((int)(x2 / 1000), 100);
    assertEqual(x3, 'c'); assertEqual(*x4, 5); assertEqual((int)x5, 6);
    assertEqual(x6, 7); assertEqual(x7, 3); assertEqual((int)x8, 11);
    assertEqual(x9, 200);       /* the signedness comes along */
    x1 = 7; *x4 = 9;
    assertEqual(x1, 7); assertEqual(a, 9);
}

/* u8 strings are the plain bytes, u8 character constants are unsigned char */
static void u8_literals(void)
{
    const char *s = u8"h\xc3\xa9llo";
    auto c = u8'A';
    auto top = u8'\x7f';
    assertEqual((int)strlen(s), 6);
    assertEqual(strcmp(s, "h\xc3\xa9llo"), 0);
    assertEqual((int)sizeof(c), 1);
    assertEqual(c, 65);
    assertEqual(top, 127);
    assertEqual(u8'a' + 1, 98);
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
    suite_add_test(u8_literals);
    suite_add_test(bool_conversion);
    suite_add_test(bool_update);
    suite_add_test(typeof_types);
    suite_add_test(auto_inference);
    suite_add_test(enums);
    suite_add_test(local_constants);
    return suite_run();
}
