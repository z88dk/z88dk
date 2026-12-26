#include "test.h"

/* (x << 1) ^ (((x >> 7) & 1) * C) when the high byte is dead.
   The reference is the branch form, so a wrong match cannot agree
   with itself. One guard per family. The assembler lock is in the
   makefile. */

#define XTOP(a, m) ((a << 1) ^ (((a >> 7) & 1) * (m)))

static unsigned char slow(unsigned int x, unsigned int m)
{
    unsigned int r;

    r = (x & 255u) << 1;
    if (x & 0x80u)
        r ^= m;
    return (unsigned char)r;
}

static unsigned char slow2(unsigned int xl, unsigned int xr, unsigned int m)
{
    unsigned int r;

    r = (xl & 255u) << 1;
    if (xr & 0x80u)
        r ^= m;
    return (unsigned char)r;
}

static int slow_wide(unsigned int x, unsigned int m)
{
    unsigned int r;

    r = (x & 255u) << 1;
    if (x & 0x80u)
        r ^= m;
    return (int)r;
}

static unsigned char slow_n(unsigned int x, unsigned int sh, unsigned int m)
{
    unsigned int r;

    r = (x & 255u) << sh;
    if (x & 0x80u)
        r ^= m;
    return (unsigned char)r;
}

static unsigned char ref_shl(unsigned int x, unsigned int n)
{
    return (unsigned char)((x & 255u) << n);
}

/* Signed arithmetic >> 7 of a negative int is -1, not a 0/1 bit. */
static unsigned int ref_signed(int x)
{
    return (unsigned int)((x << 1) ^ (x >> 7));
}

/* Fires. The return truncates, so the high byte is dead. */
unsigned char fire(unsigned char x)
{
    return XTOP(x, 27);
}

/* The result is an int. 0x80 yields 0x11b, not the low byte. */
int wide_int(unsigned char x)
{
    return XTOP(x, 27);
}

/* Grouping parentheses are not part of the operand. */
unsigned char paren_x(unsigned char x)
{
    return ((( ((x)) << 1 ))) ^ ((( (x) >> 7) & 1) * 27);
}

/* The high byte is live when the value is tested, compared, divided,
   or converted. A shortened 0x80 with multiplier 0 is 0, not 0x100. */
unsigned char bang(unsigned char x)
{
    return !XTOP(x, 0);
}

unsigned char and_r(unsigned char x)
{
    return 1 && XTOP(x, 0);
}

unsigned char and_l(unsigned char x)
{
    return XTOP(x, 0) && 1;
}

unsigned char or_r(unsigned char x)
{
    return 0 || XTOP(x, 0);
}

unsigned char or_l(unsigned char x)
{
    return XTOP(x, 0) || 0;
}

unsigned char eq_r(unsigned char x)
{
    return 0x100 == XTOP(x, 0);
}

unsigned char eq_l(unsigned char x)
{
    return XTOP(x, 0) == 0x100;
}

unsigned char ne_r(unsigned char x)
{
    return 0 != XTOP(x, 0);
}

unsigned char ne_l(unsigned char x)
{
    return XTOP(x, 0) != 0;
}

unsigned char lt_r(unsigned char x)
{
    return 0x80 < XTOP(x, 27);
}

unsigned char lt_l(unsigned char x)
{
    return XTOP(x, 27) < 0x80;
}

unsigned char div_op(unsigned char x)
{
    unsigned char y;

    y = 256 / XTOP(x, 0);
    return y;
}

unsigned char mod_op(unsigned char x)
{
    unsigned char y;

    y = 999 % XTOP(x, 27);
    return y;
}

unsigned char fmul(unsigned char x)
{
    unsigned char y;

    y = 1.5 * XTOP(x, 0);
    return y;
}

unsigned char fdiv(unsigned char x)
{
    unsigned char y;

    y = 256.0 / XTOP(x, 0);
    return y;
}

unsigned char boolc(unsigned char x)
{
    return (_Bool)XTOP(x, 0);
}

