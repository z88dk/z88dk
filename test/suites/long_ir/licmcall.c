/* A call to a pure function (ADR 0145) with arguments that do not change in the
 * loop is made once, before the loop, when nothing in the loop can change what
 * the function reads (licm-call). hoist_* loops must leave the call outside the
 * loop; keep_* loops must keep it inside, and still give the right answer. Each
 * result is checked against the same arithmetic through volatiles, which the
 * optimiser cannot move. The makefile reads the asm of the hoist_* and keep_*
 * functions that have a loop entered unconditionally; a loop that tests its count
 * at the top may run no times, so a call in its body is left in place.
 */
#include "test.h"

#define NI __attribute__((noinline))

static unsigned char gbuf[64];
static unsigned int gk = 3;

/* pure: read memory, write nothing but their own frame */
NI static unsigned int hc_sum(unsigned char *p, unsigned int n)
{
    unsigned int s = 0;
    while (n--) s += *p++;
    return s;
}
NI static unsigned int hc_k(void) { return gk * 5 + 1; }
NI static unsigned int hc_len(const unsigned char *p)
{
    unsigned int n = 0;
    while (p[n]) n++;
    return n;
}
NI static unsigned int hc_sq(unsigned int x) { return x * x + 1; }
NI static unsigned int hc_inc(unsigned int x) { return x + hc_k(); }

NI unsigned int hoist_xor(void)
{
    unsigned int acc = 0, r;
    for (r = 0; r < 9; r++) acc ^= hc_sum(gbuf, 64);
    return acc;
}

NI unsigned int hoist_add(void)
{
    unsigned int acc = 0, r;
    for (r = 0; r < 7; r++) acc += hc_k();
    return acc;
}

NI unsigned int hoist_cond(const unsigned char *s)
{
    unsigned int i, t = 0;
    for (i = 0; i < hc_len(s); i++) t += s[i];
    return t;
}

NI unsigned int hoist_nested(void)
{
    unsigned int a = 0, i, j;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 3; j++) a += hc_sum(gbuf, 16) + j;
    return a;
}

/* invariant in the inner loop, not in the outer one. The inner loop tests its
   count first, so the call is not certain to run and stays (checked for the
   answer only). */
NI unsigned int hoist_inner(void)
{
    unsigned int a = 0, i, j;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 3; j++) a += hc_sum(gbuf + i, 16) + j;
    return a;
}

NI unsigned int hoist_chain(void)
{
    unsigned int a = 0, r;
    for (r = 0; r < 5; r++) a += hc_inc(hc_k());
    return a;
}

/* the loop writes what the function reads */
NI unsigned int keep_store(void)
{
    unsigned int acc = 0, i;
    for (i = 0; i < 8; i++) {
        gbuf[i] = (unsigned char)(i + 1);
        acc += hc_sum(gbuf, 8);
    }
    return acc;
}

/* the argument changes */
NI unsigned int keep_var(void)
{
    unsigned int acc = 0, i;
    for (i = 0; i < 6; i++) acc += hc_sq(i);
    return acc;
}

/* the call runs on some iterations only */
NI unsigned int keep_cond(unsigned int n)
{
    unsigned int acc = 0, i;
    for (i = 0; i < n; i++)
        if (i & 1) acc += hc_k();
    return acc;
}

/* the loop changes the global the function reads */
NI unsigned int keep_effect(void)
{
    unsigned int acc = 0, r;
    for (r = 0; r < 5; r++) {
        acc += hc_k();
        gk++;
    }
    return acc;
}

/* the count is known only at run time, and may be zero */
NI unsigned int zero_trip(unsigned int n)
{
    unsigned int acc = 0, i;
    for (i = 0; i < n; i++) acc ^= hc_sum(gbuf, 64);
    return acc;
}

/* loops that test their count at the top, so that may run no times: the call is made once
   behind a copy of the test (hoist), unless the call is not certain to run on every trip
   once the test has passed (keep) */
NI unsigned int top_n(unsigned int n)
{
    unsigned int acc = 0, i;
    for (i = 0; i < n; i++) acc ^= hc_sum(gbuf, 64);
    return acc;
}

