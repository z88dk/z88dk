/* Stores into _Bool become 0 or 1.
 *
 * 80cc is the oracle for the values, except where this file branches
 * on __80CC. Postfix ++/-- yields the old value here and the new value
 * in 80cc. A bit-field initialiser of 2 is normalised here and masked
 * to 0 by 80cc. A subscript step or compound assignment is normalised
 * here; 80cc stores the raw sum. A bit-field step is normalised here;
 * 80cc treats it as a 1-bit integer. signed _Bool, unsigned _Bool, a width
 * other than 1, and a string initialiser are diagnosed here and
 * accepted by 80cc (test_boolbad).
 */

#include "test.h"
#include <stdbool.h>

/* sccz80 postfix yields the old value. 80cc yields the new value. */
#ifndef __80CC
#define POST_WAS(old, neu) (old)
#else
#define POST_WAS(old, neu) (neu)
#endif

static _Bool g256 = 256;
static _Bool g0 = 0;
static _Bool g2 = 2;
static _Bool gneg = -1;
static _Bool garr[3] = { 0, 2, 256 };
static _Bool gdes[3] = { [0] = 0, [1] = 2, [2] = 256 };
static struct { _Bool a; _Bool b; } gs = { 256, 0 };
static struct { _Bool a; _Bool b; } gd = { .b = 256, .a = 0 };
static struct { _Bool b : 1; } gbit = { 2 };

static volatile unsigned char uc2 = 2;
static volatile unsigned char uc0 = 0;
static volatile signed char sc2 = 2;
static volatile signed char scneg = -1;
static volatile char ch2 = 2;
static volatile char ch0 = 0;
static volatile int vi = 256;
static volatile long vl = 65536L;
static volatile long long vll = 1LL << 32;
static volatile int hits;

static int tick(void)
{
    hits++;
    return 1;
}

static int raw(_Bool v)
{
    return v;
}

static int raw_smallc(_Bool v) __smallc
{
    return v;
}

static int raw_stdc(_Bool v) __stdc
{
    return v;
}

static int raw_fast(_Bool v) __z88dk_fastcall
{
    return v;
}

#ifndef __80CC
static int raw_sdcc(_Bool v) __z88dk_sdccdecl
{
    return v;
}
#endif

static int raw_multi(int a, _Bool v, int c)
{
    return v + (a == 7) * 16 + (c == 9) * 32;
}

static _Bool ret_int(int v)
{
    return v;
}

static _Bool ret_fast(int v) __z88dk_fastcall
{
    return v;
}

static _Bool ident(_Bool v)
{
    return v;
}

static void test_assign(void)
{
    _Bool b = 1;
    _Bool a[2];
    struct { int n; _Bool b; } s;
    _Bool *p;
    int n;

    b = b + 1;
    Assert(b == 1, "b = b + 1 stores 1");
    b = 0;
    b = b + 1;
    Assert(b == 1, "b = 0 + 1 stores 1");
    b = b + 0;
    Assert(b == 1, "b = b + 0 stores 1");
    b = 2;
    Assert(b == 1, "b = 2 stores 1");
    b = 0;
    Assert(b == 0, "b = 0 stores 0");
    b = 256;
    Assert(b == 1, "b = 256 stores 1");
    b = -1;
    Assert(b == 1, "b = -1 stores 1");
    b = 0x100;
    Assert(b == 1, "b = 0x100 stores 1");
    b = vi;
    Assert(b == 1, "b = volatile 256 stores 1");
    vi = 0;
    b = vi;
    Assert(b == 0, "b = volatile 0 stores 0");
    vi = 256;
    b = vl;
    Assert(b == 1, "b = 65536L stores 1");
    vl = 0;
    b = vl;
    Assert(b == 0, "b = 0L stores 0");
    vl = 65536L;
    b = vll;
    Assert(b == 1, "b = 2^32 stores 1");
    b = (_Bool)(void *)0;
    Assert(b == 0, "null pointer is 0");
    b = (_Bool)&b;
    Assert(b == 1, "non-null pointer is 1");
    b = 0.5;
    Assert(b == 1, "b = 0.5 stores 1");
    b = 0.0;
    Assert(b == 0, "b = 0.0 stores 0");
    b = 256.0;
    Assert(b == 1, "b = 256.0 stores 1");
    n = 1;
    b = n ? 256 : 0;
    Assert(b == 1, "ternary true stores 1");
    b = n ? 0 : 256;
    Assert(b == 0, "ternary true zero stores 0");
    b = (0, 256);
    Assert(b == 1, "comma stores 1");
    b = (256, 0);
    Assert(b == 0, "comma stores 0");

    a[0] = 2;
    a[1] = 0;
    Assert(a[0] == 1 && a[1] == 0, "array element store");
    p = &b;
    *p = 2;
    Assert(b == 1, "store through a pointer");
    s.n = 7;
    s.b = 256;
    Assert(s.b == 1 && s.n == 7, "struct member store");
    g256 = 2;
    Assert(g256 == 1, "global store");
}