/* A call argument stays wide. The same cast used as an index fires. */
static unsigned int proto_g(unsigned char v)
{
    return (unsigned int)v + 1u;
}

static unsigned char arg_tab[300];

unsigned int arg_proto(unsigned char x)
{
    return proto_g((unsigned char)XTOP(x, 27));
}

unsigned char idx_cast(unsigned char x)
{
    return arg_tab[(unsigned char)XTOP(x, 27)];
}

/* 1*2, 1/2 and 1%1 are the whole count. A leading 1 is not enough.
   2/2 folds to 1 and fires. A variable count stays wide. */
unsigned char cnt_mul(unsigned char x)
{
    return (unsigned char)((x << 1 * 2) ^ (((x >> 7) & 1) * 27));
}

unsigned char cnt_div(unsigned char x)
{
    return (unsigned char)((x << 1 / 2) ^ (((x >> 7) & 1) * 27));
}

unsigned char cnt_mod(unsigned char x)
{
    return (unsigned char)((x << 1 % 1) ^ (((x >> 7) & 1) * 27));
}

unsigned char cnt_one(unsigned char x)
{
    return (unsigned char)((x << 2 / 2) ^ (((x >> 7) & 1) * 27));
}

unsigned char cnt_var(unsigned char x, unsigned char n)
{
    return (unsigned char)((x << n) ^ (((x >> 7) & 1) * 27));
}

/* A closed byte left shift discards the carry. A signed >> 7 does not. */
unsigned char shl_plain(unsigned char x)
{
    return x << 2;
}

unsigned char shl_bare(unsigned char x)
{
    return (x << 1) ^ (x >> 7);
}

unsigned char shl_signed(signed char x)
{
    return (unsigned char)((x << 1) ^ (x >> 7));
}

static unsigned char buf[8];
static unsigned char *gp;
static struct bytecell { unsigned char m; } gst;

unsigned char idx_op(unsigned char i)
{
    return XTOP(buf[i], 27);
}

unsigned char mem_op(void)
{
    return XTOP(gst.m, 27);
}

/* Parentheses that change precedence are two reads. */
static unsigned char pbuf[16];

unsigned char p_prec(void)
{
    return (pbuf[(1 + 2) * 3] << 1) ^ (((pbuf[1 + 2 * 3] >> 7) & 1) * 27);
}

/* (*pp)[i] is pp[0][i]. *pp[i] is pp[i][0]. */
unsigned char p_idxbase_bad(unsigned char **pp, int i)
{
    return ((*pp)[i] << 1) ^ (((*pp[i] >> 7) & 1) * 27);
}

unsigned char p_idxbase_rev(unsigned char **pp, int i)
{
    return (*pp[i] << 1) ^ ((((*pp)[i] >> 7) & 1) * 27);
}

unsigned char p_idxbase_ok(unsigned char **pp, int i)
{
    return XTOP((*pp)[i], 27);
}

/* Postfix ++ binds to the operand the parentheses name. */
unsigned char p_postinc(void)
{
    return ((*gp)++ << 1) ^ (((*gp++ >> 7) & 1) * 27);
}

static int paren_calls;

static unsigned char paren_bump(unsigned char x)
{
    paren_calls++;
    return x;
}

/* A call is not grouping. Both calls run, and the shift stays wide. */
unsigned char paren_call(unsigned char x)
{
    return (paren_bump(x) << 1) ^ (((paren_bump(x) >> 7) & 1) * 27);
}

/* A volatile read stays wide and is performed on both sides. */
static unsigned char *volatile vol_p;

struct VMem {
    unsigned char *volatile vp;
    volatile unsigned char vi;
};

static struct VMem vmem;
static struct VMem *vmem_p;
static unsigned char rbuf[8];
static volatile struct bytecell vobj;
static volatile struct bytecell *vcell;

unsigned char vol_ptr(void)
{
    return XTOP(*vol_p, 27);
}

