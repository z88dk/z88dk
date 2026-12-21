#include "test.h"

/* Unsigned-char cast of +. 200+200 is 400, so the truncated result is 144.
   200+56 is 256, so the truncated result is 0 and the int result is not. */

static unsigned char gs, gb, gc;
static signed char gsc, gsb;
static volatile unsigned char gv;
static int gacc;
static int gcalls;
static unsigned char buf[8];
static unsigned char *gp;
static struct { unsigned char m; } gst;
static struct { unsigned char g; } gnode, *gsp;

static unsigned char bump(void)
{
    gcalls++;
    return 200;
}

unsigned char add_global(void)
{
    return (unsigned char)(gs + gb);
}

/* A widened static unsigned char must stay the byte. A bare ld hl,(nn)
   would take the next global as H. */
int add_widen(void)
{
    return gs;
}

unsigned char add_local(unsigned char x, unsigned char y)
{
    unsigned char a;
    unsigned char b;

    a = x;
    b = y;
    return (unsigned char)(a + b);
}

unsigned char add_ptr(void)
{
    return (unsigned char)(gs + *gp);
}

unsigned char add_post(void)
{
    return (unsigned char)(gs + *gp++);
}

unsigned char add_idx(void)
{
    return (unsigned char)(gs + buf[gb]);
}

unsigned char add_mem(void)
{
    return (unsigned char)(gs + gst.m);
}

unsigned char add_vol(void)
{
    return (unsigned char)(gv + gb);
}

unsigned char add_paren(void)
{
    return (unsigned char)((gs + gb));
}

unsigned char add_comma_keep(void)
{
    return (unsigned char)(gc, gs + gb);
}

unsigned char add_call_left(void)
{
    return (unsigned char)(bump() + gb);
}

unsigned char add_call_right(void)
{
    return (unsigned char)(gs + bump());
}

unsigned char add_chain(void)
{
    return (unsigned char)(gs + gb + gc);
}

unsigned char add_const(void)
{
    return (unsigned char)(gs + 300);
}

unsigned char add_lit(void)
{
    return (unsigned char)(gs + 65);
}

int add_acc(void)
{
    int acc;

    acc = 200;
    acc = acc + gb;
    return acc;
}

unsigned char add_signed(void)
{
    return (unsigned char)(gsc + gsb);
}

unsigned char add_cmp(void)
{
    return (unsigned char)(gs + gb > 255);
}

unsigned char add_cmpparen(void)
{
    return (unsigned char)((gs + gb) > 255);
}

unsigned char add_and(int f)
{
    return (unsigned char)(f && (gs + gb));
}

int add_assign(void)
{
    gacc = (unsigned char)(gacc = gs + gb);
    return gacc;
}

int add_assign_full(void)
{
    (void)(unsigned char)(gacc = gs + gb);
    return gacc;
}

unsigned char add_nocast(void)
{
    gs = gs + gb;
    return gs;
}

unsigned char add_shift(void)
{
    return (unsigned char)((gs + gb) >> 8);
}

unsigned char add_sub(void)
{
    return (unsigned char)(gs - gb);
}

int add_outer(void)
{
    return (unsigned char)(gs + gb) + gc;
}

int add_wide(void)
{
    int t;

    t = gs + gb;
    return t;
}

unsigned char add_later(void)
{
    int t;

    t = gs + gb;
    return (unsigned char)t;
}

unsigned char add_tern(int c)
{
    return (unsigned char)(c ? 1L : gs + gb);
}

unsigned char add_comma_drop(void)
{
    /* + 0: 80cc dereferences a bare unsigned-char comma result. */
    return (unsigned char)(gs + gb, gc + 0);
}

static unsigned char take(unsigned char v)
{
    return v;
}

unsigned char add_arg(void)
{
    return take((unsigned char)(gs + gb));
}

/* ! reads the whole int sum. - and ~ keep only the low byte. */
int add_bang(void)
{
    return (unsigned char)(!(gs + gb));
}

int add_bang_group(void)
{
    return (unsigned char)(!((gs + gb)));
}

int add_bang_dbl(void)
{
    return (unsigned char)(!!(gs + gb));
}