static void test_init(void)
{
    _Bool b = 1;
    _Bool c = b + 1;
    _Bool d = 3;
    _Bool e = 0;
    _Bool braced = { 256 };
    static _Bool local = 2;
    _Bool *p;

    Assert(c == 1, "init from b + 1 is 1");
    Assert(d == 1, "init from 3 is 1");
    Assert(e == 0, "init from 0 is 0");
    Assert(braced == 1, "braced scalar init");
    Assert(local == 1, "local static init");
    Assert(g256 == 1 && g0 == 0 && g2 == 1 && gneg == 1, "file-scope scalars");
    Assert(garr[0] == 0 && garr[1] == 1 && garr[2] == 1, "array init");
    Assert(gdes[0] == 0 && gdes[1] == 1 && gdes[2] == 1, "designated array");
    Assert(gs.a == 1 && gs.b == 0, "struct init");
    Assert(gd.a == 0 && gd.b == 1, "designated struct");
    /* 80cc masks 2 down to the bit and stores 0. sccz80 normalises first. */
#ifndef __80CC
    Assert(gbit.b == 1, "bit-field init from 2");
#else
    Assert(gbit.b == 0, "80cc bit-field init masks 2 to 0");
#endif
    p = garr;
    Assert(p[2] == 1, "pointer to bool array");
}

static void test_cast(void)
{
    volatile int x = 256;

    Assert((_Bool)256 == 1, "cast of 256");
    Assert((_Bool)0 == 0, "cast of 0");
    Assert((_Bool)-1 == 1, "cast of -1");
    Assert((_Bool)0.5 == 1, "cast of 0.5");
    Assert((_Bool)x == 1, "runtime cast of 256");
    x = 0;
    Assert((_Bool)x == 0, "runtime cast of 0");
}

static void test_call(void)
{
    _Bool (*fp)(_Bool);
    int (*ffp)(_Bool) __z88dk_fastcall;

    Assert(raw(256) == 1 && raw(0) == 0 && raw(2) == 1, "smallc parameter");
    Assert(raw_smallc(256) == 1 && raw_stdc(256) == 1, "explicit conventions");
    Assert(raw_fast(256) == 1 && raw_fast(0) == 0, "fastcall parameter");
#ifndef __80CC
    Assert(raw_sdcc(256) == 1 && raw_sdcc(0) == 0, "sdccdecl parameter");
#endif
    Assert(ret_int(256) == 1 && ret_int(0) == 0, "return conversion");
    Assert(ret_fast(2) == 1, "fastcall return");
    fp = ident;
    Assert(fp(256) == 1 && fp(0) == 0, "function pointer argument");

    /* char, signed char, and unsigned char share KIND_CHAR with _Bool.
       The callee still sees 0 or 1. */
    Assert(raw(uc2) == 1 && raw(uc0) == 0, "unsigned char argument");
    Assert(raw(sc2) == 1 && raw(scneg) == 1, "signed char argument");
    Assert(raw(ch2) == 1 && raw(ch0) == 0, "char argument");
    Assert(raw((unsigned char)2) == 1 && raw((unsigned char)0) == 0, "constant unsigned char argument");
    Assert(raw((unsigned char)255) == 1, "constant unsigned char 255");
    Assert(raw((signed char)-1) == 1 && raw((signed char)0) == 0, "constant signed char argument");
    Assert(raw((char)2) == 1 && raw((char)0) == 0, "constant char argument");
    Assert(raw_smallc(uc2) == 1 && raw_smallc(scneg) == 1 && raw_smallc(ch0) == 0, "smallc char argument");
    Assert(raw_smallc((unsigned char)2) == 1 && raw_smallc((signed char)-1) == 1, "smallc constant char argument");
    Assert(raw_stdc(uc2) == 1 && raw_stdc(scneg) == 1 && raw_stdc(ch0) == 0, "stdc char argument");
    Assert(raw_stdc((unsigned char)255) == 1 && raw_stdc((char)0) == 0, "stdc constant char argument");
    Assert(raw_fast(uc2) == 1 && raw_fast(uc0) == 0 && raw_fast(scneg) == 1 && raw_fast(ch2) == 1, "fastcall char argument");
    Assert(raw_fast((unsigned char)2) == 1 && raw_fast((signed char)-1) == 1 && raw_fast((char)0) == 0, "fastcall constant char argument");
#ifndef __80CC
    Assert(raw_sdcc(uc2) == 1 && raw_sdcc(scneg) == 1 && raw_sdcc(ch0) == 0, "sdccdecl char argument");
    Assert(raw_sdcc((unsigned char)255) == 1 && raw_sdcc((signed char)0) == 0, "sdccdecl constant char argument");
#endif
    Assert(fp(uc2) == 1 && fp(scneg) == 1 && fp(ch0) == 0, "function pointer char argument");
    Assert(fp((unsigned char)2) == 1 && fp((signed char)-1) == 1 && fp((char)0) == 0, "function pointer constant char argument");
    ffp = raw_fast;
    Assert(ffp(uc2) == 1 && ffp(scneg) == 1 && ffp(ch2) == 1 && ffp((unsigned char)0) == 0, "fastcall function pointer char argument");
    Assert(raw_multi(7, uc2, 9) == 49 && raw_multi(7, uc0, 9) == 48, "multi-arg unsigned char");
    Assert(raw_multi(7, scneg, 9) == 49 && raw_multi(7, ch2, 9) == 49, "multi-arg signed char and char");
    Assert(raw_multi(7, (unsigned char)255, 9) == 49 && raw_multi(7, (signed char)0, 9) == 48, "multi-arg constant char");
    Assert(raw_multi(7, (char)2, 9) == 49, "multi-arg constant char 2");
}