unsigned char v_member_ptr(void)
{
    return XTOP(vmem.vp[0], 27);
}

unsigned char v_member_idx(void)
{
    return XTOP(rbuf[vmem.vi], 27);
}

unsigned char v_arrow_ptr(void)
{
    return XTOP(vmem_p->vp[0], 27);
}

/* The index reads a non-volatile member of a volatile aggregate. */
unsigned char v_agg_idx(void)
{
    return XTOP(rbuf[vcell->m], 27);
}

/* An unsigned-char leaf shortens. An int member does not. A constant
   image is folded. */
unsigned char init_local(unsigned char x)
{
    unsigned char y = XTOP(x, 27);

    return y;
}

unsigned char init_struct(unsigned char x)
{
    struct bytecell s = { XTOP(x, 27) };

    return s.m;
}

unsigned char init_desig(unsigned char x)
{
    struct bytecell s = { .m = XTOP(x, 27) };

    return s.m;
}

struct intcell { int v; };

unsigned int init_int(unsigned char x)
{
    struct intcell s = { XTOP(x, 27) };

    return (unsigned int)s.v;
}

static unsigned char g_init = (0x80 << 1) ^ (((0x80 >> 7) & 1) * 27);

/* AES spelling. 0x1b is 27. */
unsigned char aes_body(unsigned char x)
{
    return ((x << 1) ^ (((x >> 7) & 1) * 0x1b));
}

/* The & 1 makes a signed byte safe to shorten. */
unsigned char signed_mask(signed char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * 27));
}

/* Low 8 bits of -27. The xor immediate is 229. */
unsigned char c_neg(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * -27));
}

/* A zero multiplier is the add, with no branch and no xor. */
unsigned char c_zero(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * 0));
}

/* The count is the whole additive expression. */
unsigned char shl_paren_count(unsigned char x)
{
    return (unsigned char)((x << (2 - 1)) ^ (((x >> 7) & 1) * 27));
}

/* 1 + 0 binds as the count, not as a tail on the xor. */
unsigned char shl_add_outside(unsigned char x)
{
    return (unsigned char)((x << 1 + 0) ^ (((x >> 7) & 1) * 27));
}

/* Outer parentheses on the member are grouping. */
unsigned char mem_paren(struct bytecell *s)
{
    return ((s->m) << 1) ^ (((s->m >> 7) & 1) * 27);
}

/* A const element is still one read. */
unsigned char const_x(const unsigned char *p)
{
    return (p[0] << 1) ^ (((p[0] >> 7) & 1) * 27);
}

/* (*s).m and s->m are different spellings. Both reads stay. */
unsigned char arrow_group(struct bytecell *s)
{
    return ((*(s)).m << 1) ^ (((s->m >> 7) & 1) * 27);
}

/* 20 + 7 is not one literal. The multiply stays wide. */
unsigned char c_fold(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * (20 + 7)));
}

/* The + 0 is outside the truncated xor. */
unsigned char plus_tail(unsigned char x)
{
    return (unsigned char)(((x << 1) ^ (((x >> 7) & 1) * 27)) + 0);
}

/* The constant is on the left of the multiply. */
unsigned char swapped(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (27 * (((x >> 7) & 1))));
}

/* <<= is an assignment. The shift is not the GF left side. */
unsigned char assign_op(unsigned char x)
{
    return (unsigned char)((x <<= 1) ^ (((x >> 7) & 1) * 27));
}

/* The (int) cast is the wide lock. The return type is unsigned char. */
unsigned char wide_cast(unsigned char x)
{
    return (unsigned char)(int)((x << 1) ^ (((x >> 7) & 1) * 27));
}

/* Grouping inside the index does not change the element. */
unsigned char idx_paren_atom(unsigned char *p, unsigned char i)
{
    return (p[(i)] << 1) ^ (((p[i] >> 7) & 1) * 27);
}

unsigned char idx_paren_sum(unsigned char *p, unsigned char i)
{
    return (p[(i + 1)] << 1) ^ (((p[i + 1] >> 7) & 1) * 27);
}

