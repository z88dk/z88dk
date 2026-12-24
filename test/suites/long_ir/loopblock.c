/* Constant-count byte copy and fill loops become block operations
   (--opt-disable=loop-blockop). The blk_* functions must be rewritten; the
   keep_* ones look alike and must stay loops. The Makefile checks both. */
#include "test.h"
#include <string.h>

static unsigned char tab[8][4];
static unsigned char src[600], dst[600];
unsigned char *gp;
volatile unsigned char vdst[8];

static void reset(void)
{
    int i;
    for (i = 0; i < 600; i++) { src[i] = (unsigned char)(i * 7 + 1); dst[i] = 0xAA; }
}

__attribute__((noinline)) int blk_row(unsigned idx, const unsigned char *k)
{
    int i;
    for (i = 0; i < 4; i++) tab[idx][i] = k[i];
    return i;
}
__attribute__((noinline)) void blk_copy(unsigned char *d, const unsigned char *s)
{
    int i;
    for (i = 0; i < 300; i++) d[i] = s[i];
}
__attribute__((noinline)) void blk_copy2(unsigned char *d, const unsigned char *s)
{
    unsigned i;
    for (i = 0; i != 2; i++) d[i] = s[i];
}
__attribute__((noinline)) void blk_fill(unsigned char *d, unsigned char v)
{
    int i;
    for (i = 0; i < 300; i++) d[i] = v;
}
/* exact multiple of 256: the low count byte is 0 */
__attribute__((noinline)) void blk_copy512(unsigned char *d, const unsigned char *s)
{
    int i;
    for (i = 0; i < 512; i++) d[i] = s[i];
}
__attribute__((noinline)) void blk_copy256(unsigned char *d, const unsigned char *s)
{
    int i;
    for (i = 0; i < 256; i++) d[i] = s[i];
}
__attribute__((noinline)) void blk_zero(unsigned char *d)
{
    unsigned char i;
    for (i = 0; i < 5; i++) d[i] = 0;
}
__attribute__((noinline)) unsigned blk_char_index(void)
{
    unsigned char i;
    for (i = 0; i < 100; i++) dst[i] = src[i];
    return i;
}

__attribute__((noinline)) void keep_index_value(unsigned char *d)
{
    int i;
    for (i = 0; i < 10; i++) d[i] = (unsigned char)i;
}
__attribute__((noinline)) void keep_changed_byte(unsigned char *d, const unsigned char *s)
{
    int i;
    for (i = 0; i < 10; i++) d[i] = s[i] + 1;
}
__attribute__((noinline)) void keep_global_pointer(const unsigned char *s)
{
    int i;
    for (i = 0; i < 10; i++) gp[i] = s[i];     /* the store may change gp */
}
__attribute__((noinline)) void keep_volatile(const unsigned char *s)
{
    int i;
    for (i = 0; i < 8; i++) vdst[i] = s[i];
}
__attribute__((noinline)) void keep_first_byte(unsigned char *d, const unsigned char *s)
{
    int i;
    for (i = 0; i < 10; i++) d[i] = s[0];      /* d may overlap s[0] */
}
__attribute__((noinline)) void keep_two_stores(unsigned char *d, unsigned char *e)
{
    int i;
    for (i = 0; i < 10; i++) { d[i] = 1; e[i] = 2; }
}

static void test_copy(void)
{
    int i, bad = 0;
    reset();
    Assert(blk_row(3, src + 9) == 4, "index after the loop");
    Assert(memcmp(tab[3], src + 9, 4) == 0, "row copied");
    Assert(tab[2][3] == 0 && tab[4][0] == 0, "neighbours untouched");
    blk_copy(dst, src);
    Assert(memcmp(dst, src, 300) == 0 && dst[300] == 0xAA, "300 byte copy");
    reset();
    blk_copy256(dst, src);
    Assert(memcmp(dst, src, 256) == 0 && dst[256] == 0xAA, "256 byte copy");
    reset();
    blk_copy512(dst, src);
    Assert(memcmp(dst, src, 512) == 0 && dst[512] == 0xAA, "512 byte copy");
    reset();
    blk_copy2(dst, src);
    Assert(dst[0] == src[0] && dst[1] == src[1] && dst[2] == 0xAA, "2 byte copy");
    reset();
    Assert(blk_char_index() == 100, "char index after the loop");
    Assert(memcmp(dst, src, 100) == 0 && dst[100] == 0xAA, "100 byte copy");
    reset();
    blk_copy(dst + 1, dst);       /* overlapping: the first byte spreads */
    for (i = 0; i <= 300; i++) if (dst[i] != 0xAA) bad = 1;
    dst[0] = 9;
    blk_copy(dst + 1, dst);
    for (i = 0; i <= 300; i++) if (dst[i] != 9) bad = 1;
    Assert(!bad && dst[301] == 0xAA, "overlap behaves as the loop");
}

static void test_fill(void)
{
    int i, bad = 0;
    reset();
    blk_fill(dst, 3);
    for (i = 0; i < 300; i++) if (dst[i] != 3) bad = 1;
    Assert(!bad && dst[300] == 0xAA, "300 byte fill");
    blk_zero(dst);
    Assert(dst[0] == 0 && dst[4] == 0 && dst[5] == 3, "5 byte zero");
}

static void test_kept(void)
{
    unsigned char a[12], b[12];
    int i;
    reset();
    keep_index_value(a);
    Assert(a[0] == 0 && a[9] == 9, "index stored");
    keep_changed_byte(a, src);
    Assert(a[9] == (unsigned char)(src[9] + 1), "byte changed");
    gp = dst;
    keep_global_pointer(src);
    Assert(memcmp(dst, src, 10) == 0, "through a global pointer");
    keep_volatile(src);
    for (i = 0; i < 8; i++) Assert(vdst[i] == src[i], "volatile copy");
    keep_first_byte(a, src);
    Assert(a[9] == src[0], "first byte");
    keep_two_stores(a, b);
    Assert(a[9] == 1 && b[9] == 2, "two stores");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("copy and fill loops");
    suite_add_test(test_copy);
    suite_add_test(test_fill);
    suite_add_test(test_kept);
    return suite_run();
}
