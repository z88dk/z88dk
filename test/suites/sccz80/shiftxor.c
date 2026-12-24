#include "test.h"

/* (x << 1) ^ (((x >> 7) & 1) * C) when the high byte is dead.
   The reference is the branch form, so a wrong match cannot agree
   with itself. C and the lvalue vary; nothing here is a special name. */

static unsigned char slow(unsigned int x, unsigned int m)
{
    unsigned int r;

    r = (x & 255u) << 1;
    if (x & 0x80u)
        r ^= m;
    return (unsigned char)r;
}

/* The two reads are different bytes. A reused left byte does not match. */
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

/* Shift count is a parameter, so this cannot match the idiom. */
static unsigned char slow_n(unsigned int x, unsigned int sh, unsigned int m)
{
    unsigned int r;

    r = (x & 255u) << sh;
    if (x & 0x80u)
        r ^= m;
    return (unsigned char)r;
}

/* Count is a parameter. The operand is an int, not a byte lvalue. */
static unsigned char ref_shl(unsigned int x, unsigned int n)
{
    return (unsigned char)((x & 255u) << n);
}

/* Signed arithmetic >> 7 of a negative int is -1, not a 0/1 bit. */
static unsigned int ref_signed(int x)
{
    return (unsigned int)((x << 1) ^ (x >> 7));
}

unsigned char ret_u(unsigned char x)
{
    return (x << 1) ^ (((x >> 7) & 1) * 0x1b);
}

unsigned char cast_u(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * 42));
}

unsigned char store_u(unsigned char x)
{
    unsigned char y;

    y = (x << 1) ^ (((x >> 7) & 1) * 27u);
    return y;
}

unsigned char paren_op(unsigned char x)
{
    return ((x << 1) ^ (((x >> 7) & 1) * (0x1b)));
}

/* Grouping parentheses are not part of the operand. The shift itself
   is wrapped too. The two sides do not have to use the same number. */
unsigned char paren_x(unsigned char x)
{
    return ((( ((x)) << 1 ))) ^ ((( (x) >> 7) & 1) * 27);
}

/* Parentheses that change precedence are two reads. The flat token
   stream is not the lvalue. */
static unsigned char pbuf[16];

unsigned char p_prec_addmul(void)
{
    return (pbuf[(1 + 2) * 3] << 1) ^ (((pbuf[1 + 2 * 3] >> 7) & 1) * 27);
}

unsigned char p_prec_sub(void)
{
    return (pbuf[(4 - 1) - 2] << 1) ^ (((pbuf[4 - (1 - 2)] >> 7) & 1) * 27);
}

unsigned char p_prec_bit(void)
{
    return (pbuf[(4 | 3) & 3] << 1) ^ (((pbuf[4 | 3 & 3] >> 7) & 1) * 27);
}

unsigned char p_prec_var(unsigned char *r, int a, int b, int c)
{
    return (r[(a + b) * c] << 1) ^ (((r[a + b * c] >> 7) & 1) * 27);
}

unsigned char p_prec_op(unsigned char *r, int a, int b, int c)
{
    return (r[a * (b + c)] << 1) ^ (((r[a * b + c] >> 7) & 1) * 27);
}

unsigned char p_prec_nest(unsigned char *r, int a, int b, int c, int d)
{
    return (r[((a + b) * c) + d] << 1) ^ (((r[(a + b) * (c + d)] >> 7) & 1) * 27);
}

unsigned char p_prec_whole(unsigned char *r, int a, int b, int c)
{
    return (r[(a + b * c)] << 1) ^ (((r[(a + b) * c] >> 7) & 1) * 27);
}

/* Redundant grouping still names one read. */
unsigned char p_idx_whole(void)
{
    return (pbuf[(2+1)] << 1) ^ (((pbuf[2+1] >> 7) & 1) * 27);
}

unsigned char p_idx_nest(void)
{
    return (pbuf[((2+1))] << 1) ^ (((pbuf[(2+1)] >> 7) & 1) * 27);
}

unsigned char p_idx_atom(void)
{
    return (pbuf[(2)] << 1) ^ (((pbuf[2] >> 7) & 1) * 27);
}

unsigned char p_idx_assoc(void)
{
    return (pbuf[(1+2)+3] << 1) ^ (((pbuf[1+2+3] >> 7) & 1) * 27);
}

unsigned char p_idx_cover(void)
{
    return ((pbuf[0]) << 1) ^ ((((pbuf[0]) >> 7) & 1) * 27);
}

/* (*pp)[i] is pp[0][i]. *pp[i] is pp[i][0]. The postfix belongs
   to the operand the parentheses name. */
unsigned char p_idxbase_bad(unsigned char **pp, int i)
{
    return ((*pp)[i] << 1) ^ (((*pp[i] >> 7) & 1) * 27);
}

unsigned char p_idxbase_bad_group(unsigned char **pp, int i)
{
    return ((*pp)[i] << 1) ^ ((((*pp[i]) >> 7) & 1) * 27);
}

unsigned char p_idxbase_bad_baseparen(unsigned char **pp, int i)
{
    return ((*(pp))[i] << 1) ^ (((*(pp)[i] >> 7) & 1) * 27);
}

unsigned char p_idxbase_bad_rev(unsigned char **pp, int i)
{
    return (*pp[i] << 1) ^ ((((*pp)[i] >> 7) & 1) * 27);
}

unsigned char p_idxbase_ok(unsigned char **pp, int i)
{
    return ((*pp)[i] << 1) ^ ((((*pp)[i] >> 7) & 1) * 27);
}

unsigned char p_idxbase_ok2(unsigned char **pp, int i)
{
    return ((*pp)[i] << 1) ^ ((((*(pp))[i] >> 7) & 1) * 27);
}

static int fp_n;
static unsigned char fp_bytes[2];

static unsigned char fp_ret(unsigned char x)
{
    (void)x;
    return fp_bytes[fp_n++];
}

