/* A byte read through a pointer that is stepped afterwards (`*p++`, `*p--`),
 * the pointer living in the frame (several live values compete for the
 * registers): the stepped pointer must reach its home and be the right value
 * on the next read and after the loop. The write-back no longer swaps the value
 * through DE, so a lost or doubled step shows up here.
 */
#include "test.h"

#define NI __attribute__((noinline))

static unsigned char src[24];
static unsigned char dst[24];

NI static unsigned int sum_fwd(const unsigned char *p, unsigned int n)
{
    unsigned int s = 0, t = 1;
    while (n--) { s += *p++; t ^= s; }
    return (unsigned int)(s + t);
}

NI static unsigned int sum_back(const unsigned char *p, unsigned int n)
{
    unsigned int s = 0, t = 1;
    p += n - 1;
    while (n--) { s += *p--; t ^= s; }
    return (unsigned int)(s + t);
}

/* two byte pointers walking at once, both read through post-steps */
NI static unsigned int copy_count(unsigned char *d, const unsigned char *s, unsigned int n)
{
    unsigned int k = 0, odd = 0;
    while (n--) {
        unsigned char c = *s++;
        *d++ = (unsigned char)(c + 1);
        if (c & 1) odd++;
        k++;
    }
    return k * 100u + odd;
}

/* the stepped pointer is used after the loop */
NI static unsigned int tail_distance(const unsigned char *start, unsigned int n)
{
    const unsigned char *p = start;
    unsigned int s = 0;
    while (n--) s += *p++;
    return (unsigned int)((unsigned int)(p - start) * 1000u + (s & 0x3FFu));
}

NI static unsigned char third(const unsigned char *p)
{
    unsigned char a = *p++;
    unsigned char b = *p++;
    unsigned char c = *p++;
    return (unsigned char)(a + b * 2 + c * 3);
}


/* the byte read is an argument of a small helper that gets inlined, with two
   other values live: the pointer is in the frame and must still be stored */
static unsigned int mix_one(unsigned int x, unsigned char b)
{
    unsigned char hi = (unsigned char)(x >> 8), lo = (unsigned char)x;
    hi = (unsigned char)(hi ^ b);
    return (unsigned int)((unsigned int)hi * 256u + lo);
}

NI static unsigned int mix_loop(const unsigned char *p, unsigned int n)
{
    unsigned int x = 0x1234u, old;
    unsigned char i;
    while (n--) {
        x = mix_one(x, *p++);
        for (i = 0; i < 3; i++) {
            old = x; x = x + x;
            if (old & 0x8000u) x = x ^ 0x1021u;
        }
    }
    return x;
}

static void test_post_step(void)
{
    unsigned int i, n, e;
    for (i = 0; i < sizeof src; i++) src[i] = (unsigned char)(i * 11u + 5u);
    for (n = 0; n <= sizeof src; n += 5) {
        unsigned int s = 0, t = 1, k;
        for (k = 0; k < n; k++) { s += src[k]; t ^= s; }
        Assert(sum_fwd(src, n) == (unsigned int)(s + t), "forward sum");
        if (n) {
            s = 0; t = 1;
            for (k = n; k > 0; k--) { s += src[k - 1]; t ^= s; }
            Assert(sum_back(src, n) == (unsigned int)(s + t), "backward sum");
        }
        {
            unsigned int odd = 0;
            for (k = 0; k < n; k++) if (src[k] & 1) odd++;
            Assert(copy_count(dst, src, n) == n * 100u + odd, "copy and count");
            for (k = 0; k < n; k++)
                Assert(dst[k] == (unsigned char)(src[k] + 1), "copied byte");
        }
        e = 0;
        for (k = 0; k < n; k++) e += src[k];
        Assert(tail_distance(src, n) == (unsigned int)(n * 1000u + (e & 0x3FFu)), "pointer after the loop");
    }
    for (n = 0; n <= 9; n += 3) {
        unsigned int x = 0x1234u, old, k;
        unsigned char b;
        for (k = 0; k < n; k++) {
            x = (unsigned int)((((x >> 8) ^ src[k]) & 0xFFu) * 256u + (x & 0xFFu));
            for (b = 0; b < 3; b++) { old = x; x = x + x; if (old & 0x8000u) x ^= 0x1021u; }
        }
        Assert(mix_loop(src, n) == x, "pointer stepped inside an inlined helper's argument");
    }
    Assert(third(src) == (unsigned char)(src[0] + src[1] * 2 + src[2] * 3), "three steps in a row");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("a byte read through a stepped pointer");
    suite_add_test(test_post_step);
    return suite_run();
}