static void test_step(void)
{
    _Bool b = 0;
    _Bool a[3];
    struct { int n; _Bool b; } s;
    struct { _Bool b : 1; } bf;
    _Bool *p;
    int v;
    int i;
    int guard = 0x5a5a;

    v = ++b;
    Assert(v == 1 && b == 1, "prefix ++ from 0");
    v = ++b;
    Assert(v == 1 && b == 1, "prefix ++ from 1");
    v = --b;
    Assert(v == 0 && b == 0, "prefix -- from 1");
    v = --b;
    Assert(v == 1 && b == 1, "prefix -- from 0");

    b = 0;
    v = b++;
    Assert(v == POST_WAS(0, 1) && b == 1, "postfix ++ from 0");
    b = 1;
    v = b++;
    Assert(v == 1 && b == 1, "postfix ++ from 1");
    b = 1;
    v = b--;
    Assert(v == POST_WAS(1, 0) && b == 0, "postfix -- from 1");
    b = 0;
    v = b--;
    Assert(v == POST_WAS(0, 1) && b == 1, "postfix -- from 0");

    g0 = 0;
    v = g0++;
    Assert(v == POST_WAS(0, 1) && g0 == 1, "global postfix");
    p = &b;
    *p = 0;
    v = (*p)++;
    Assert(v == POST_WAS(0, 1) && b == 1, "pointer postfix");
    a[0] = 1;
    a[1] = 0;
    a[2] = 0;
    i = 0;
    v = a[i++]++;
    Assert(guard == 0x5a5a && i == 1 && v == 1, "a[i++]++ once");
#ifndef __80CC
    Assert(a[0] == 1, "subscript step stores 1");
#else
    /* The expression result is 1. The stored byte is the raw sum. */
    Assert(a[0] == 2, "80cc subscript step stores the raw sum");
#endif
    hits = 0;
    a[1] = 1;
    v = a[tick()]++;
    Assert(hits == 1 && v == 1, "a[f()]++ once");
#ifndef __80CC
    Assert(a[1] == 1, "call-index step stores 1");
#else
    Assert(a[1] == 2, "80cc call-index step stores the raw sum");
#endif

    s.n = 7;
    s.b = 0;
    v = s.b++;
    Assert(v == POST_WAS(0, 1) && s.b == 1 && s.n == 7, "member postfix");

    /* 80cc steps a bool bit-field as a 1-bit integer: no 0/1 normalisation. */
#ifndef __80CC
    bf.b = 0;
    v = ++bf.b;
    Assert(v == 1 && bf.b == 1, "bit-field prefix ++ from 0");
    v = ++bf.b;
    Assert(v == 1 && bf.b == 1, "bit-field prefix ++ from 1");
    v = --bf.b;
    Assert(v == 0 && bf.b == 0, "bit-field prefix -- from 1");
    v = --bf.b;
    Assert(v == 1 && bf.b == 1, "bit-field prefix -- from 0");
    bf.b = 0;
    v = bf.b++;
    /* putstk leaves the masked bit, then the unstep runs. */
    Assert(v == 0 && bf.b == 1, "bit-field postfix ++ from 0");
    bf.b = 1;
    v = bf.b++;
    Assert(v == 0 && bf.b == 1, "bit-field postfix ++ from 1");
    bf.b = 1;
    v = bf.b--;
    Assert(v == 1 && bf.b == 0, "bit-field postfix -- from 1");
    bf.b = 0;
    v = bf.b--;
    Assert(v == 2 && bf.b == 1, "bit-field postfix -- from 0");
#else
    bf.b = 0;
    v = ++bf.b;
    Assert(v == 1 && bf.b == 1, "80cc bit-field prefix ++ from 0");
    bf.b = 1;
    v = ++bf.b;
    Assert(v == 2 && bf.b == 0, "80cc bit-field prefix ++ from 1");
    bf.b = 1;
    v = --bf.b;
    Assert(v == 0 && bf.b == 0, "80cc bit-field prefix -- from 1");
    bf.b = 0;
    v = --bf.b;
    Assert(v == -1 && bf.b == 1, "80cc bit-field prefix -- from 0");
    bf.b = 0;
    v = bf.b++;
    Assert(v == 1 && bf.b == 1, "80cc bit-field postfix ++ from 0");
    bf.b = 1;
    v = bf.b++;
    Assert(v == 2 && bf.b == 0, "80cc bit-field postfix ++ from 1");
    bf.b = 1;
    v = bf.b--;
    Assert(v == 0 && bf.b == 0, "80cc bit-field postfix -- from 1");
    bf.b = 0;
    v = bf.b--;
    Assert(v == -1 && bf.b == 1, "80cc bit-field postfix -- from 0");
#endif
#ifndef __80CC
    Assert(gbit.b == 1, "global bit-field still 1");
#else
    Assert(gbit.b == 0, "80cc global bit-field init masks 2");
#endif
}