/* (*fp)(args) is a call. Both calls run. */
unsigned char p_fp_call(unsigned char x)
{
    unsigned char (*fp)(unsigned char);

    fp = fp_ret;
    return ((*fp)(x) << 1) ^ ((((*fp)(x) >> 7) & 1) * 27);
}

static int id_calls;

static unsigned char **id_pp(unsigned char **pp)
{
    id_calls++;
    return pp;
}

/* A call is not grouping. (*f(pp))[i] and *f(pp)[i] are two reads. */
unsigned char p_call_idx(unsigned char **pp, int i)
{
    return ((*id_pp(pp))[i] << 1) ^ (((*id_pp(pp)[i] >> 7) & 1) * 27);
}

/* Postfix ++ and -- bind to the operand inside the parentheses. */
unsigned char p_postinc_idx(unsigned char **pp, int i)
{
    return ((*pp)[i]++ << 1) ^ (((*pp[i] >> 7) & 1) * 27);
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

unsigned char hi_op(unsigned char x)
{
    return (x << 1) ^ (((x >> 7) & 1) * 0x11b);
}

unsigned char neg_op(unsigned char x)
{
    return (x << 1) ^ (((x >> 7) & 1) * -24);
}

unsigned char zero_op(unsigned char x)
{
    return (x << 1) ^ (((x >> 7) & 1) * 0);
}

unsigned char suf_op(unsigned char x)
{
    return (x << 1) ^ (((x >> 7) & 1) * 0x1bu);
}

unsigned char bool_op(_Bool x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * 0x1b));
}

unsigned char schar_op(signed char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * 0x1b));
}

static unsigned char buf[8];

unsigned char idx_op(unsigned char i)
{
    return (buf[i] << 1) ^ (((buf[i] >> 7) & 1) * 0x1b);
}

unsigned char sum_op(unsigned char i)
{
    return (buf[i + 1] << 1) ^ (((buf[i + 1] >> 7) & 1) * 9);
}

static unsigned char *gp;

unsigned char ptr_op(void)
{
    return (*gp << 1) ^ (((*gp >> 7) & 1) * 0x1b);
}

struct bytecell { unsigned char m; };

static struct bytecell gst;
static struct bytecell *gsp;

unsigned char mem_op(void)
{
    return (gst.m << 1) ^ (((gst.m >> 7) & 1) * 0x1b);
}

unsigned char arrow_op(void)
{
    return (gsp->m << 1) ^ (((gsp->m >> 7) & 1) * 0x1b);
}

unsigned char p_mem_paren(void)
{
    return ((gst).m << 1) ^ (((gst.m >> 7) & 1) * 27);
}

unsigned char p_arrow_paren(void)
{
    return ((gsp)->m << 1) ^ (((gsp->m >> 7) & 1) * 27);
}

unsigned char p_deref_paren(void)
{
    return ((*gp) << 1) ^ (((*gp >> 7) & 1) * 27);
}

/* (*p).m is the member. *p.m is not C when p is a pointer. */
unsigned char p_dot_deref(void)
{
    return ((*gsp).m << 1) ^ ((((*gsp).m >> 7) & 1) * 27);
}

unsigned char p_dot_group(void)
{
    return (((*gsp).m) << 1) ^ (((((*gsp)).m >> 7) & 1) * 27);
}

/* Postfix ++ and -- bind to the operand inside the parentheses. */
unsigned char p_postinc_deref(void)
{
    return ((*gp)++ << 1) ^ (((*gp++ >> 7) & 1) * 27);
}

unsigned char p_postdec_deref(void)
{
    return ((*gp)-- << 1) ^ (((*(gp)-- >> 7) & 1) * 27);
}

unsigned char p_postinc_same(void)
{
    return ((*gp)++ << 1) ^ ((((*gp)++ >> 7) & 1) * 27);
}

/* No parentheses around the multiply: * binds tighter than ^. */
unsigned char prec_op(unsigned char x)
{
    return (x << 1) ^ ((x >> 7) & 1) * 13;
}

unsigned char oct_op(unsigned char x)
{
    return (x << 1) ^ (((x >> 7) & 1) * 033);
}

unsigned char negp_op(unsigned char x)
{
    return (x << 1) ^ (((x >> 7) & 1) * (-24));
}

unsigned char negg_op(unsigned char x)
{
    return (x << 1) ^ (((x >> 7) & 1) * -(24));
}

unsigned char plus_op(unsigned char x)
{
    return (x << 1) ^ (((x >> 7) & 1) * +42);
}

unsigned char scale_op(unsigned char i)
{
    return (buf[i * 2 + 1] << 1) ^ (((buf[i * 2 + 1] >> 7) & 1) * 5);
}

unsigned char space_op(unsigned char i)
{
    return (buf[ i + 1 ] << 1) ^ (((buf[ i + 1 ] >> 7) & 1) * 7);
}

/* The two reads differ only by spaces. */
unsigned char gap_op(unsigned char i)
{
    return (buf[i+1] << 1) ^ (((buf[i + 1] >> 7) & 1) * 9);
}

static unsigned char grid[2][4];

unsigned char grid_op(unsigned char a, unsigned char b)
{
    return (grid[a][b] << 1) ^ (((grid[a][b] >> 7) & 1) * 3);
}

static struct bytecell cells[4];

unsigned char cell_op(unsigned char i)
{
    return (cells[i].m << 1) ^ (((cells[i].m >> 7) & 1) * 15);
}

unsigned char pidx_op(unsigned char *p, unsigned char i)
{
    return (p[i] << 1) ^ (((p[i] >> 7) & 1) * 11);
}

unsigned char cast_add(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * 0x1b)) + 1;
}

int wide_int(unsigned char x)
{
    return (x << 1) ^ (((x >> 7) & 1) * 0x1b);
}

int wide_keep(unsigned char x)
{
    int y;

    y = (x << 1) ^ (((x >> 7) & 1) * 0x1b);
    return y;
}

unsigned char var_mul(unsigned char x, unsigned int m)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * m));
}

