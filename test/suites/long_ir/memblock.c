/* memcpy, memset and `= {0}` with a constant count are inline on every CPU, counted in C and, above 256
   bytes, B (mem-inline-808x). With a variable count, and for strcpy and strchr where they are not inline,
   the builtin calls the library's callee form (builtin-callee). memblock_asm.ok checks the 8080 text. */
#include <string.h>
#include "test.h"

typedef unsigned char u8;

static u8 src[700], dst[700];

static void fill(void)
{
    unsigned int i;
    for (i = 0; i < 700; i++) { src[i] = (u8)(i * 7u + (i >> 8)); dst[i] = 0xee; }
}

/* dst[1..n] is src[3..], and nothing around it changed */
static int copied(volatile unsigned int n)
{
    volatile unsigned int i;
    if (dst[0] != 0xee) return 0;
    for (i = 0; i < n; i++) if (dst[i + 1] != src[i + 3]) return 0;
    return dst[n + 1] == 0xee;
}

static int filled(volatile unsigned int n, volatile u8 v)
{
    volatile unsigned int i;
    if (dst[0] != 0xee) return 0;
    for (i = 0; i < n; i++) if (dst[i + 1] != v) return 0;
    return dst[n + 1] == 0xee;
}

#define COPY(N) __attribute__((noinline)) u8 *copy##N(u8 *d, u8 *s) { return (u8 *)memcpy(d, s, N) + 1; }
#define FILL(N) __attribute__((noinline)) u8 *fill##N(u8 *d, u8 v) { return (u8 *)memset(d, v, N) + 1; }
#define EACH(M) M(1) M(3) M(4) M(8) M(9) M(16) M(255) M(256) M(257) M(512) M(600)
EACH(COPY)
EACH(FILL)

#define CHECK_COPY(N) fill(); Assert(copy##N(dst + 1, src + 3) == dst + 2 && copied(N), "copy " #N);
#define CHECK_FILL(N) fill(); Assert(fill##N(dst + 1, 0x5a) == dst + 2 && filled(N, 0x5a), "fill " #N);

static void test_const(void)
{
    EACH(CHECK_COPY)
    EACH(CHECK_FILL)
}

__attribute__((noinline)) u8 *copyn(u8 *d, u8 *s, unsigned int n) { u8 *r = memcpy(d, s, n); return r + s[0] - s[0]; }
__attribute__((noinline)) u8 *filln(u8 *d, u8 v, unsigned int n) { u8 *r = memset(d, v, n); return r + d[0] - d[0]; }

static void test_variable(void)
{
    static const unsigned int ns[] = { 0, 1, 5, 255, 256, 300 };
    u8 i;
    for (i = 0; i < 6; i++) {
        fill();
        Assert(copyn(dst + 1, src + 3, ns[i]) == dst + 1 && copied(ns[i]), "variable copy");
        fill();
        Assert(filln(dst + 1, 0xa5, ns[i]) == dst + 1 && filled(ns[i], 0xa5), "variable fill");
    }
}

/* registers and locals held across the block operations */
__attribute__((noinline)) unsigned int held(u8 *d, u8 *s, unsigned int k, u8 b)
{
    unsigned int t = k * 3u, i;
    for (i = 0; i < 3; i++) {
        memcpy(d, s, 20);
        t += d[i] + b;
        memset(d, b, 12);
        t ^= d[11];
        d += 20;
    }
    return t + k + b;
}

struct big { u8 a[11]; int n; long l; };

__attribute__((noinline)) long zeroed(u8 x)
{
    struct big z = { 0 };
    u8 i;
    long s = z.n + z.l;
    for (i = 0; i < 11; i++) s += z.a[i];
    z.a[x] = x;
    return s + z.a[x];
}

static void test_mixed(void)
{
    volatile unsigned int t = 300u, i;
    char buf[12];
    fill();
    for (i = 0; i < 3; i++) { t = t + src[i] + 9; t = t ^ (i == 9 ? 0 : 9); }
    Assert(held(dst, src, 100, 9) == t + 109, "values held across");
    Assert(dst[0] == 9 && dst[11] == 9 && dst[12] == src[12] && dst[52] == src[12], "blocks written");
    Assert(zeroed(4) == 4L, "zero initialiser");
    Assert(strcpy(buf, "hello") == buf && strcmp(buf, "hello") == 0, "strcpy");
    Assert(strchr(buf, 'l') == buf + 2 && strchr(buf, 'z') == 0, "strchr");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Memory builtins");
    suite_add_test(test_const);
    suite_add_test(test_variable);
    suite_add_test(test_mixed);
    return suite_run();
}
