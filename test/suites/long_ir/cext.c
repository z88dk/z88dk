/* Small C2y/C23/GNU additions: case ranges, `a ?: b`, repeated qualifiers, _Thread_local,
   the 0o octal prefix, \x{...} and \o{...} escapes, and hexadecimal floating constants. */
#include "test.h"

static int calls;
static int counted(int v) { calls++; return v; }
static long lcounted(long v) { calls++; return v; }

static int classify(int c)
{
    switch (c) {
    case 'a' ... 'z': return 1;
    case 'A' ... 'Z': return 2;
    case '0' ... '9': return 3;
    case '_':         return 4;
    case -3 ... -1:   return 5;
    case 150 ... 150: return 6;
    case 200 ... 203:
    case 210 ... 211: return 7;
    default:          return 0;
    }
}

static int fall(int v)
{
    int r = 0;
    switch (v) {
    case 1 ... 3: r += 1;
    case 4 ... 5: r += 10; break;
    default: r = -1;
    }
    return r;
}

static _Thread_local int tl = 3;
static thread_local int tl2 = 4;

static const const int cc = 5;
static volatile const volatile int vcv = 6;
static int const const ic = 7;

static const double halves = 0x1.8p1;

static int test_elvis_chain(int a, int b, int c) { return a ?: b ?: c; }

static void test_cext(void)
{
    int i, z = 0, n = 9;
    int *p = &n, *q = 0;
    long big = 0x12345L, zero = 0;

    /* case ranges */
    Assert(classify('a') == 1 && classify('m') == 1 && classify('z') == 1, "a-z");
    Assert(classify('`') == 0 && classify('{') == 0, "just outside a-z");
    Assert(classify('A') == 2 && classify('Z') == 2 && classify('0') == 3 && classify('9') == 3, "A-Z, 0-9");
    Assert(classify('_') == 4, "single case beside ranges");
    Assert(classify(-3) == 5 && classify(-2) == 5 && classify(-1) == 5 && classify(-4) == 0 && classify(0) == 0, "negative range");
    Assert(classify(150) == 6 && classify(149) == 0 && classify(151) == 0, "one-value range");
    Assert(classify(200) == 7 && classify(203) == 7 && classify(204) == 0 && classify(210) == 7 && classify(211) == 7, "two ranges, one body");
    Assert(fall(2) == 11 && fall(4) == 10 && fall(6) == -1, "fallthrough between ranges");

    /* a ?: b */
    Assert((3 ?: 5) == 3 && (0 ?: 5) == 5, "constants");
    Assert((n ?: 5) == 9 && (z ?: 5) == 5, "variables");
    calls = 0;
    Assert((counted(4) ?: 8) == 4 && calls == 1, "operand evaluated once (true)");
    calls = 0;
    Assert((counted(0) ?: 8) == 8 && calls == 1, "operand evaluated once (false)");
    Assert((p ?: &z) == p && (q ?: &z) == &z, "pointers");
    Assert((big ?: 7L) == 0x12345L && (zero ?: 7L) == 7L, "long");
    calls = 0;
    Assert((lcounted(0x10000L) ?: 3L) == 0x10000L && calls == 1, "long call, once");
    Assert(test_elvis_chain(0, 0, 9) == 9 && test_elvis_chain(0, 4, 9) == 4 && test_elvis_chain(2, 4, 9) == 2, "chain");
    i = 0;
    Assert((i++ ?: 10) == 10 && i == 1, "side effect on the operand, once");
    Assert((n ?: 0) + (z ?: 2) == 11, "inside an expression");

    /* _Thread_local */
    tl++; tl2++;
    Assert(tl == 4 && tl2 == 5, "_Thread_local and thread_local");

    /* repeated qualifiers */
    Assert(cc == 5 && vcv == 6 && ic == 7, "repeated const and volatile");

    /* 0o and delimited escapes */
    Assert(0o17 == 15 && 0O17 == 15 && 0o0 == 0 && 0o777 == 511, "0o prefix");
    Assert('\x{41}' == 65 && '\x{0041}' == 65 && '\x{7f}' == 127, "\\x{}");
    Assert('\o{101}' == 65 && '\o{0101}' == 65 && '\o{7}' == 7, "\\o{}");
    Assert("\x{41}\o{102}\x43"[0] == 'A' && "\x{41}\o{102}\x43"[1] == 'B' && "\x{41}\o{102}\x43"[2] == 'C', "in a string");

    /* hexadecimal floating constants */
    Assert((int)0x1.8p3 == 12, "0x1.8p3");
    Assert((int)0x1p4 == 16 && (int)0x10p0 == 16 && (int)0xAp0 == 10, "no fraction, and integer digits");
    Assert((int)(0x1p-2 * 8) == 2, "negative exponent");
    Assert((int)(0x.8p1 * 4) == 4, "no integer digits");
    Assert((int)(halves * 4) == 12, "a double object");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Small syntax additions");
    suite_add_test(test_cext);
    return suite_run();
}