unsigned char shr6(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 6) & 1) * 0x1b));
}

unsigned char mask2(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 2) * 0x1b));
}

unsigned char bare_and(unsigned char x)
{
    return (unsigned char)((x << 1) ^ ((x >> 7) & 1 * 0x1b));
}

unsigned char swap_mul(unsigned char x)
{
    return (unsigned char)((x << 1) ^ (0x1b * ((x >> 7) & 1)));
}

unsigned char int_op(int x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * 0x1b));
}

unsigned char vol_op(volatile unsigned char x)
{
    return (unsigned char)((x << 1) ^ (((x >> 7) & 1) * 0x1b));
}

unsigned char inc_op(void)
{
    return (unsigned char)(((*gp++) << 1) ^ ((((*gp++) >> 7) & 1) * 0x1b));
}

unsigned char store_plus(unsigned char x)
{
    unsigned char y;

    y = ((x << 1) ^ (((x >> 7) & 1) * 0x1b)) + 1;
    return y;
}

unsigned char multi(unsigned char x)
{
    return (unsigned char)((x << 1) ^
        (((x >> 7) & 1) * 0x1b));
}

unsigned char shl2(unsigned char x)
{
    return (unsigned char)((x << 2) ^ (((x >> 7) & 1) * 0x1b));
}

/* _Bool converts to 0 or 1. That is not a dead high byte. */
_Bool bool_ret(_Bool x)
{
    return (x << 1) ^ (((x >> 7) & 1) * 0x1b);
}

unsigned char compound(unsigned char x)
{
    unsigned char y;

    y = 0;
    y += (x << 1) ^ (((x >> 7) & 1) * 0x1b);
    return y;
}

signed char schar_store(unsigned char x)
{
    signed char y;

    y = (x << 1) ^ (((x >> 7) & 1) * 0x1b);
    return y;
}

/* The preprocessor expands this before the match. The high byte of
   the product is live when the value is tested, compared, divided,
   shifted, or converted. The variable multiplier cannot match. */
#define XT(x, m) ((x << 1) ^ (((x >> 7) & 1) * (m)))

unsigned char bang_store(unsigned char x)
{
    unsigned char y;

    y = !XT(x, 0);
    return y;
}

unsigned char bang_store_m(unsigned char x, unsigned int m)
{
    unsigned char y;

    y = !XT(x, m);
    return y;
}

unsigned char bang_ret(unsigned char x)
{
    return !XT(x, 0);
}

unsigned char and_store(unsigned char x)
{
    unsigned char y;

    y = (1 && XT(x, 0));
    return y;
}

unsigned char and_bare(unsigned char x)
{
    unsigned char y;

    y = (1 && (x << 1) ^ (((x >> 7) & 1) * 0));
    return y;
}

unsigned char and_store_m(unsigned char x, unsigned int m)
{
    unsigned char y;

    y = (1 && XT(x, m));
    return y;
}

unsigned char and_ret(unsigned char x)
{
    return (1 && XT(x, 0));
}

unsigned char and_left(unsigned char x)
{
    unsigned char y;

    y = (XT(x, 0) && 1);
    return y;
}

unsigned char or_store(unsigned char x)
{
    unsigned char y;

    y = (0 || XT(x, 0));
    return y;
}

unsigned char or_store_m(unsigned char x, unsigned int m)
{
    unsigned char y;

    y = (0 || XT(x, m));
    return y;
}

unsigned char eq_store(unsigned char x)
{
    unsigned char y;

    y = (0x100 == XT(x, 0));
    return y;
}

unsigned char eq_store_m(unsigned char x, unsigned int m)
{
    unsigned char y;

    y = (0x100 == XT(x, m));
    return y;
}

unsigned char eq_left(unsigned char x)
{
    unsigned char y;

    y = (XT(x, 0) == 0x100);
    return y;
}

unsigned char ne_store(unsigned char x)
{
    unsigned char y;

    y = (0 != XT(x, 0));
    return y;
}

unsigned char ne_store_m(unsigned char x, unsigned int m)
{
    unsigned char y;

    y = (0 != XT(x, m));
    return y;
}

unsigned char lt_store(unsigned char x)
{
    unsigned char y;

    y = (0x80 < XT(x, 27));
    return y;
}

unsigned char lt_store_m(unsigned char x, unsigned int m)
{
    unsigned char y;

    y = (0x80 < XT(x, m));
    return y;
}

unsigned char lt_left(unsigned char x)
{
    unsigned char y;

    y = (XT(x, 27) < 0x80);
    return y;
}

unsigned char bool_store(unsigned char x)
{
    unsigned char y;

    y = (_Bool)XT(x, 0);
    return y;
}

unsigned char bool_store_m(unsigned char x, unsigned int m)
{
    unsigned char y;

    y = (_Bool)XT(x, m);
    return y;
}

unsigned char bool_cret(unsigned char x)
{
    return (_Bool)XT(x, 0);
}

unsigned char div_store(unsigned char x)
{
    unsigned char y;

    y = (256 / XT(x, 0));
    return y;
}

unsigned char div_store_m(unsigned char x, unsigned int m)
{
    unsigned char y;

    y = (256 / XT(x, m));
    return y;
}

unsigned char mod_store(unsigned char x)
{
    unsigned char y;

    y = (999 % XT(x, 27));
    return y;
}

unsigned char mod_store_m(unsigned char x, unsigned int m)
{
    unsigned char y;

    y = (999 % XT(x, m));
    return y;
}

unsigned char shl_store(unsigned char x)
{
    unsigned char y;

    y = (1 << XT(x, 0));
    return y;
}

unsigned char shl_store_m(unsigned char x, unsigned int m)
{
    unsigned char y;

    y = (1 << XT(x, m));
    return y;
}

unsigned char shr_store(unsigned char x)
{
    unsigned char y;

    y = (0x4010 >> XT(x, 0));
    return y;
}

unsigned char shr_store_m(unsigned char x, unsigned int m)
{
    unsigned char y;

    y = (0x4010 >> XT(x, m));
    return y;
}

