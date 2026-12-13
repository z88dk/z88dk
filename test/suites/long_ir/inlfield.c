/* A static function called once, whose pointer parameter is only used at fixed
 * offsets (never stepped) and is given the address of a global, is inlined
 * however large it is: every field access becomes absolute (inline-single-addr).
 * `churn` is too big for the ordinary single-call limit. Its result is compared
 * with an identical function reached through a pointer that is not a global
 * address, which keeps it a real call, and a stepping loop over a global array
 * checks that the other shape is unaffected.
 */
#include "test.h"

#define NI __attribute__((noinline))

struct st { int a, b, c, d, e; };
static struct st G, H;
static unsigned char arr[40];

static unsigned int churn(struct st *p, int it)
{
    unsigned int chk = 0;
    int i;
    for (i = 0; i < it; i++) {
        p->a = (p->a + p->b) & 0x7fff;
        p->c = (p->c ^ p->a);
        if (p->c & 1) p->d = (p->d + p->e) & 0x7fff;
        else          p->e = (p->e + p->a) & 0x7fff;
        p->b = (p->b + p->c) & 0x7fff;
        chk = (chk + (unsigned int)p->a + (unsigned int)p->d) & 0xffffu;
    }
    return chk;
}

NI static unsigned int churn_ref(struct st *p, int it)
{
    volatile struct st *q = p;
    unsigned int chk = 0;
    int i;
    for (i = 0; i < it; i++) {
        q->a = (q->a + q->b) & 0x7fff;
        q->c = (q->c ^ q->a);
        if (q->c & 1) q->d = (q->d + q->e) & 0x7fff;
        else          q->e = (q->e + q->a) & 0x7fff;
        q->b = (q->b + q->c) & 0x7fff;
        chk = (chk + (unsigned int)q->a + (unsigned int)q->d) & 0xffffu;
    }
    return chk;
}

static unsigned int walk(unsigned char *p, int n)
{
    unsigned int s = 0;
    while (n-- > 0) s += *p++ * 3u;
    return s;
}

static void test_field(void)
{
    unsigned int r1, r2;
    G.a = 1; G.b = 2; G.c = 3; G.d = 4; G.e = 5;
    H = G;
    r1 = churn(&G, 300);
    r2 = churn_ref(&H, 300);
    Assert(r1 == r2, "churn checksum");
    Assert(G.a == H.a && G.b == H.b && G.c == H.c && G.d == H.d && G.e == H.e,
           "final fields");
}

static void test_walk(void)
{
    unsigned i;
    unsigned int e = 0;
    for (i = 0; i < sizeof arr; i++) { arr[i] = (unsigned char)(i * 7 + 1); e += arr[i] * 3u; }
    Assert(walk(arr, (int)sizeof arr) == e, "walk");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("inline global-address field walker");
    suite_add_test(test_field);
    suite_add_test(test_walk);
    return suite_run();
}