/* (i + 1) + 2 and i + 1 + 2 are the same element. */
unsigned char idx_assoc(unsigned char *p, unsigned char i)
{
    return (p[i + 1 + 2] << 1) ^ (((p[(i + 1) + 2] >> 7) & 1) * 27);
}

/* (*(pp))[i] and (*pp)[i] are the same element. */
unsigned char p_group_ok(unsigned char **pp, int i)
{
    return ((*pp)[i] << 1) ^ ((((*(pp))[i] >> 7) & 1) * 27);
}

/* Long-long constants in the skeleton. The short form must not keep
   the rodata label the speculative load allocated. */
unsigned char ull_mul(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * 27ULL));
}

unsigned char ll_mul(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * 27LL));
}

/* 32-bit long. This one does not use the 64-bit constant queue. */
unsigned char l_mul(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * 27L));
}

unsigned char ull_pow(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * 8ULL));
}

unsigned char ll_shr(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7LL) & 1) * 27));
}

unsigned char ll_and(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1LL) * 27));
}

/* Low byte 0: the short form has no branch label of its own. */
unsigned char ll_wide0(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * 4294967296LL));
}

unsigned char ll_byte0(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * 256LL));
}

/* The same bits as the multipliers above, after those functions. */
unsigned long long ll_sink;

void ull_store(void)
{
    ll_sink = 27ULL;
}

/* Unary minus chains on the multiplier. */
unsigned char uminus2(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * - -27));
}

unsigned char uminus3(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * - - -27));
}

unsigned char uplus_minus(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * - +27));
}

unsigned char uminus_paren(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * (- -27)));
}

/* A minus chain on the shift or the mask stays wide. The value is
   still 7 and 1. */
unsigned char shr_mminus(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> - -7) & 1) * 27));
}

unsigned char and_mminus(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & - -1) * 27));
}