unsigned char dec_mul(unsigned char x)
{
    unsigned char y;

    y = (1.5 * XT(x, 0));
    return y;
}

unsigned char dec_mul_m(unsigned char x, unsigned int m)
{
    unsigned char y;

    y = (1.5 * XT(x, m));
    return y;
}

unsigned char dec_div(unsigned char x)
{
    unsigned char y;

    y = (256.0 / XT(x, 0));
    return y;
}

unsigned char dec_div_m(unsigned char x, unsigned int m)
{
    unsigned char y;

    y = (256.0 / XT(x, m));
    return y;
}

unsigned char dec_cast(unsigned char x)
{
    return (unsigned char)(1.5 * XT(x, 0));
}

static unsigned int proto_g(unsigned char v)
{
    return (unsigned int)v + 1u;
}

static unsigned int proto_g2(unsigned int a, unsigned char v)
{
    return a + v;
}

unsigned int arg_proto(unsigned char x)
{
    return proto_g((unsigned char)XT(x, 27));
}

unsigned int arg_second(unsigned char x)
{
    return proto_g2(1u, (unsigned char)XT(x, 27));
}

unsigned int arg_nest(unsigned char x)
{
    return proto_g(proto_g((unsigned char)XT(x, 27)));
}

static unsigned char arg_tab[300];

unsigned int arg_index(unsigned char x)
{
    return proto_g(arg_tab[(unsigned char)XT(x, 27)]);
}

unsigned char idx_cast(unsigned char x)
{
    return arg_tab[(unsigned char)XT(x, 27)];
}

unsigned int arg_old(v)
unsigned char v;
{
    return (unsigned int)v + 1u;
}

unsigned int arg_noproto(unsigned char x)
{
    return arg_old((unsigned char)XT(x, 27));
}

static unsigned char vol_buf[8];
static volatile unsigned char vol_i;
static unsigned char *volatile vol_p;

unsigned char vol_idx(void)
{
    vol_i = 3;
    vol_buf[3] = 0x80;
    return (unsigned char)((vol_buf[vol_i] << 1) ^ (((vol_buf[vol_i] >> 7) & 1) * 27));
}

unsigned char vol_ptr(void)
{
    vol_p = vol_buf;
    vol_buf[0] = 0x80;
    return (unsigned char)((*vol_p << 1) ^ (((*vol_p >> 7) & 1) * 27));
}

/* A volatile member, index, or pointer is read on both sides. The
   final byte type is not volatile. A plain member still shortens. */
struct VMem {
    unsigned char * volatile vp;
    volatile unsigned char vi;
    volatile unsigned char vm;
    unsigned char *p;
};

static struct VMem vmem;
static struct VMem *vmem_p;
static unsigned char * volatile vp_arr[2];
typedef unsigned char * vp_t;
static vp_t volatile vp_arr2[2];
static unsigned char rbuf[8];

union VMix {
    unsigned char * volatile up;
    volatile unsigned char ui;
};

static union VMix vmix;

struct NMem {
    unsigned char *p;
    unsigned char i;
};

static struct NMem nmem;

union UByte {
    unsigned char m;
    unsigned char n;
};

static union UByte ubyte;
static volatile struct bytecell vobj;
static volatile struct bytecell *vcell;

struct AggIn {
    unsigned char m;
};

struct AggNest {
    volatile struct AggIn in;
    struct AggIn plain;
};

static struct AggNest aggn;
static volatile struct AggIn aggarr[2];

union AggU {
    unsigned char m;
    unsigned char n;
};

static union AggU aggu;
static volatile union AggU *aggu_p;

struct AggP {
    unsigned char *p;
};

static struct AggP aggp;
static volatile struct AggP *aggp_p;
static unsigned char agg_ib;

unsigned char v_member_idx(void)
{
    return (rbuf[vmem.vi] << 1) ^ (((rbuf[vmem.vi] >> 7) & 1) * 27);
}

unsigned char v_member_idx_plus(void)
{
    return (rbuf[vmem.vi + 0] << 1) ^ (((rbuf[vmem.vi + 0] >> 7) & 1) * 27);
}

unsigned char v_member_ptr(void)
{
    return (vmem.vp[0] << 1) ^ (((vmem.vp[0] >> 7) & 1) * 27);
}

unsigned char v_member_star(void)
{
    return (*vmem.vp << 1) ^ (((*vmem.vp >> 7) & 1) * 27);
}

unsigned char v_arrow_ptr(void)
{
    return (vmem_p->vp[0] << 1) ^ (((vmem_p->vp[0] >> 7) & 1) * 27);
}

unsigned char v_arrow_idx(void)
{
    return (rbuf[vmem_p->vi] << 1) ^ (((rbuf[vmem_p->vi] >> 7) & 1) * 27);
}

unsigned char v_ptr_array(void)
{
    return (vp_arr[0][0] << 1) ^ (((vp_arr[0][0] >> 7) & 1) * 27);
}

unsigned char v_ptr_array2(void)
{
    return (vp_arr2[0][0] << 1) ^ (((vp_arr2[0][0] >> 7) & 1) * 27);
}

unsigned char v_member_ptr_cast(void)
{
    return (unsigned char)((vmem.vp[0] << 1) ^ (((vmem.vp[0] >> 7) & 1) * 27));
}

unsigned char v_member_val(void)
{
    return (vmem.vm << 1) ^ (((vmem.vm >> 7) & 1) * 27);
}

unsigned char v_union_ptr(void)
{
    return (vmix.up[0] << 1) ^ (((vmix.up[0] >> 7) & 1) * 27);
}

unsigned char v_union_idx(void)
{
    return (rbuf[vmix.ui] << 1) ^ (((rbuf[vmix.ui] >> 7) & 1) * 27);
}

unsigned char v_agg_arrow(void)
{
    return (vcell->m << 1) ^ (((vcell->m >> 7) & 1) * 27);
}