int add_bang_mem(void)
{
    return (unsigned char)(!(gsp->g + gb));
}

int add_bang_ptr(void)
{
    return (unsigned char)(!(*gp + gb));
}

int add_bang_local(unsigned char x, unsigned char y)
{
    unsigned char a;
    unsigned char b;

    a = x;
    b = y;
    return (unsigned char)(!(a + b));
}

unsigned char add_neg(void)
{
    return (unsigned char)(-(gs + gb));
}

unsigned char add_com(void)
{
    return (unsigned char)(~(gs + gb));
}

/* ! of an inner cast-add, inside a larger unsigned-char cast operand. */
int add_bang_nest(void)
{
    return (unsigned char)(gc + !((unsigned char)(gs + gb)));
}

unsigned char add_sum(unsigned char *p, int n)
{
    unsigned char s;
    int i;

    s = 0;
    for (i = 0; i < n; i++)
        s = (unsigned char)(s + p[i]);
    return s;
}

/* A full-int operator on the left reads HL before docast. */
unsigned char add_eq(void)
{
    return (unsigned char)(0 == (gs + gb));
}

unsigned char add_eq_u(void)
{
    return (unsigned char)(0 == gs + gb);
}

unsigned char add_ne(void)
{
    return (unsigned char)(0 != (gs + gb));
}

unsigned char add_ne_u(void)
{
    return (unsigned char)(0 != gs + gb);
}

unsigned char add_lt(void)
{
    return (unsigned char)(1000 < (gs + gb));
}

unsigned char add_lt_u(void)
{
    return (unsigned char)(1000 < gs + gb);
}

unsigned char add_gt(void)
{
    return (unsigned char)(300 > (gs + gb));
}

unsigned char add_le(void)
{
    return (unsigned char)(1 <= (gs + gb));
}

unsigned char add_ge(void)
{
    return (unsigned char)(0 >= (gs + gb));
}

unsigned char add_div(void)
{
    return (unsigned char)(256 / (gs + gb));
}

unsigned char add_mod(void)
{
    return (unsigned char)(10 % (gs + gb));
}

unsigned char add_shl(void)
{
    return (unsigned char)(1 << (gs + gb));
}

unsigned char add_shr(void)
{
    return (unsigned char)(8 >> (gs + gb));
}

/* * and & keep the low byte. The product and the mask are the locks. */
unsigned char add_mul(void)
{
    return (unsigned char)(100 * (gs + gb));
}

unsigned char add_band(void)
{
    return (unsigned char)(255 & (gs + gb));
}

unsigned char add_band_u(void)
{
    return (unsigned char)(255 & gs + gb);
}

/* The add sits under * on the left of a later full-int operator. */
unsigned char add_mul_eq(void)
{
    return (unsigned char)(2 * (gs + gb) == 4);
}

unsigned char add_mul_gt(void)
{
    return (unsigned char)((100 * (gs + gb)) > 255);
}

unsigned char add_mul_lhs(void)
{
    return (unsigned char)((gs + gb) * 2 == 4);
}

unsigned char add_eq_mul(void)
{
    return (unsigned char)(0 == 2 * (gs + gb));
}

