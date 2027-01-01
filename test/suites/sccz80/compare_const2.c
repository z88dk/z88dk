#include "test.h"
#include <stdio.h>
#include <stdlib.h>

/* Boundary and hole-closure compares moved out of compare_const.c
   so the rc2014 CODE image at 0x9000 stays inside 64K. */

/* 16-bit unsigned compared with an int constant at INT_MIN.
   The ranks match, so the int converts to unsigned and -32768 becomes
   32768u, which is inside the unsigned range. A bare -32768 does not fit
   in int, so that literal is long and the unsigned operand promotes to long. */
void test_compare_uint_intmin(void)
{
    volatile unsigned int u;
    volatile unsigned short s;
    volatile int vi;

#define FOUR(lhs, rhs, lt, le, gt, ge) do { \
        Assert(((lhs) < (rhs)) == (lt), #lhs " < " #rhs); \
        Assert(((lhs) <= (rhs)) == (le), #lhs " <= " #rhs); \
        Assert(((lhs) > (rhs)) == (gt), #lhs " > " #rhs); \
        Assert(((lhs) >= (rhs)) == (ge), #lhs " >= " #rhs); \
    } while (0)

    u = 0;
    FOUR(u, (int)-32768, 1, 1, 0, 0);
    FOUR(u, (short)-32768, 1, 1, 0, 0);
    FOUR(u, (-32767 - 1), 1, 1, 0, 0);
    s = 0;
    FOUR(s, (int)-32768, 1, 1, 0, 0);
    FOUR(s, (short)-32768, 1, 1, 0, 0);
    FOUR(s, (-32767 - 1), 1, 1, 0, 0);

    u = 32767;
    FOUR(u, (int)-32768, 1, 1, 0, 0);
    FOUR(u, (-32767 - 1), 1, 1, 0, 0);
    s = 32767;
    FOUR(s, (short)-32768, 1, 1, 0, 0);

    u = 32768;
    FOUR(u, (int)-32768, 0, 1, 0, 1);
    FOUR(u, (short)-32768, 0, 1, 0, 1);
    FOUR(u, (-32767 - 1), 0, 1, 0, 1);
    s = 32768;
    FOUR(s, (int)-32768, 0, 1, 0, 1);
    FOUR(s, (short)-32768, 0, 1, 0, 1);
    FOUR(s, (-32767 - 1), 0, 1, 0, 1);

    u = 65535;
    FOUR(u, (int)-32768, 0, 0, 1, 1);
    FOUR(u, (-32767 - 1), 0, 0, 1, 1);
    s = 65535;
    FOUR(s, (short)-32768, 0, 0, 1, 1);

    /* Literal -32768 has type long. Every unsigned int value is greater. */
    u = 0;
    Assert((u < -32768) == 0, "0u < -32768");
    Assert((u <= -32768) == 0, "0u <= -32768");
    Assert(u > -32768, "0u > -32768");
    Assert(u >= -32768, "0u >= -32768");
    u = 65535;
    Assert((u < -32768) == 0, "65535u < -32768");
    Assert(u >= -32768, "65535u >= -32768");

    /* A volatile int holds the value, so this is not a constant fold. */
    vi = -32768;
    u = 0;
    Assert(u < vi, "0u < volatile int INT_MIN");
    Assert((u >= vi) == 0, "0u >= volatile int INT_MIN");
    u = 32768;
    Assert((u < vi) == 0, "32768u < volatile int INT_MIN");
    Assert(u >= vi, "32768u >= volatile int INT_MIN");

    /* Unsigned maximum stays a real compare: equal is true for >= and <=. */
    u = 65535;
    Assert(u >= 65535u, "65535u >= 65535u");
    Assert(u <= 65535u, "65535u <= 65535u");
    Assert((u > 65535u) == 0, "65535u > 65535u");
    Assert((u < 65535u) == 0, "65535u < 65535u");
    u = 0;
    Assert((u >= 65535u) == 0, "0u >= 65535u");
    {
        volatile unsigned char c = 255;
        Assert(c >= 255, "255 >= 255");
        Assert(c <= 255, "255 <= 255");
        Assert((c > 255) == 0, "255 > 255");
    }
#undef FOUR
}



/* Side-effect probes: the call is never side-effect-free, so a range
   fold must keep it and compare at run time. */
static int se_hits;
static int se_tick_i(void) { se_hits++; return 1; }
static signed char se_tick_sc(void) { se_hits++; return (signed char)-1; }
static unsigned char se_tick_uc(void) { se_hits++; return (unsigned char)255; }
static int se_tick42(void) { se_hits++; return 42; }
static int se_sub_hits;
static int se_one(void) { se_sub_hits++; return 1; }
static int se_garr[4] = {10, 42, 30, 40};

/* A volatile read is observable through any operator or member lookup. */
static volatile int vg_value = 5;
struct vg_struct { int x; };
static volatile struct vg_struct vg_s = {5};
static volatile struct vg_struct *vg_sp = &vg_s;
static int vg_target = 5;
static volatile int *vg_pv = &vg_target;
static int * volatile vg_vp = &vg_target;



/* A range fold must not drop the left operand's evaluation. A call, a
   store, an increment or a comma makes the comparison's result carry
   that effect: marking it constant would make every consumer truncate
   the staged code, and the effect would be lost. These rows are the
   sccz80 side of cmpwiden.c's tick block. */
void test_compare_side_effect(void)
{
    volatile int vx;
    int x;
    int r;

    se_hits = 0;
    r = (se_tick_i() < 70000L);
    Assert(r == 1, "tick < 70000L");
    Assert(se_hits == 1, "tick < 70000L ran");

    /* 65535 against a signed int only folds under the converted-range
       rule; the call must run either way. */
    r = (se_tick_i() >= 65535);
    Assert(r == 0, "tick >= 65535");
    Assert(se_hits == 2, "tick >= 65535 ran");

    /* A signed char against 128..255: also newly inside the fold. */
    r = (se_tick_sc() < 200);
    Assert(r == 1, "sc tick < 200");
    Assert(se_hits == 3, "sc tick < 200 ran");

    r = (se_tick_i() < 32768);
    Assert(r == 1, "tick < 32768");
    Assert(se_hits == 4, "tick < 32768 ran");

    /* Every comparison operator over a call, one at a time. */
    r = 0;
    if (se_tick42() > 70000L) r += 100;
    Assert(r == 0, "tick42 > 70000L");
    Assert(se_hits == 5, "tick42 > 70000L ran");
    if (se_tick42() < -40000L) r += 100;
    Assert(r == 0, "tick42 < -40000L");
    Assert(se_hits == 6, "tick42 < -40000L ran");
    r += (se_tick42() == 70000L);
    Assert(r == 0, "tick42 == 70000L");
    Assert(se_hits == 7, "tick42 == 70000L ran");
    r += (se_tick42() <= 70000L);
    Assert(r == 1, "tick42 <= 70000L");
    Assert(se_hits == 8, "tick42 <= 70000L ran");
    r += (se_tick42() >= -40000L);
    Assert(r == 2, "tick42 >= -40000L");
    Assert(se_hits == 9, "tick42 >= -40000L ran");
    if (se_tick42() < 65535) r += 1;
    Assert(r == 3, "tick42 < 65535");
    Assert(se_hits == 10, "tick42 < 65535 ran");

    /* Equal-at-max never folds: a control row that must keep working. */
    se_hits = 0;
    r = (se_tick_uc() >= 65535u);
    Assert(r == 0, "uc tick >= 65535u");
    Assert(se_hits == 1, "uc tick >= 65535u ran");

    /* A postincrement stores: the value and the step must survive. */
    x = 5;
    r = (x++ < 70000L);
    Assert(r == 1, "x++ < 70000L");
    Assert(x == 6, "x++ stepped");

    /* The comma keeps its earlier operand's effect. */
    se_hits = 0;
    r = ((se_hits++, 1) < 70000L);
    Assert(r == 1, "comma < 70000L");
    Assert(se_hits == 1, "comma effect ran");

    /* An assignment result is the stored value, and the store is part
       of the expression's evaluation. */
    x = 3;
    r = ((x = 4) < 70000L);
    Assert(r == 1, "assign < 70000L");
    Assert(x == 4, "assign stored");

    /* A volatile read is observable, so the comparison reads it even
       when the range alone would decide the answer. */
    vx = 5;
    Assert((vx < 70000L) == 1, "volatile < 70000L");
    Assert((vx >= 65535) == 0, "volatile >= 65535");

    /* Commutative subscript: the left index is evaluated even when the
       array/pointer is parsed on the right. */
    se_sub_hits = 0;
    r = (se_one()[se_garr] < 70000L);
    Assert(r == 1, "commindex call < 70000L");
    Assert(se_sub_hits == 1, "commindex call ran");
    x = 1;
    r = ((x++)[se_garr] < 70000L);
    Assert(r == 1, "commindex x++ < 70000L");
    Assert(x == 2, "commindex x++ stepped");
    x = 2;
    r = ((x--)[se_garr] < 70000L);
    Assert(r == 1, "commindex x-- < 70000L");
    Assert(x == 1, "commindex x-- stepped");
    x = 0;
    r = ((++x)[se_garr] < 70000L);
    Assert(r == 1, "commindex ++x < 70000L");
    Assert(x == 1, "commindex ++x stepped");
    x = 2;
    r = ((--x)[se_garr] < 70000L);
    Assert(r == 1, "commindex --x < 70000L");
    Assert(x == 1, "commindex --x stepped");
    se_sub_hits = 0;
    r = (se_one()[se_garr] < 100);
    Assert(r == 1, "commindex in-range");
    Assert(se_sub_hits == 1, "commindex in-range ran");
}

/* Volatile reads behind operators, member lookup and pointer derefs stay
   observable and use the loaded value. */
void test_compare_volatile_paths(void)
{
    Assert(((vg_value + 0) < 70000L) == 1, "vg + 0");
    Assert(((vg_value | 0) < 70000L) == 1, "vg | 0");
    Assert(((vg_value & 0x7fff) < 70000L) == 1, "vg & mask");
    Assert(((!vg_value) < 70000L) == 1, "!vg");
    Assert(((vg_value << 0) < 70000L) == 1, "vg << 0");
    Assert(((vg_value * 1) < 70000L) == 1, "vg * 1");
    Assert(((vg_value, 1) < 70000L) == 1, "vg comma fold");
    Assert(((vg_value, 1) < 100) == 1, "vg comma in range");
    Assert(((vg_value ? 1 : 0) < 70000L) == 1, "vg ? 1 : 0");
    Assert(((vg_value ? 1 : 1) < 70000L) == 1, "vg ? 1 : 1");
    Assert(((vg_value < 100) < 70000L) == 1, "vg compare nested");
    Assert((vg_s.x < 70000L) == 1, "volatile member");
    Assert((vg_sp->x < 70000L) == 1, "pointer to volatile member");
    Assert((*vg_pv < 70000L) == 1, "volatile pointee");
    Assert((*vg_vp < 70000L) == 1, "volatile pointer object");
    Assert(((int)vg_value < 70000L) == 1, "volatile cast");
    Assert(((-vg_value) < 70000L) == 1, "volatile neg");
    Assert(((vg_value && 1) < 70000L) == 1, "vg && 1");
    Assert(((vg_value || 0) < 70000L) == 1, "vg || 0");
    Assert(((!(vg_value && 1)) < 70000L) == 1, "!(vg && 1)");
    Assert(((vg_value && 1) > 70000L) == 0, "vg && 1 > 70000L");
    Assert(((1 && vg_value) < 70000L) == 1, "1 && vg");
    Assert(((0 || vg_value) < 70000L) == 1, "0 || vg");

    Assert(((vg_value + 0) > 70000L) == 0, "vg + 0 false");
    Assert(((vg_value, 1) < 100) == 1, "vg comma keeps right");
    Assert((vg_sp->x > 70000L) == 0, "pointer volatile member false");
    Assert((*vg_pv > 70000L) == 0, "volatile pointee false");
    Assert((*vg_vp > 70000L) == 0, "volatile pointer object false");
}

/* A comparison used as an array index is the 0/1 carry value, not the
   operand bytes left in the primary. */
void test_compare_index_result(void)
{
    int a[4];
    volatile int vx;
    int vals[5];
    int i;

    vals[0] = -1;
    vals[1] = 0;
    vals[2] = 1;
    vals[3] = 99;
    vals[4] = 100;
    for (i = 0; i < 5; i++) {
        int expect = vals[i] >= 100;

        a[0] = a[1] = a[2] = a[3] = -1;
        vx = vals[i];
        a[(vx >= 100)] = 5;
        Assert(a[expect] == 5, "compare index");
        Assert(a[1 - expect] == -1, "compare index other slot");
    }

    /* The swapped orientation uses the same index conversion. */
    a[0] = a[1] = a[2] = a[3] = -1;
    vx = 100;
    (vx >= 100)[a] = 7;
    Assert(a[1] == 7 && a[0] == -1, "compare commindex");
    a[0] = a[1] = a[2] = a[3] = -1;
    vx = 5;
    (vx >= 100)[a] = 7;
    Assert(a[0] == 7 && a[1] == -1, "compare commindex false");
}

/* A comparison used as a constant's addend must contribute its 0/1
   result. A byte compare leaves the flag in the carry and the raw
   operand byte in the primary; the constant-add path has to turn the
   flag into the integer before it adds. */
void test_compare_const_addend(void)
{
    volatile int vx;
    int r;

    vx = -1;
    /* The cast compare alone is a real byte compare: true, 1. */
    r = ((unsigned char)vx >= 255);
    Assert(r == 1, "castcmp alone");

    /* A constant addend adds the boolean, not the operand byte. */
    r = (0 + ((unsigned char)vx >= 255));
    Assert(r == 1, "0 + castcmp");
    r = (1 + ((unsigned char)vx >= 255));
    Assert(r == 2, "1 + castcmp");
    r = (2 - ((unsigned char)vx >= 255));
    Assert(r == 1, "2 - castcmp");
    r = (0 | ((unsigned char)vx >= 255));
    Assert(r == 1, "0 | castcmp");

    /* A folded left addend routes the addition through the same
       constant path: 32768..65535 only fold under the converted-range
       rule, 70000L already folded before it. */
    r = ((vx >= 32768) + ((unsigned char)vx >= 255));
    Assert(r == 1, "fold32768 + castcmp");
    r = ((vx >= 40000L) + ((unsigned char)vx >= 255));
    Assert(r == 1, "fold40000L + castcmp");
    r = ((vx >= 70000L) + ((unsigned char)vx >= 255));
    Assert(r == 1, "fold70000L + castcmp");

    /* A boundary constant stays a real compare on the left too. */
    r = ((vx >= 100) + ((unsigned char)vx >= 255));
    Assert(r == 1, "nofold100 + castcmp");

    /* The reflected orientation: the compare is the left value. */
    r = (((unsigned char)vx >= 255) + 0);
    Assert(r == 1, "castcmp + 0");
    r = (((unsigned char)vx >= 255) - 0);
    Assert(r == 1, "castcmp - 0");

    /* The loop accumulator that summed operand bytes instead. */
    {
        int s = 0;
        int i;
        for (i = 0; i < 50; i++) {
            vx = i - 25;
            s += (vx >= 65535) + (vx >= 32768) + ((unsigned char)vx >= 255);
        }
        Assert(s == 1, "loop addend accumulator");
    }
}

/* A comparison used as a pointer addend is the 0/1 integer scaled by
   the pointed-to element size, in both orientations and for += and -=. */
void test_compare_pointer_addend(void)
{
    int ia[4];
    long la[4];
    char ca[4];
    volatile int vx;
    int *ip;
    long *lp;
    char *cp;
    int x = 1, y = 2;

    ia[0] = 11; ia[1] = 22; ia[2] = 33; ia[3] = 44;
    la[0] = 111; la[1] = 222; la[2] = 333; la[3] = 444;
    ca[0] = 11; ca[1] = 22; ca[2] = 33; ca[3] = 44;

    vx = 100;
    Assert(*(ia + (vx >= 100)) == 22, "int* + cmp true");
    Assert(*((vx >= 100) + ia) == 22, "cmp + int* true");
    Assert(*(ia + 1 - (vx >= 100)) == 11, "int* + 1 - cmp true");
    Assert((int)((ia + (vx >= 100)) - ia) == 1, "int* diff true");
    Assert((int)(((vx >= 100) + ia) - ia) == 1, "int* reverse diff true");
    Assert(*(ia + (x < y)) == 22, "int* + inline cmp true");
    Assert(*((x < y) + ia) == 22, "inline cmp + int* true");
    ip = ia + (vx >= 100);
    Assert(*ip == 22, "int* var true");
    ip = (vx >= 100) + ia;
    Assert(*ip == 22, "int* var reverse true");
    ip = ia;
    ip += (vx >= 100);
    Assert(*ip == 22, "int* += cmp true");
    ip = ia + 1;
    ip -= (vx >= 100);
    Assert(*ip == 11, "int* -= cmp true");

    vx = 5;
    Assert(*(ia + (vx >= 100)) == 11, "int* + cmp false");
    Assert(*((vx >= 100) + ia) == 11, "cmp + int* false");
    Assert(*(ia + 1 - (vx >= 100)) == 22, "int* + 1 - cmp false");
    Assert((int)((ia + (vx >= 100)) - ia) == 0, "int* diff false");
    Assert((int)(((vx >= 100) + ia) - ia) == 0, "int* reverse diff false");
    Assert(*(ia + (x > y)) == 11, "int* + inline cmp false");
    Assert(*((x > y) + ia) == 11, "inline cmp + int* false");
    ip = ia + (vx >= 100);
    Assert(*ip == 11, "int* var false");
    ip = ia;
    ip += (vx >= 100);
    Assert(*ip == 11, "int* += cmp false");
    ip = ia + 1;
    ip -= (vx >= 100);
    Assert(*ip == 22, "int* -= cmp false");

    vx = 100;
    Assert(*(la + (vx >= 100)) == 222, "long* + cmp true");
    Assert(*((vx >= 100) + la) == 222, "cmp + long* true");
    Assert((int)((la + (vx >= 100)) - la) == 1, "long* diff true");
    Assert((int)(((vx >= 100) + la) - la) == 1, "long* reverse diff true");
    lp = la + (vx >= 100);
    Assert(*lp == 222, "long* var true");
    lp = (vx >= 100) + la;
    Assert(*lp == 222, "long* var reverse true");
    lp = la;
    lp += (vx >= 100);
    Assert(*lp == 222, "long* += cmp true");
    lp = la + 1;
    lp -= (vx >= 100);
    Assert(*lp == 111, "long* -= cmp true");

    vx = 5;
    Assert(*(la + (vx >= 100)) == 111, "long* + cmp false");
    Assert(*((vx >= 100) + la) == 111, "cmp + long* false");
    Assert((int)((la + (vx >= 100)) - la) == 0, "long* diff false");
    Assert((int)(((vx >= 100) + la) - la) == 0, "long* reverse diff false");
    lp = la;
    lp += (vx >= 100);
    Assert(*lp == 111, "long* += cmp false");
    lp = la + 1;
    lp -= (vx >= 100);
    Assert(*lp == 222, "long* -= cmp false");

    vx = 100;
    Assert(*(ca + (vx >= 100)) == 22, "char* + cmp true");
    Assert(*((vx >= 100) + ca) == 22, "cmp + char* true");
    Assert((int)((ca + (vx >= 100)) - ca) == 1, "char* diff true");
    Assert((int)(((vx >= 100) + ca) - ca) == 1, "char* reverse diff true");
    cp = ca + (vx >= 100);
    Assert(*cp == 22, "char* var true");
    cp = (vx >= 100) + ca;
    Assert(*cp == 22, "char* var reverse true");
    cp = ca;
    cp += (vx >= 100);
    Assert(*cp == 22, "char* += cmp true");
    cp = ca + 1;
    cp -= (vx >= 100);
    Assert(*cp == 11, "char* -= cmp true");

    vx = 5;
    Assert(*(ca + (vx >= 100)) == 11, "char* + cmp false");
    Assert(*((vx >= 100) + ca) == 11, "cmp + char* false");
    Assert((int)((ca + (vx >= 100)) - ca) == 0, "char* diff false");
    Assert((int)(((vx >= 100) + ca) - ca) == 0, "char* reverse diff false");
    cp = ca;
    cp += (vx >= 100);
    Assert(*cp == 11, "char* += cmp false");
    cp = ca + 1;
    cp -= (vx >= 100);
    Assert(*cp == 22, "char* -= cmp false");
}


int suite_compare1()
{
    suite_setup("Compare1 Tests");
    suite_add_test(test_compare_uint_intmin);
    suite_add_test(test_compare_side_effect);
    suite_add_test(test_compare_volatile_paths);
    suite_add_test(test_compare_index_result);
    suite_add_test(test_compare_const_addend);
    suite_add_test(test_compare_pointer_addend);

    return suite_run();
}

int main(int argc, char *argv[])
{
    int  res = 0;

    res += suite_compare1();

    exit(res);
}