/* The index reads a non-volatile member of a volatile aggregate.
   The member type is not volatile. The read still happens twice. */
unsigned char v_agg_idx(void)
{
    return (rbuf[vcell->m] << 1) ^ (((rbuf[vcell->m] >> 7) & 1) * 27);
}

unsigned char v_agg_idx_mask(void)
{
    return (rbuf[vcell->m & 7] << 1) ^ (((rbuf[vcell->m & 7] >> 7) & 1) * 27);
}

unsigned char v_nest_idx(void)
{
    return (rbuf[aggn.in.m] << 1) ^ (((rbuf[aggn.in.m] >> 7) & 1) * 27);
}

unsigned char v_nest_mask(void)
{
    return (rbuf[aggn.in.m & 7] << 1) ^ (((rbuf[aggn.in.m & 7] >> 7) & 1) * 27);
}

unsigned char v_arr_idx(void)
{
    return (rbuf[aggarr[0].m] << 1) ^ (((rbuf[aggarr[0].m] >> 7) & 1) * 27);
}

unsigned char v_uagg_idx(void)
{
    return (rbuf[aggu_p->m] << 1) ^ (((rbuf[aggu_p->m] >> 7) & 1) * 27);
}

unsigned char v_pagg_idx(void)
{
    return (rbuf[aggp_p->p[0]] << 1) ^ (((rbuf[aggp_p->p[0]] >> 7) & 1) * 27);
}

unsigned char n_nest_idx(void)
{
    return (rbuf[aggn.plain.m] << 1) ^ (((rbuf[aggn.plain.m] >> 7) & 1) * 27);
}

unsigned char nmem_ptr(void)
{
    return (nmem.p[0] << 1) ^ (((nmem.p[0] >> 7) & 1) * 27);
}

unsigned char nmem_idx(void)
{
    return (rbuf[nmem.i] << 1) ^ (((rbuf[nmem.i] >> 7) & 1) * 27);
}

unsigned char union_op(void)
{
    return (ubyte.m << 1) ^ (((ubyte.m >> 7) & 1) * 27);
}

/* The count is the whole heir8 expression. A leading 1 is not enough. */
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

/* The whole count folds to 1. A leading 1 is not the count. */
unsigned char cnt_cast(unsigned char x)
{
    return (unsigned char)((x << (int)1) ^ (((x >> 7) & 1) * 27));
}

unsigned char cnt_tern(unsigned char x)
{
    return (unsigned char)((x << (1?1:0)) ^ (((x >> 7) & 1) * 27));
}

unsigned char cnt_sub(unsigned char x)
{
    return (unsigned char)((x << 2 - 1) ^ (((x >> 7) & 1) * 27));
}

unsigned char cnt_cast2(unsigned char x)
{
    return (unsigned char)((x << (int)2) ^ (((x >> 7) & 1) * 27));
}

unsigned char cnt_sum2(unsigned char x)
{
    return (unsigned char)((x << (int)1 + 1) ^ (((x >> 7) & 1) * 27));
}

unsigned char cnt_var(unsigned char x, unsigned char n)
{
    return (unsigned char)((x << n) ^ (((x >> 7) & 1) * 27));
}

/* A closed byte left shift. Carry is discarded. */
unsigned char shl_plain(unsigned char x)
{
    return x << 2;
}

unsigned char shl_fold(unsigned char x)
{
    return x << (int)2;
}

unsigned char shl_sc(signed char x)
{
    return (unsigned char)(x << 2);
}

/* The cast closes the shift. The xor is ordinary. */
unsigned char shl_castxor(unsigned char x, unsigned char y)
{
    return (unsigned char)(x << 2) ^ y;
}

/* The multiply is absent, so the constant is 1. */
unsigned char shl_c1(unsigned char x)
{
    return (x << 1) ^ ((x >> 7) & 1);
}

/* Unsigned >> 7 is already 0 or 1. */
unsigned char shl_bare(unsigned char x)
{
    return (x << 1) ^ (x >> 7);
}

/* Signed >> 7 is an arithmetic shift. The high byte is live. */
unsigned char shl_signed(signed char x)
{
    return (unsigned char)((x << 1) ^ (x >> 7));
}

/* Declaration initialisers are the same truncation as plain =. */
unsigned char init_local(unsigned char x)
{
    unsigned char y = (x << 1) ^ (((x >> 7) & 1) * 27);

    return y;
}

unsigned char init_brace(unsigned char x)
{
    unsigned char y = { (x << 1) ^ (((x >> 7) & 1) * 27) };

    return y;
}

unsigned char init_arr(unsigned char x)
{
    unsigned char a[2] = { (x << 1) ^ (((x >> 7) & 1) * 27), 0 };

    return a[0];
}

unsigned char init_struct(unsigned char x)
{
    struct bytecell s = { (x << 1) ^ (((x >> 7) & 1) * 27) };

    return s.m;
}

unsigned char init_desig(unsigned char x)
{
    struct bytecell s = { .m = (x << 1) ^ (((x >> 7) & 1) * 27) };

    return s.m;
}

unsigned char init_desig_arr(unsigned char x)
{
    unsigned char a[2] = { [1] = (x << 1) ^ (((x >> 7) & 1) * 27) };

    return a[1];
}

/* The brace closes an int member. The high byte is live. */
struct intcell { int v; };

unsigned int init_int(unsigned char x)
{
    struct intcell s = { (x << 1) ^ (((x >> 7) & 1) * 27) };

    return (unsigned int)s.v;
}

/* Constant images. The operand is not a run-time lvalue, so the
   short form is not this code. The stored byte is the folded value. */
static unsigned char g_init = (0x80 << 1) ^ (((0x80 >> 7) & 1) * 27);
static unsigned char g_arr[2] = { [0] = (0x81 << 1) ^ (((0x81 >> 7) & 1) * 27) };
static struct bytecell g_st = { (0x82 << 1) ^ (((0x82 >> 7) & 1) * 27) };
static struct bytecell g_des = { .m = (0x83 << 1) ^ (((0x83 >> 7) & 1) * 27) };