static void test_guards(void)
{
    unsigned char b0[4];
    unsigned char b1[4];
    unsigned char *ptrs[2];
    unsigned int i;

    assertEqual(fire(0), slow(0, 27u));
    assertEqual(fire(0x7f), slow(0x7f, 27u));
    assertEqual(fire(0x80), slow(0x80, 27u));
    assertEqual(wide_int(0x80), slow_wide(0x80, 27u));
    assertEqual(paren_x(0x80), slow(0x80, 27u));
    assertEqual(paren_x(0x7f), slow(0x7f, 27u));

    /* Shortened, these results flip. */
    assertEqual(bang(0), 1);
    assertEqual(bang(0x80), 0);
    assertEqual(and_r(0x80), 1);
    assertEqual(and_l(0x80), 1);
    assertEqual(or_r(0x80), 1);
    assertEqual(or_l(0x80), 1);
    assertEqual(eq_r(0x80), 1);
    assertEqual(eq_l(0x80), 1);
    assertEqual(ne_r(0x80), 1);
    assertEqual(ne_l(0x80), 1);
    assertEqual(lt_r(0x80), 1);
    assertEqual(lt_l(0x80), 0);
    assertEqual(div_op(0x80), 1);
    assertEqual(mod_op(0x80), (unsigned char)(999u % 283u));
    assertEqual(fmul(0x80), 128);
    assertEqual(fdiv(0x80), 1);
    assertEqual(boolc(0x80), 1);
    assertEqual(boolc(0), 0);

    assertEqual(arg_proto(0x80), 28u);
    arg_tab[27] = 9;
    assertEqual(idx_cast(0x80), 9);

    assertEqual(cnt_mul(0x40), slow_n(0x40, 2u, 27u));
    assertEqual(cnt_div(1), slow_n(1, 0u, 27u));
    assertEqual(cnt_mod(1), slow_n(1, 0u, 27u));
    assertEqual(cnt_one(0x80), slow(0x80, 27u));
    assertEqual(cnt_one(0x40), slow(0x40, 27u));
    assertEqual(cnt_var(0x40, 2), slow_n(0x40, 2u, 27u));
    assertEqual(cnt_var(0x80, 1), slow(0x80, 27u));

    assertEqual(shl_plain(0x3f), ref_shl(0x3f, 2u));
    assertEqual(shl_plain(0x80), ref_shl(0x80, 2u));
    assertEqual(shl_bare(0x80), slow(0x80, 1u));
    assertEqual(shl_bare(0x7f), slow(0x7f, 1u));
    assertEqual(shl_signed(-1), (unsigned char)ref_signed(-1));
    assertEqual(shl_signed((signed char)0x80), (unsigned char)ref_signed((signed char)0x80));

    buf[3] = 0x80;
    assertEqual(idx_op(3), slow(0x80, 27u));
    gst.m = 0x80;
    assertEqual(mem_op(), slow(0x80, 27u));

    for (i = 0; i < 16u; i++)
        pbuf[i] = 0;
    pbuf[9] = 0x80;
    pbuf[7] = 0x01;
    assertEqual(p_prec(), slow2(0x80u, 0x01u, 27u));

    for (i = 0; i < 4u; i++) {
        b0[i] = 0;
        b1[i] = 0;
    }
    ptrs[0] = b0;
    ptrs[1] = b1;
    b0[1] = 0x80;
    b1[0] = 0x01;
    assertEqual(p_idxbase_bad(ptrs, 1), slow2(0x80u, 0x01u, 27u));
    assertEqual(p_idxbase_rev(ptrs, 1), slow2(0x01u, 0x80u, 27u));
    assertEqual(p_idxbase_ok(ptrs, 1), slow(0x80u, 27u));

    buf[0] = 0x7f;
    buf[1] = 0x00;
    gp = buf;
    assertEqual(p_postinc(), slow2(0x7fu, 0x80u, 27u));
    assertEqual(buf[0], 0x80);
    assertEqual((int)(gp - buf), 1);

    paren_calls = 0;
    assertEqual(paren_call(0x80), slow(0x80, 27u));
    assertEqual(paren_calls, 2);

    vol_p = rbuf;
    rbuf[0] = 0x80;
    assertEqual(vol_ptr(), slow(0x80, 27u));
    vmem.vp = rbuf;
    assertEqual(v_member_ptr(), slow(0x80, 27u));
    vmem.vi = 1;
    rbuf[1] = 0x3c;
    assertEqual(v_member_idx(), slow(0x3c, 27u));
    vmem_p = &vmem;
    assertEqual(v_arrow_ptr(), slow(0x80, 27u));
    vobj.m = 1;
    vcell = &vobj;
    assertEqual(v_agg_idx(), slow(0x3c, 27u));

    assertEqual(init_local(0x80), slow(0x80, 27u));
    assertEqual(init_local(0x7f), slow(0x7f, 27u));
    assertEqual(init_struct(0x80), slow(0x80, 27u));
    assertEqual(init_desig(0x80), slow(0x80, 27u));
    assertEqual(init_int(0x80), (unsigned)slow_wide(0x80, 27u));
    assertEqual(init_int(0x7f), (unsigned)slow_wide(0x7f, 27u));
    assertEqual(g_init, slow(0x80, 27u));

    assertEqual(aes_body(0), slow(0, 27u));
    assertEqual(aes_body(0x7f), slow(0x7f, 27u));
    assertEqual(aes_body(0x80), slow(0x80, 27u));
    assertEqual(signed_mask((signed char)0x80), slow(0x80, 27u));
    assertEqual(signed_mask(0x7f), slow(0x7f, 27u));
    assertEqual(signed_mask(-1), slow(0xff, 27u));
    assertEqual(c_neg(0x80), slow(0x80, 229u));
    assertEqual(c_neg(0x7f), slow(0x7f, 229u));
    assertEqual(c_zero(0x80), ref_shl(0x80, 1u));
    assertEqual(c_zero(0x3f), ref_shl(0x3f, 1u));
    assertEqual(shl_paren_count(0x80), slow(0x80, 27u));
    assertEqual(shl_paren_count(0x40), slow(0x40, 27u));
    assertEqual(shl_add_outside(0x80), slow(0x80, 27u));
    assertEqual(shl_add_outside(0x40), slow(0x40, 27u));
    assertEqual(mem_paren(&gst), slow(0x80, 27u));
    {
        const unsigned char cx = 0x80;

        assertEqual(const_x(&cx), slow(0x80, 27u));
    }
    {
        struct bytecell cell;

        cell.m = 0x3c;
        assertEqual(arrow_group(&cell), slow(0x3c, 27u));
    }
    assertEqual(c_fold(0x80), slow(0x80, 27u));
    assertEqual(c_fold(0x7f), slow(0x7f, 27u));
    assertEqual(plus_tail(0x80), slow(0x80, 27u));
    assertEqual(swapped(0x80), slow(0x80, 27u));
    assertEqual(swapped(0x7f), slow(0x7f, 27u));
    /* 0x40 <<= 1 stores 0x80, then the mask reads that byte. */
    assertEqual(assign_op(0x40), (unsigned char)(0x80u ^ 27u));
    assertEqual(assign_op(0x80), 0);
    assertEqual(wide_cast(0x80), slow(0x80, 27u));
    assertEqual(wide_cast(0x7f), slow(0x7f, 27u));
    {
        unsigned char row[8];
        unsigned int n;

        for (n = 0; n < 8u; n++)
            row[n] = 0;
        row[3] = 0x80;
        assertEqual(idx_paren_atom(row, 3), slow(0x80, 27u));
        row[3] = 0;
        row[4] = 0x7f;
        assertEqual(idx_paren_sum(row, 3), slow(0x7f, 27u));
        row[4] = 0;
        row[6] = 0x80;
        assertEqual(idx_assoc(row, 3), slow(0x80, 27u));
    }
    assertEqual(p_group_ok(ptrs, 1), slow(0x80u, 27u));

    assertEqual(ull_mul(0x80), slow(0x80, 27u));
    assertEqual(ull_mul(0x7f), slow(0x7f, 27u));
    assertEqual(ll_mul(0x80), slow(0x80, 27u));
    assertEqual(ll_mul(0), slow(0, 27u));
    assertEqual(l_mul(0x80), slow(0x80, 27u));
    assertEqual(ull_pow(0x80), slow(0x80, 8u));
    assertEqual(ull_pow(0x7f), slow(0x7f, 8u));
    assertEqual(ll_shr(0x80), slow(0x80, 27u));
    assertEqual(ll_and(0x80), slow(0x80, 27u));
    assertEqual(ll_wide0(0x80), ref_shl(0x80, 1u));
    assertEqual(ll_wide0(0x3f), ref_shl(0x3f, 1u));
    assertEqual(ll_byte0(0x80), ref_shl(0x80, 1u));
    assertEqual(ll_byte0(0x3f), ref_shl(0x3f, 1u));
    ull_store();
    assertEqual((int)ll_sink, 27);

    assertEqual(uminus2(0x80), slow(0x80, 27u));
    assertEqual(uminus2(0x7f), slow(0x7f, 27u));
    assertEqual(uminus3(0x80), slow(0x80, 229u));
    assertEqual(uminus3(0x7f), slow(0x7f, 229u));
    assertEqual(uplus_minus(0x80), slow(0x80, 229u));
    assertEqual(uminus_paren(0x80), slow(0x80, 27u));
    assertEqual(shr_mminus(0x80), slow(0x80, 27u));
    assertEqual(and_mminus(0x80), slow(0x80, 27u));
}

int suite_shiftxor(void)
{
    suite_setup("Unsigned-char shift-xor double");
    suite_add_test(test_guards);
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res;

    (void)argc;
    (void)argv;
    res = suite_shiftxor();
    exit(res);
}