static void test_fire(void)
{
    gs = 200;
    gb = 200;
    assertEqual(add_global(), 144);
    gs = 200;
    gb = 56;
    assertEqual(add_global(), 0);
    gs = 255;
    gb = 1;
    assertEqual(add_global(), 0);
    gs = 1;
    gb = 2;
    assertEqual(add_global(), 3);
    gs = 0;
    gb = 0;
    assertEqual(add_global(), 0);
    gs = 200;
    gb = 56;
    assertEqual(add_widen(), 200);
    gs = 1;
    gb = 255;
    assertEqual(add_widen(), 1);
    gs = 128;
    gb = 128;
    assertEqual(add_global(), 0);
    assertEqual(add_local(200, 200), 144);
    assertEqual(add_local(255, 2), 1);
    assertEqual(add_local(0, 7), 7);

    buf[0] = 200;
    gp = buf;
    gs = 56;
    assertEqual(add_ptr(), 0);
    gp = buf;
    assertEqual(add_post(), 0);
    assertEqual(gp, buf + 1);

    gb = 3;
    buf[3] = 40;
    gs = 20;
    assertEqual(add_idx(), 60);
    gst.m = 7;
    gs = 9;
    assertEqual(add_mem(), 16);
    gv = 200;
    gb = 56;
    assertEqual(add_vol(), 0);
    gv = 1;
    gb = 2;
    assertEqual(add_vol(), 3);
    gs = 200;
    gb = 200;
    assertEqual(add_paren(), 144);
    gc = 7;
    assertEqual(add_comma_keep(), 144);
    gs = 10;
    gb = 20;
    gc = 7;
    assertEqual(add_comma_drop(), 7);

    gcalls = 0;
    gb = 56;
    assertEqual(add_call_left(), 0);
    assertEqual(gcalls, 1);
    gcalls = 0;
    gs = 56;
    assertEqual(add_call_right(), 0);
    assertEqual(gcalls, 1);

    buf[0] = 200;
    buf[1] = 200;
    buf[2] = 200;
    assertEqual(add_sum(buf, 3), 88);
    buf[0] = 1;
    buf[1] = 2;
    buf[2] = 3;
    buf[3] = 255;
    assertEqual(add_sum(buf, 4), 5);
    gs = 200;
    gb = 200;
    assertEqual(add_arg(), 144);
}

static void test_nofire(void)
{
    gs = 200;
    gb = 200;
    gc = 200;
    assertEqual(add_chain(), 88);
    gs = 200;
    gb = 100;
    gc = 50;
    assertEqual(add_chain(), 94);
    gs = 200;
    assertEqual(add_const(), 244);
    gs = 0;
    assertEqual(add_const(), 44);
    gs = 255;
    assertEqual(add_const(), 43);
    gs = 200;
    assertEqual(add_lit(), 9);
    gs = 1;
    assertEqual(add_lit(), 66);

    gb = 200;
    assertEqual(add_acc(), 400);
    gb = 1;
    assertEqual(add_acc(), 201);

    gsc = -1;
    gsb = -1;
    assertEqual(add_signed(), 254);
    gsc = -128;
    gsb = -128;
    assertEqual(add_signed(), 0);
    gsc = 100;
    gsb = -1;
    assertEqual(add_signed(), 99);

    gs = 200;
    gb = 200;
    assertEqual(add_cmp(), 1);
    assertEqual(add_cmpparen(), 1);
    gs = 1;
    gb = 1;
    assertEqual(add_cmp(), 0);
    assertEqual(add_cmpparen(), 0);
    gs = 200;
    gb = 56;
    assertEqual(add_and(1), 1);
    gs = 0;
    gb = 0;
    assertEqual(add_and(1), 0);
    gs = 200;
    gb = 200;
    assertEqual(add_and(0), 0);

    gs = 200;
    gb = 200;
    gacc = 0;
    assertEqual(add_assign_full(), 400);
    assertEqual(add_assign(), 144);
    assertEqual(gacc, 144);

    gs = 200;
    gb = 56;
    assertEqual(add_nocast(), 0);
    assertEqual(gs, 0);
    gs = 10;
    gb = 20;
    assertEqual(add_nocast(), 30);

    gs = 200;
    gb = 200;
    assertEqual(add_shift(), 1);
    gs = 1;
    gb = 2;
    assertEqual(add_shift(), 0);
    gs = 255;
    gb = 255;
    assertEqual(add_shift(), 1);

    gs = 0;
    gb = 1;
    assertEqual(add_sub(), 255);
    gs = 5;
    gb = 3;
    assertEqual(add_sub(), 2);

    gs = 200;
    gb = 200;
    gc = 10;
    assertEqual(add_outer(), 154);
    gs = 1;
    gb = 2;
    gc = 3;
    assertEqual(add_outer(), 6);

    gs = 200;
    gb = 200;
    assertEqual(add_wide(), 400);
    assertEqual(add_later(), 144);
    assertEqual(add_tern(0), 144);
    assertEqual(add_tern(1), 1);
    gs = 200;
    gb = 56;
    assertEqual(add_tern(0), 0);
    gs = 1;
    gb = 2;
    assertEqual(add_tern(0), 3);

    gs = 0;
    gb = 0;
    assertEqual(add_eq(), 1);
    assertEqual(add_eq_u(), 1);
    assertEqual(add_ne(), 0);
    assertEqual(add_ne_u(), 0);
    assertEqual(add_gt(), 1);
    assertEqual(add_le(), 0);
    assertEqual(add_ge(), 1);
    assertEqual(add_eq_mul(), 1);
    gs = 200;
    gb = 200;
    assertEqual(add_eq(), 0);
    assertEqual(add_eq_u(), 0);
    assertEqual(add_ne(), 1);
    assertEqual(add_lt(), 0);
    assertEqual(add_lt_u(), 0);
    assertEqual(add_gt(), 0);
    assertEqual(add_mul(), 64);
    assertEqual(add_band(), 144);
    assertEqual(add_band_u(), 144);
    assertEqual(add_mul_eq(), 0);
    gs = 200;
    gb = 56;
    assertEqual(add_eq(), 0);
    assertEqual(add_ne(), 1);
    assertEqual(add_lt(), 0);
    assertEqual(add_lt_u(), 0);
    assertEqual(add_gt(), 1);
    assertEqual(add_div(), 1);
    gs = 2;
    gb = 2;
    assertEqual(add_mod(), 2);
    assertEqual(add_div(), 64);
    gs = 1;
    gb = 1;
    assertEqual(add_shl(), 4);
    assertEqual(add_shr(), 2);
    assertEqual(add_mul_eq(), 1);
    assertEqual(add_mul_lhs(), 1);
    assertEqual(add_mul_gt(), 0);
    assertEqual(add_eq_mul(), 0);
    gs = 1;
    gb = 2;
    assertEqual(add_mul_gt(), 1);
}