unsigned char init_static(void)
{
    static unsigned char y = (0x80 << 1) ^ (((0x80 >> 7) & 1) * 27);

    return y;
}

static void test_guards(void)
{
    static const unsigned char xs[7] = {0, 1, 2, 0x40, 0x7f, 0x80, 0xff};
    unsigned int i;

    for (i = 0; i < 7u; i++) {
        unsigned char x = xs[i];

        assertEqual(bang_store(x), bang_store_m(x, 0));
        assertEqual(bang_ret(x), bang_store_m(x, 0));
        assertEqual(and_store(x), and_store_m(x, 0));
        assertEqual(and_bare(x), and_store_m(x, 0));
        assertEqual(and_ret(x), and_store_m(x, 0));
        assertEqual(and_left(x), (unsigned char)(slow_wide(x, 0u) != 0));
        assertEqual(or_store(x), or_store_m(x, 0));
        assertEqual(eq_store(x), eq_store_m(x, 0));
        assertEqual(eq_left(x), eq_store_m(x, 0));
        assertEqual(ne_store(x), ne_store_m(x, 0));
        assertEqual(bool_store(x), bool_store_m(x, 0));
        assertEqual(bool_cret(x), bool_store_m(x, 0));
        assertEqual(lt_store(x), lt_store_m(x, 27));
        assertEqual(lt_left(x), (unsigned char)(slow_wide(x, 27u) < 0x80));
        assertEqual(shl_store(x), shl_store_m(x, 0));
        assertEqual(shr_store(x), shr_store_m(x, 0));
        assertEqual(dec_mul(x), dec_mul_m(x, 0));
        assertEqual(dec_cast(x), dec_mul_m(x, 0));
        if (x != 0) {
            assertEqual(div_store(x), div_store_m(x, 0));
            assertEqual(mod_store(x), mod_store_m(x, 27));
            assertEqual(dec_div(x), dec_div_m(x, 0));
        }
        assertEqual(cnt_mul(x), slow_n(x, 2u, 27u));
        assertEqual(cnt_div(x), slow_n(x, 0u, 27u));
        assertEqual(cnt_mod(x), slow_n(x, 0u, 27u));
        assertEqual(cnt_one(x), slow(x, 27u));
        assertEqual(cnt_cast(x), slow(x, 27u));
        assertEqual(cnt_tern(x), slow(x, 27u));
        assertEqual(cnt_sub(x), slow(x, 27u));
        assertEqual(cnt_cast2(x), slow_n(x, 2u, 27u));
        assertEqual(cnt_sum2(x), slow_n(x, 2u, 27u));
        assertEqual(cnt_var(x, 1), slow(x, 27u));
        assertEqual(cnt_var(x, 2), slow_n(x, 2u, 27u));
        assertEqual(shl_signed((signed char)x), (unsigned char)ref_signed((signed char)x));
    }
    /* x = 0x80, multiplier 0: the wide value is 0x100. A shortened
       operand is 0, and these results flip. */
    assertEqual(bang_store(0x80), 0);
    assertEqual(and_store(0x80), 1);
    assertEqual(or_store(0x80), 1);
    assertEqual(eq_store(0x80), 1);
    assertEqual(ne_store(0x80), 1);
    assertEqual(bool_store(0x80), 1);
    assertEqual(lt_store(0x80), 1);
    assertEqual(div_store(0x80), 1);
    assertEqual(mod_store(0x80), (unsigned char)(999u % 283u));
    assertEqual(dec_mul(0x80), 128);
    assertEqual(dec_div(0x80), 1);
    assertEqual(arg_proto(0x80), 28u);
    assertEqual(arg_second(0x80), 28u);
    assertEqual(arg_nest(0x80), 29u);
    assertEqual(arg_noproto(0x80), 28u);
    arg_tab[27] = 9;
    assertEqual(arg_index(0x80), 10u);
    assertEqual(idx_cast(0x80), 9);
    assertEqual(vol_idx(), slow(0x80, 27u));
    assertEqual(vol_ptr(), slow(0x80, 27u));
    vmem.vi = 1;
    rbuf[1] = 0x80;
    assertEqual(v_member_idx(), slow(0x80, 27u));
    assertEqual(v_member_idx_plus(), slow(0x80, 27u));
    vmem_p = &vmem;
    assertEqual(v_arrow_idx(), slow(0x80, 27u));
    vmix.ui = 1;
    assertEqual(v_union_idx(), slow(0x80, 27u));
    nmem.i = 1;
    assertEqual(nmem_idx(), slow(0x80, 27u));
    vmem.vp = rbuf;
    rbuf[0] = 0x80;
    assertEqual(v_member_ptr(), slow(0x80, 27u));
    assertEqual(v_member_star(), slow(0x80, 27u));
    assertEqual(v_member_ptr_cast(), slow(0x80, 27u));
    assertEqual(v_arrow_ptr(), slow(0x80, 27u));
    vp_arr[0] = rbuf;
    assertEqual(v_ptr_array(), slow(0x80, 27u));
    vp_arr2[0] = rbuf;
    assertEqual(v_ptr_array2(), slow(0x80, 27u));
    vmix.up = rbuf;
    assertEqual(v_union_ptr(), slow(0x80, 27u));
    nmem.p = rbuf;
    assertEqual(nmem_ptr(), slow(0x80, 27u));
    vmem.vm = 0x80;
    assertEqual(v_member_val(), slow(0x80, 27u));
    vobj.m = 0x80;
    vcell = &vobj;
    assertEqual(v_agg_arrow(), slow(0x80, 27u));
    vobj.m = 1;
    rbuf[1] = 0x80;
    assertEqual(v_agg_idx(), slow(0x80, 27u));
    assertEqual(v_agg_idx_mask(), slow(0x80, 27u));
    aggn.in.m = 1;
    aggn.plain.m = 1;
    assertEqual(v_nest_idx(), slow(0x80, 27u));
    assertEqual(v_nest_mask(), slow(0x80, 27u));
    assertEqual(n_nest_idx(), slow(0x80, 27u));
    aggarr[0].m = 1;
    assertEqual(v_arr_idx(), slow(0x80, 27u));
    aggu.m = 1;
    aggu_p = &aggu;
    assertEqual(v_uagg_idx(), slow(0x80, 27u));
    agg_ib = 1;
    aggp.p = &agg_ib;
    aggp_p = &aggp;
    assertEqual(v_pagg_idx(), slow(0x80, 27u));
    ubyte.m = 0x80;
    assertEqual(union_op(), slow(0x80, 27u));
    paren_calls = 0;
    assertEqual(paren_call(0x80), slow(0x80, 27u));
    assertEqual(paren_calls, 2);
    paren_calls = 0;
    assertEqual(paren_call(0x7f), slow(0x7f, 27u));
    assertEqual(paren_calls, 2);
}

