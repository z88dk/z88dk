/* [switch-table] A word switch whose case values are dense is an indexed table
 * of targets and `jp (hl)` instead of `call l_case` or a compare chain: a bias
 * (`dec hl`, `inc hl` or `ld de,-min; add hl,de`), a bounds check, then the table.
 * The index is (v - min) & 0xFFFF, so a selector outside the range, of either
 * sign, must land on the default.
 *
 *  - zero_based  0..9: no bias.
 *  - offset1/3   1..8, 3..12: `dec hl` steps.
 *  - offset10    10..25: `ld de,-10; add hl,de`.
 *  - negative    -5..4: the range crosses zero.
 *  - negsmall    -3..8: `inc hl` steps.
 *  - gaps        0..14 without 3, 7 and 11: the holes in the table go to the default.
 *  - span255     0..254: the bounds check is `cp 255`.
 *  - full256     0..255, and off256 1000..1255: span 256, no `cp`, only the high
 *                byte of the index is tested.
 *  - wide        0..256: span 257, too wide, so not a table (the control).
 *  - far         0, 100 ... 400: sparse, so not a table either.
 *  - unsigned_hi 65520..65535 as unsigned: 16-bit wrap in the bias.
 *
 * Every shape is called through a pointer, over the range and a few values either
 * side of it, and compared with the case list worked out by hand. The size rule picks
 * the table for every shape but wide and far. A change to it that sends a shape to
 * `l_case` would leave those results unchanged, so the Makefile also counts the table
 * dispatches in the assembly (switchtable_*.ok). Every CPU builds it. _keep runs the
 * opt-out.
 */
#include "test.h"

/* a run of consecutive case labels; each case returns a value of its own */
#define VAL(n) ((int)(((n) * 3 + 1) & 0x7fff))
#define C1(n)   case (n): r = VAL(n); break;
#define C4(n)   C1(n) C1((n) + 1) C1((n) + 2) C1((n) + 3)
#define C16(n)  C4(n) C4((n) + 4) C4((n) + 8) C4((n) + 12)
#define C64(n)  C16(n) C16((n) + 16) C16((n) + 32) C16((n) + 48)
#define C256(n) C64(n) C64((n) + 64) C64((n) + 128) C64((n) + 192)

static int zero_based(int v)
{
    int r = -1;

    switch (v) {
    C4(0) C4(4) C1(8) C1(9)
    default: r = -1;
    }
    return r;
}

static int offset1(int v)
{
    int r = -1;

    switch (v) {
    C4(1) C4(5)
    }
    return r;
}

static int offset3(int v)
{
    int r = -1;

    switch (v) {
    C4(3) C4(7) C1(11) C1(12)
    default: r = -1;
    }
    return r;
}

static int offset10(int v)
{
    int r = -1;

    switch (v) {
    C16(10)
    }
    return r;
}

static int negative(int v)
{
    int r = -1;

    switch (v) {
    C4(-5) C4(-1) C1(3) C1(4)
    default: r = -1;
    }
    return r;
}

static int negsmall(int v)
{
    int r = -1;

    switch (v) {
    C4(-3) C4(1) C4(5)
    }
    return r;
}

static int gaps(int v)
{
    int r = -1;

    switch (v) {
    C1(0) C1(1) C1(2) C1(4) C1(5) C1(6) C1(8) C1(9) C1(10) C1(12) C1(13) C1(14)
    default: r = -1;
    }
    return r;
}

static int span255(int v)
{
    int r = -1;

    switch (v) {
    C64(0) C64(64) C64(128) C16(192) C16(208) C16(224)
    C4(240) C4(244) C4(248) C1(252) C1(253) C1(254)
    }
    return r;
}

static int full256(int v)
{
    int r = -1;

    switch (v) {
    C256(0)
    default: r = -1;
    }
    return r;
}

static int off256(int v)
{
    int r = -1;

    switch (v) {
    C256(1000)
    }
    return r;
}

static int wide(int v)
{
    int r = -1;

    switch (v) {
    C256(0) C1(256)
    }
    return r;
}

static int far(int v)
{
    int r = -1;

    switch (v) {
    C1(0) C1(100) C1(200) C1(300) C1(400)
    default: r = -1;
    }
    return r;
}

static int unsigned_hi(unsigned v)
{
    int r = -1;

    switch (v) {
    C16(65520u)
    default: r = -1;
    }
    return r;
}

/* what the switch must return: the case's own value, or -1. The cases are lo..hi
   every `step`, and with `hole` set, every hole'th one is left out. */
static int want(long v, long lo, long hi, long step, long hole)
{
    if (v >= lo && v <= hi && (v - lo) % step == 0
        && (hole == 0 || ((v - lo) / step) % hole != hole - 1))
        return VAL(v);
    return -1;
}

static const int probes[] = {
    0, 1, -1, 2, 3, 255, 256, 257, 1000, 1255, 1256, 0x7fff, (int)0x8000, -256, -255,
};

static void check(int (*f)(int), long lo, long hi, long step, long hole, const char *name)
{
    long v;
    unsigned i;

    for (v = lo - 4; v <= hi + 4; v++)
        Assert(f((int)v) == want(v, lo, hi, step, hole), name);
    for (i = 0; i < sizeof(probes) / sizeof(probes[0]); i++)
        Assert(f(probes[i]) == want(probes[i], lo, hi, step, hole), name);
}

static void test_zero_based(void) { check(zero_based, 0, 9, 1, 0, "zero_based"); }
static void test_offset1(void)    { check(offset1, 1, 8, 1, 0, "offset1"); }
static void test_offset3(void)    { check(offset3, 3, 12, 1, 0, "offset3"); }
static void test_offset10(void)   { check(offset10, 10, 25, 1, 0, "offset10"); }
static void test_negative(void)   { check(negative, -5, 4, 1, 0, "negative"); }
static void test_negsmall(void)   { check(negsmall, -3, 8, 1, 0, "negsmall"); }
static void test_gaps(void)       { check(gaps, 0, 14, 1, 4, "gaps"); }
static void test_span255(void)    { check(span255, 0, 254, 1, 0, "span255"); }
static void test_full256(void)    { check(full256, 0, 255, 1, 0, "full256"); }
static void test_off256(void)     { check(off256, 1000, 1255, 1, 0, "off256"); }
static void test_wide(void)
{
    check(wide, 0, 256, 1, 0, "wide");
}
static void test_far(void)        { check(far, 0, 400, 100, 0, "far"); }

static void test_unsigned_hi(void)
{
    unsigned long v;
    unsigned u;

    for (v = 65500UL; v <= 65535UL; v++) {
        u = (unsigned)v;
        Assert(unsigned_hi(u) == (v >= 65520UL ? VAL(v) : -1), "unsigned_hi");
    }
    for (u = 0; u < 20; u++)
        Assert(unsigned_hi(u) == -1, "unsigned_hi low");
    Assert(unsigned_hi(32768u) == -1, "unsigned_hi 0x8000");
    Assert(unsigned_hi(256u) == -1, "unsigned_hi 256");
}

int suite_switchtable(void)
{
    suite_setup("switch-table");
    suite_add_test(test_zero_based);
    suite_add_test(test_offset1);
    suite_add_test(test_offset3);
    suite_add_test(test_offset10);
    suite_add_test(test_negative);
    suite_add_test(test_negsmall);
    suite_add_test(test_gaps);
    suite_add_test(test_span255);
    suite_add_test(test_full256);
    suite_add_test(test_off256);
    suite_add_test(test_wide);
    suite_add_test(test_far);
    suite_add_test(test_unsigned_hi);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    res += suite_switchtable();
    exit(res);
}