NI unsigned int top_expr(unsigned int n)             /* the test computes its bound */
{
    unsigned int acc = 0, i;
    for (i = 0; i < n + 1; i++) acc ^= hc_sum(gbuf, 64);
    return acc;
}

NI unsigned int top_break(unsigned int n)            /* leaves before the call on trip 3 */
{
    unsigned int acc = 0, i;
    for (i = 0; i < n; i++) {
        if (i == 3) break;
        acc ^= hc_sum(gbuf, 64);
    }
    return acc;
}

NI unsigned int top_cond(unsigned int n)             /* the call is on odd trips only */
{
    unsigned int acc = 0, i;
    for (i = 0; i < n; i++)
        if (i & 1) acc ^= hc_sum(gbuf, 64);
    return acc;
}

NI unsigned int top_store(unsigned int n)            /* the loop writes what the call reads */
{
    unsigned int acc = 0, i;
    for (i = 0; i < n; i++) {
        gbuf[0] = (unsigned char)(i + 1);
        acc ^= hc_sum(gbuf, 64);
    }
    return acc;
}


/* a function that indexes and writes a local array is still pure (ADR 0174) */
NI static unsigned int hc_vm(unsigned int n)
{
    unsigned int r[8], i;
    for (i = 0; i < 8; i++) r[i] = 0;
    for (i = 0; i < n; i++) r[(i * 3) & 7] += i + 1;
    return r[1] + r[2] * 3 + r[5];
}
/* the local array's address leaves the function through a store, so it is not */
static unsigned int *gesc;
static unsigned int gcnt;
NI static unsigned int hc_esc(unsigned int n)
{
    unsigned int r[4], i;
    for (i = 0; i < 4; i++) r[i] = n + i;
    gesc = r;
    gcnt++;
    return r[1];
}
/* a pointer that is a local array on one path and the caller's on the other */
static unsigned int gout[4];
NI static unsigned int hc_mix(unsigned int *p, unsigned int c)
{
    unsigned int r[4], *q = c ? r : p;
    q[0] += 1;
    return c + 1;
}
NI unsigned int hoist_local(void)
{
    unsigned int acc = 0, r;
    for (r = 0; r < 5; r++) acc += hc_vm(9);
    return acc;
}
NI unsigned int keep_esc(void)
{
    unsigned int acc = 0, r;
    for (r = 0; r < 5; r++) acc += hc_esc(7);
    return acc;
}
NI unsigned int keep_mix(void)
{
    unsigned int acc = 0, r;
    for (r = 0; r < 5; r++) acc += hc_mix(gout, 0);
    return acc;
}

static unsigned int ref_sum(unsigned int n)
{
    volatile unsigned int s = 0, i;
    for (i = 0; i < n; i++) s += gbuf[i];
    return s;
}

static void fill(void)
{
    unsigned int i;
    for (i = 0; i < sizeof gbuf; i++) gbuf[i] = (unsigned char)(i * 3 + 1);
}

static void test_hoist(void)
{
    unsigned char str[8] = { 5, 6, 7, 8, 9, 0, 0, 0 };
    volatile unsigned int vt, vi, va;
    unsigned int k, exp;

    fill();
    gk = 3;
    Assert(hoist_xor() == ref_sum(64), "xor of 9 equal sums");
    Assert(hoist_add() == 7u * (gk * 5 + 1), "add of a call with no arguments");
    for (vt = 0, vi = 0; vi < 5; vi++) vt += str[vi];
    Assert(hoist_cond(str) == vt, "call in the loop condition");
    for (va = 0, vi = 0; vi < 4; vi++) {
        volatile unsigned int vj;
        for (vj = 0; vj < 3; vj++) va += ref_sum(16) + vj;
    }
    Assert(hoist_nested() == va, "call hoisted out of both loops");
    for (va = 0, vi = 0; vi < 4; vi++) {
        volatile unsigned int vj, vs, vm;
        for (vj = 0; vj < 3; vj++) {
            for (vs = 0, vm = 0; vm < 16; vm++) vs += gbuf[vi + vm];
            va += vs + vj;
        }
    }
    Assert(hoist_inner() == va, "call hoisted out of the inner loop only");
    k = gk * 5 + 1;
    exp = 5u * (k + k);
    Assert(hoist_chain() == exp, "a call whose argument is a hoisted call");
}