static void test_init(void)
{
    static const unsigned char xs[7] = {0, 1, 2, 0x40, 0x7f, 0x80, 0xff};
    unsigned int i;

    for (i = 0; i < 7u; i++) {
        unsigned char x = xs[i];

        assertEqual(init_local(x), slow(x, 27u));
        assertEqual(init_brace(x), slow(x, 27u));
        assertEqual(init_arr(x), slow(x, 27u));
        assertEqual(init_struct(x), slow(x, 27u));
        assertEqual(init_desig(x), slow(x, 27u));
        assertEqual(init_desig_arr(x), slow(x, 27u));
    }
    assertEqual(init_int(0x80), (unsigned)slow_wide(0x80, 27u));
    assertEqual(init_int(0xff), (unsigned)slow_wide(0xff, 27u));
    assertEqual(g_init, slow(0x80, 27u));
    assertEqual(g_arr[0], slow(0x81, 27u));
    assertEqual(g_st.m, slow(0x82, 27u));
    assertEqual(g_des.m, slow(0x83, 27u));
    assertEqual(init_static(), slow(0x80, 27u));
}

static void test_values(void)
{
    unsigned int i;

    for (i = 0; i < 256u; i++) {
        assertEqual(ret_u((unsigned char)i), slow(i, 0x1bu));
        assertEqual(cast_u((unsigned char)i), slow(i, 42u));
        assertEqual(store_u((unsigned char)i), slow(i, 27u));
        assertEqual(paren_op((unsigned char)i), slow(i, 0x1bu));
        assertEqual(paren_x((unsigned char)i), slow(i, 27u));
        assertEqual(hi_op((unsigned char)i), slow(i, 0x11bu));
        assertEqual(neg_op((unsigned char)i), slow(i, (unsigned int)-24));
        assertEqual(zero_op((unsigned char)i), slow(i, 0u));
        assertEqual(suf_op((unsigned char)i), slow(i, 0x1bu));
        assertEqual(prec_op((unsigned char)i), slow(i, 13u));
        assertEqual(oct_op((unsigned char)i), slow(i, 033u));
        assertEqual(negp_op((unsigned char)i), slow(i, (unsigned int)-24));
        assertEqual(negg_op((unsigned char)i), slow(i, (unsigned int)-24));
        assertEqual(plus_op((unsigned char)i), slow(i, 42u));
        assertEqual(schar_op((signed char)i), slow(i, 0x1bu));
        assertEqual(compound((unsigned char)i), slow(i, 0x1bu));
        assertEqual((unsigned char)schar_store((unsigned char)i), slow(i, 0x1bu));
        assertEqual(cast_add((unsigned char)i), (unsigned char)(slow(i, 0x1bu) + 1u));
        assertEqual(wide_int((unsigned char)i), slow_wide(i, 0x1bu));
        assertEqual(wide_keep((unsigned char)i), slow_wide(i, 0x1bu));
        assertEqual(var_mul((unsigned char)i, 0x1bu), slow(i, 0x1bu));
        assertEqual(int_op((int)i), slow(i, 0x1bu));
        assertEqual(int_op((int)(i + 256u)), slow(i, 0x1bu));
        assertEqual(vol_op((unsigned char)i), slow(i, 0x1bu));
        assertEqual(store_plus((unsigned char)i), (unsigned char)(slow(i, 0x1bu) + 1u));
        assertEqual(multi((unsigned char)i), slow(i, 0x1bu));
        assertEqual(shl_plain((unsigned char)i), ref_shl(i, 2u));
        assertEqual(shl_fold((unsigned char)i), ref_shl(i, 2u));
        assertEqual(shl_sc((signed char)i), ref_shl(i, 2u));
        assertEqual(shl_castxor((unsigned char)i, 0x5au), (unsigned char)(ref_shl(i, 2u) ^ 0x5au));
        assertEqual(shl_c1((unsigned char)i), slow(i, 1u));
        assertEqual(shl_bare((unsigned char)i), slow(i, 1u));
    }
    assertEqual(bool_op(0), 0);
    assertEqual(bool_op(1), 2);
    assertEqual(wide_int(0x80), 0x11b);
    assertEqual(bare_and(0x80), 1);
    assertEqual(swap_mul(0x80), slow(0x80, 0x1bu));

    buf[3] = 0x80;
    buf[4] = 0x3c;
    assertEqual(idx_op(3), slow(0x80, 0x1bu));
    assertEqual(sum_op(3), slow(0x3c, 9u));
    assertEqual(scale_op(1), slow(0x80, 5u));
    assertEqual(space_op(2), slow(0x80, 7u));
    assertEqual(gap_op(3), slow(0x3c, 9u));
    grid[1][2] = 0x80;
    assertEqual(grid_op(1, 2), slow(0x80, 3u));
    cells[2].m = 0x80;
    assertEqual(cell_op(2), slow(0x80, 15u));
    assertEqual(pidx_op(buf, 3), slow(0x80, 11u));
    assertEqual(bool_ret(0), 0);
    assertEqual(bool_ret(1), 1);
    gp = buf;
    buf[0] = 0x80;
    assertEqual(ptr_op(), slow(0x80, 0x1bu));
    assertEqual(p_deref_paren(), slow(0x80, 27u));
    gst.m = 0x80;
    assertEqual(mem_op(), slow(0x80, 0x1bu));
    assertEqual(p_mem_paren(), slow(0x80, 27u));
    gsp = &gst;
    assertEqual(arrow_op(), slow(0x80, 0x1bu));
    assertEqual(p_arrow_paren(), slow(0x80, 27u));
    assertEqual(p_dot_deref(), slow(0x80, 27u));
    assertEqual(p_dot_group(), slow(0x80, 27u));
    gst.m = 0x3c;
    assertEqual(p_dot_deref(), slow(0x3c, 27u));
    gst.m = 0x80;
    {
        unsigned int k;

        for (k = 0; k < 16u; k++)
            pbuf[k] = 0;
        pbuf[9] = 0x80;
        assertEqual(p_prec_addmul(), slow2(0x80u, 0u, 27u));
        assertEqual(p_prec_var(pbuf, 1, 2, 3), slow2(0x80u, 0u, 27u));
        pbuf[1] = 0x80;
        assertEqual(p_prec_sub(), slow2(0x80u, 0u, 27u));
        pbuf[3] = 0x80;
        assertEqual(p_prec_bit(), slow2(0x80u, 0u, 27u));
        pbuf[14] = 0x80;
        assertEqual(p_prec_op(pbuf, 2, 3, 4), slow2(0x80u, 0u, 27u));
        pbuf[10] = 0x80;
        assertEqual(p_prec_nest(pbuf, 1, 2, 3, 1), slow2(0x80u, 0u, 27u));
        pbuf[7] = 0;
        pbuf[9] = 0x80;
        assertEqual(p_prec_whole(pbuf, 1, 2, 3), slow2(0u, 0x80u, 27u));
        pbuf[3] = 0x80;
        assertEqual(p_idx_whole(), slow(0x80u, 27u));
        assertEqual(p_idx_nest(), slow(0x80u, 27u));
        pbuf[2] = 0x3c;
        assertEqual(p_idx_atom(), slow(0x3cu, 27u));
        pbuf[6] = 0x80;
        assertEqual(p_idx_assoc(), slow(0x80u, 27u));
        pbuf[0] = 0x80;
        assertEqual(p_idx_cover(), slow(0x80u, 27u));
    }
    {
        unsigned char b0[4];
        unsigned char b1[4];
        unsigned char *ptrs[2];
        int n;

        ptrs[0] = b0;
        ptrs[1] = b1;
        for (n = 0; n < 4; n++) {
            b0[n] = 0;
            b1[n] = 0;
        }
        b0[1] = 0x00;
        b1[0] = 0x80;
        assertEqual(p_idxbase_bad(ptrs, 1), slow2(0x00u, 0x80u, 27u));
        assertEqual(p_idxbase_bad_group(ptrs, 1), slow2(0x00u, 0x80u, 27u));
        assertEqual(p_idxbase_bad_baseparen(ptrs, 1), slow2(0x00u, 0x80u, 27u));
        assertEqual(p_idxbase_bad_rev(ptrs, 1), slow2(0x80u, 0x00u, 27u));
        b0[1] = 0x3c;
        b1[0] = 0x81;
        assertEqual(p_idxbase_bad(ptrs, 1), slow2(0x3cu, 0x81u, 27u));
        b0[1] = 0x81;
        b1[0] = 0x3c;
        assertEqual(p_idxbase_bad(ptrs, 1), slow2(0x81u, 0x3cu, 27u));
        b0[1] = 0x80;
        assertEqual(p_idxbase_ok(ptrs, 1), slow(0x80u, 27u));
        assertEqual(p_idxbase_ok2(ptrs, 1), slow(0x80u, 27u));
        b0[1] = 0x3c;
        assertEqual(p_idxbase_ok(ptrs, 1), slow(0x3cu, 27u));
        b0[1] = 0x00;
        b1[0] = 0x80;
        id_calls = 0;
        assertEqual(p_call_idx(ptrs, 1), slow2(0x00u, 0x80u, 27u));
        assertEqual(id_calls, 2);
        b0[1] = 0x00;
        b1[0] = 0x80;
        assertEqual(p_postinc_idx(ptrs, 1), slow2(0x00u, 0x80u, 27u));
        assertEqual(b0[1], 1);
    }
    fp_bytes[0] = 0x00;
    fp_bytes[1] = 0x80;
    fp_n = 0;
    assertEqual(p_fp_call(0), slow2(0x00u, 0x80u, 27u));
    assertEqual(fp_n, 2);
    buf[0] = 0x7f;
    buf[1] = 0x00;
    gp = buf;
    assertEqual(p_postinc_deref(), slow2(0x7fu, 0x80u, 27u));
    assertEqual(buf[0], 0x80);
    assertEqual((int)(gp - buf), 1);
    buf[0] = 0x80;
    gp = buf;
    assertEqual(p_postdec_deref(), slow2(0x80u, 0x7fu, 27u));
    assertEqual(buf[0], 0x7f);
    assertEqual((int)(gp - buf), -1);
    buf[0] = 0x7f;
    gp = buf;
    assertEqual(p_postinc_same(), slow2(0x7fu, 0x80u, 27u));
    assertEqual(buf[0], 0x81);

    buf[0] = 0x80;
    buf[1] = 0x00;
    gp = buf;
    assertEqual(inc_op(), 0);
    assertEqual((int)(gp - buf), 2);

    /* x<<2 is not this double. 0x80 << 2 is 0x200, bit 7 is set, xor 0x1b. */
    assertEqual(shl2(0x80), (unsigned char)((0x200 ^ 0x1b) & 0xff));
}

int suite_shiftxor(void)
{
    suite_setup("Unsigned-char shift-xor double");
    suite_add_test(test_values);
    suite_add_test(test_guards);
    suite_add_test(test_init);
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