static void test_unary(void)
{
    gs = 0;
    gb = 0;
    assertEqual(add_bang(), 1);
    assertEqual(add_bang_group(), 1);
    assertEqual(add_bang_dbl(), 0);
    assertEqual(add_neg(), 0);
    assertEqual(add_com(), 255);

    gs = 200;
    gb = 56;
    assertEqual(add_bang(), 0);
    assertEqual(add_bang_group(), 0);
    assertEqual(add_bang_dbl(), 1);
    assertEqual(add_neg(), 0);
    assertEqual(add_com(), 255);

    gs = 200;
    gb = 200;
    assertEqual(add_bang(), 0);
    assertEqual(add_neg(), 112);
    assertEqual(add_com(), 111);

    gs = 1;
    gb = 2;
    assertEqual(add_bang(), 0);
    assertEqual(add_neg(), 253);
    assertEqual(add_com(), 252);

    gsp = &gnode;
    gnode.g = 0;
    gb = 0;
    assertEqual(add_bang_mem(), 1);
    gnode.g = 200;
    gb = 56;
    assertEqual(add_bang_mem(), 0);

    buf[0] = 0;
    gp = buf;
    gb = 0;
    assertEqual(add_bang_ptr(), 1);
    buf[0] = 200;
    gp = buf;
    gb = 56;
    assertEqual(add_bang_ptr(), 0);

    assertEqual(add_bang_local(0, 0), 1);
    assertEqual(add_bang_local(200, 56), 0);

    gs = 0;
    gb = 0;
    gc = 0;
    assertEqual(add_bang_nest(), 1);
    gs = 200;
    gb = 56;
    gc = 0;
    assertEqual(add_bang_nest(), 1);
    gs = 200;
    gb = 200;
    gc = 5;
    assertEqual(add_bang_nest(), 5);
    gs = 1;
    gb = 2;
    gc = 3;
    assertEqual(add_bang_nest(), 3);
}

int suite_castadd(void)
{
    suite_setup("Unsigned-char cast add");
    suite_add_test(test_fire);
    suite_add_test(test_nofire);
    suite_add_test(test_unary);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res;

    (void)argc;
    (void)argv;
    res = suite_castadd();
    exit(res);
}