static void test_keep(void)
{
    unsigned int i, exp, k;
    volatile unsigned int vk;

    fill();
    gk = 3;
    {
        unsigned char m[8];
        volatile unsigned int vs, vx = 0;
        unsigned int j;
        for (j = 0; j < 8; j++) m[j] = (unsigned char)(j * 3 + 1);
        for (i = 0; i < 8; i++) {
            m[i] = (unsigned char)(i + 1);
            for (vs = 0, j = 0; j < 8; j++) vs += m[j];
            vx += vs;
        }
        exp = vx;
    }
    Assert(keep_store() == exp, "the loop writes the array the function reads");
    fill();
    for (exp = 0, i = 0; i < 6; i++) exp += i * i + 1;
    Assert(keep_var() == exp, "the argument changes");
    Assert(keep_cond(7) == 3u * (gk * 5 + 1), "called on odd iterations only");
    for (vk = 3, exp = 0, i = 0; i < 5; i++, vk++) exp += vk * 5 + 1;
    k = keep_effect();
    Assert(k == exp, "the loop changes a global the function reads");
    Assert(gk == 8, "gk after keep_effect");
    gk = 3;
}


static void test_local_stores(void)
{
    volatile unsigned int vn;
    unsigned int r[8], i, exp = 0, one;

    for (i = 0; i < 8; i++) r[i] = 0;
    for (vn = 9, i = 0; i < vn; i++) r[(i * 3) & 7] += i + 1;
    one = r[1] + r[2] * 3 + r[5];
    Assert(hoist_local() == 5u * one, "pure function with a local array, called once");
    gcnt = 0;
    for (vn = 7, i = 0; i < 5; i++) exp += vn + 1;
    Assert(keep_esc() == exp, "local array escapes: result");
    Assert(gcnt == 5, "local array escapes: the call is made every time");
    gout[0] = 0;
    Assert(keep_mix() == 5, "caller's array written: result");
    Assert(gout[0] == 5, "caller's array written: the call is made every time");
}

static void test_zero_trip(void)
{
    fill();
    Assert(zero_trip(0) == 0, "no iterations");
    Assert(zero_trip(1) == ref_sum(64), "one iteration");
    Assert(zero_trip(4) == 0, "four equal xors");
    Assert(zero_trip(5) == ref_sum(64), "five equal xors");
}

static void test_top(void)
{
    unsigned int n, s;
    volatile unsigned int vi, vx;

    fill();
    s = ref_sum(64);
    for (n = 0; n < 7; n++) {
        for (vx = 0, vi = 0; vi < n; vi++) vx ^= s;
        Assert(top_n(n) == vx, "top-tested loop, call hoisted behind the test");
        for (vx = 0, vi = 0; vi < n + 1; vi++) vx ^= s;
        Assert(top_expr(n) == vx, "the test computes its bound");
        for (vx = 0, vi = 0; vi < n && vi < 3; vi++) vx ^= s;
        Assert(top_break(n) == vx, "exit before the call");
        for (vx = 0, vi = 0; vi < n; vi++) if (vi & 1) vx ^= s;
        Assert(top_cond(n) == vx, "call on odd trips");
    }
    for (n = 0; n < 5; n++) {
        /* trip i sets gbuf[0] to i + 1 (it held 1), so the sum is s + i */
        for (vx = 0, vi = 0; vi < n; vi++) vx ^= (s + vi);
        fill();
        Assert(top_store(n) == vx, "store in a top-tested loop");
    }
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Loop-invariant pure calls");
    suite_add_test(test_hoist);
    suite_add_test(test_keep);
    suite_add_test(test_local_stores);
    suite_add_test(test_zero_trip);
    suite_add_test(test_top);
    return suite_run();
}
