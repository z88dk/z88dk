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

static int slow_wide(unsigned int x, unsigned int m)
{
    unsigned int r;

    r = (x & 255u) << 1;
    if (x & 0x80u)
        r ^= m;
    return (int)r;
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

static void test_values(void)
{
    unsigned int i;

    for (i = 0; i < 256u; i++) {
        assertEqual(ret_u((unsigned char)i), slow(i, 0x1bu));
        assertEqual(cast_u((unsigned char)i), slow(i, 42u));
        assertEqual(store_u((unsigned char)i), slow(i, 27u));
        assertEqual(paren_op((unsigned char)i), slow(i, 0x1bu));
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
    gst.m = 0x80;
    assertEqual(mem_op(), slow(0x80, 0x1bu));
    gsp = &gst;
    assertEqual(arrow_op(), slow(0x80, 0x1bu));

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
