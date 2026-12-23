/* 16-bit x / K and x % K for K = 3, 7 and 10, unsigned and signed, call the library routines
   l_divu_by_K / l_divs_by_K under --opt-code-speed instead of the generic divide helper. They must
   agree with the helper for every dividend, whichever form the operator is written in. The
   reference divides through a volatile divisor, so it always takes the helper. A signed quotient
   truncates toward zero and a remainder takes the sign of the dividend. The ud/um/sd/sm functions
   have external linkage so udivconst_asm.ok can inspect the calls they make. */
#include "test.h"

typedef unsigned int u16;

static volatile u16 ten = 10;
static volatile int sten = 10;
static volatile u16 vd3 = 3, vd7 = 7, vd10 = 10;
static volatile int sd3v = 3, sd7v = 7, sd10v = 10;

#define DEFK(K) \
    u16 ud##K(u16 x) { return x / K; } \
    u16 um##K(u16 x) { return x % K; } \
    int sd##K(int x) { return x / K; } \
    int sm##K(int x) { return x % K; }
DEFK(3) DEFK(7) DEFK(10)

/* One dividend against every divisor: bit k of the result is set when divisor k disagrees (bits
   0-2 unsigned, 5-7 signed). */
static u16 check_all(u16 x)
{
    u16 bad = 0, q, r;
    int sx = (int)x, sq, sr;

#define CHK(K, BIT) \
    q = x / vd##K; r = x - q * vd##K; \
    if (ud##K(x) != q || um##K(x) != r) bad |= 1u << (BIT); \
    sq = sx / sd##K##v; sr = sx - sq * sd##K##v; \
    if (sd##K(sx) != sq || sm##K(sx) != sr) bad |= 1u << ((BIT) + 5);
    CHK(3, 0) CHK(7, 1) CHK(10, 2)
#undef CHK
    return bad;
}
static u16 gv;

static u16 q_plain(u16 x) { return x / 10; }
static u16 r_plain(u16 x) { return x % 10; }
static u16 q_compound(u16 x) { x /= 10; return x; }
static u16 r_compound(u16 x) { x %= 10; return x; }
static u16 q_global(u16 x) { gv = x; gv /= 10; return gv; }
static u16 r_expr(u16 x) { return (u16)(x + 3) % 10; }
static u16 qr_both(u16 x) { return (u16)((x / 10) * 16 + x % 10); }
static int sq_plain(int x) { return x / 10; }
static int sr_plain(int x) { return x % 10; }
static int sq_compound(int x) { x /= 10; return x; }
static int sr_compound(int x) { x %= 10; return x; }

static void test_udivconst(void)
{
    u16 x = 0;
    u16 bad_q = 0, bad_r = 0, bad_c = 0, bad_g = 0, bad_e = 0, bad_b = 0;
    u16 bad_sq = 0, bad_sr = 0, bad_sc = 0;
    u16 bad_k = 0;

    do {
        u16 q = x / ten, r = x % ten;
        if (q_plain(x) != q) bad_q++;
        if (r_plain(x) != r) bad_r++;
        if (q_compound(x) != q || r_compound(x) != r) bad_c++;
        if (q_global(x) != q) bad_g++;
        if (r_expr(x) != (u16)(x + 3) % ten) bad_e++;
        if (qr_both(x) != (u16)(q * 16 + r)) bad_b++;
        {
            int sx = (int)x, sq = sx / sten, sr = sx % sten;
            if (sq_plain(sx) != sq) bad_sq++;
            if (sr_plain(sx) != sr) bad_sr++;
            if (sq_compound(sx) != sq || sr_compound(sx) != sr) bad_sc++;
        }
        bad_k |= check_all(x);
        x++;
    } while (x != 0);

    Assert(bad_q == 0, "x / 10");
    Assert(bad_r == 0, "x % 10");
    Assert(bad_c == 0, "x /= 10, x %= 10");
    Assert(bad_g == 0, "global /= 10");
    Assert(bad_e == 0, "(x + 3) % 10");
    Assert(bad_b == 0, "quotient and remainder together");
    Assert(bad_sq == 0, "signed x / 10");
    Assert(bad_sr == 0, "signed x % 10");
    Assert(bad_sc == 0, "signed x /= 10, x %= 10");
    Assert((bad_k & 0x0007) == 0, "unsigned x / K, x % K for K = 3, 7, 10");
    Assert((bad_k & 0x00E0) == 0, "signed x / K, x % K for K = 3, 7, 10");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Unsigned 16-bit divide and modulo by 10");
    suite_add_test(test_udivconst);
    return suite_run();
}