static void test_compound(void)
{
    _Bool b = 1;
    _Bool a[2];

    b += 2;
    Assert(b == 1, "b += 2 stores 1");
    b = 0;
    b += 1;
    Assert(b == 1, "b += 1 stores 1");
    a[0] = 0;
    a[1] = 0;
    hits = 0;
    a[tick()] += 2;
    /* 80cc evaluates the index once and stores the raw sum. */
#ifndef __80CC
    Assert(hits == 1 && a[1] == 1, "a[f()] += 2 once");
#else
    Assert(hits == 1 && a[1] == 2, "80cc subscript compound keeps the raw sum");
#endif
}

static void test_type(void)
{
    _Bool b = 0;
    unsigned char c = 0;

    Assert(sizeof(_Bool) == 1, "sizeof _Bool");
    Assert(sizeof(b) == 1, "sizeof a bool object");
    Assert(_Generic(b, _Bool: 1, unsigned char: 2, default: 3) == 1, "_Generic bool");
    Assert(_Generic(c, _Bool: 1, unsigned char: 2, default: 3) == 2, "_Generic uchar");
    Assert(_Generic(b, unsigned char: 2, default: 3) == 3, "uchar does not match bool");
#ifndef __80CC
    Assert(sizeof(typeof(b)) == 1, "typeof bool");
    Assert(_Generic(typeof(b), _Bool: 1, default: 0) == 1, "typeof is _Bool");
#endif
}

static void test_stdbool_name(void)
{
    bool b = 2;

    Assert(sizeof(bool) == 1, "sizeof bool");
    Assert(true == 1 && false == 0, "true and false");
    Assert(b == 1, "bool stores 1");
    Assert(_Generic(b, _Bool: 1, unsigned char: 2, default: 3) == 1, "bool is _Bool");
    b = false;
    Assert(b == 0, "bool false stores 0");
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("Bool");
    suite_add_test(test_assign);
    suite_add_test(test_init);
    suite_add_test(test_cast);
    suite_add_test(test_call);
    suite_add_test(test_step);
    suite_add_test(test_compound);
    suite_add_test(test_type);
    suite_add_test(test_stdbool_name);
    return suite_run();
}
