#include "test.h"

/* A constant pointer steps by its element, at run time and in a static
   initialiser. A cast of an integer sum, a char step, a variable
   offset, compound assign, and a difference of two pointers stay put.
   The bare subscript was already the element. An integer cast of it
   has to stay there too. An integer cast around a pointer cast binds
   tighter than +, so the tail is an integer add. A character, an
   enumerator, and a narrow cast are promoted, then scaled. The
   same tail may start on the next line. A trailing cast at the end
   of the line scales the same way. A floating constant cast to an
   integer, (int)2.5, is that integer count. */

struct S { int a; int b; int c; };

enum E { E2 = 2, Eneg = -1 };

#define BASE 0x4000u

static int *st_p = (int *)BASE + 1;
static int *st_m = (int *)BASE - 1;
static int *st_f = 3 + (int *)BASE;
static struct S *st_q = (struct S *)0x6000 + 2;
static long *st_l = (long *)BASE + 1;
static int *st_two = (int *)BASE + 1 + 1;
static int *st_back = (int *)BASE - 1 - 1;
static int *st_cast = (int *)(BASE + 1);
static char *st_c = (char *)BASE + 3;
static int *st_sub = &((int *)BASE)[1];
static int *st_neg = (int *)BASE + (-1);
static int *st_cha = (int *)BASE + 'a';
static int *st_e2 = (int *)BASE + E2;
static int *st_en = (int *)BASE + Eneg;
static int *st_me = (int *)BASE - E2;
static int *st_ica = (int *)BASE + (int)'a';
static int *st_ep = (int *)BASE + (E2 + 1);
static int *st_ie = (int *)BASE + (int)E2;
static int *st_uc = (int *)BASE + (unsigned char)200;
static int *st_sc = (int *)BASE + (signed char)-100;
/* 80cc still drops the integer cast and scales the pointer tail.
   These statics are the sccz80 lock. The runtime twins run on both. */
#ifndef __80CC
static unsigned st_iu1 = (unsigned)(int *)BASE + 1;
static unsigned st_iu2 = (unsigned)(int *)BASE + 2;
static unsigned st_su = (unsigned)(struct S *)0x6000 + 2;
static int st_ii = (int)(int *)BASE + 1;
static unsigned st_ml = (unsigned)(int *)BASE
    + 1;
static unsigned st_m3 = (unsigned)(int *)
    BASE + 1;
static unsigned st_m1 = (unsigned)(int *)BASE
    + 2;
static unsigned st_m5 = (unsigned)((int *)BASE + 1)
    + 1;
static unsigned st_arr[2] = {
    1,
    (unsigned)(int *)BASE
        + 2
};
static unsigned st_bs = (unsigned)(int *)BASE \
    + 1;
/* The outer cast is alone at end of line. The operand cast is next.
   The tail is an integer add. */
static unsigned st_y1 = (unsigned)
    (int *)BASE + 1;
static unsigned st_y2 = (unsigned)
    (int *)BASE
    + 1;
static unsigned st_y3 = (unsigned)
    ((int *)BASE) + 1;
static unsigned st_y5 = (long)
    (int *)BASE + 1;
static unsigned st_ym = (unsigned)
    (int *)BASE - 1;
static unsigned st_ya[1] = { (unsigned)
    (int *)BASE + 1 };
static struct S st_ys = { 0, (unsigned)
    (int *)BASE + 1, 0 };
/* Pointer cast alone at end of line. A number or a parenthesised
   number on the next line scales. 80cc rejects the static. */
static int *st_q1 = (int *)
    BASE + 2;
static int *st_q2 = (int *)
    0x4000 + 2;
static int *st_q4 = (int *)
    (BASE) + 2;
/* The trailing cast is alone at end of line. A number, a name, or a
   parenthesised number on the next line scales. */
static int *st_s2 = (int *)(unsigned)
    0x4000 + 2;
static int *st_s8 = (int *)(int *)
    0x4000 + 2;
static int *st_t1 = (int *)(unsigned)
    BASE + 2;
static int *st_t2 = (int *)(unsigned)
    (BASE) + 2;
static int *st_t3 = (int *)(int *)
    BASE + 2;
/* 80cc does not accept a fixed constant cast as a static initialiser. */
static int *st_ak = (int *)BASE + (int)2.5k;
static int *st_alk = (int *)BASE + (int)2.5lk;
#endif
static unsigned st_up = (unsigned)((int *)BASE + 1);
static int *st_f25 = (int *)BASE + (int)2.5;
static int *st_f20 = (int *)BASE + (int)2.0;
static int *st_fll = (int *)BASE + (long long)2.5;
static int *st_fu = (int *)BASE + (unsigned)3.9;
static int *st_fn = (int *)BASE + (unsigned)-2.5;
static int *st_f16 = (int *)BASE + (int)2.5f16;

static int *bare_sub(void)
{
    return &((int *)BASE)[1];
}

static unsigned cast_sub(void)
{
    return (unsigned)&((int *)BASE)[1];
}

static void test_runtime(void)
{
    int i = 3;
    int *p = (int *)BASE;
    int *typed;
    unsigned neg = (unsigned)((int *)BASE + (-1));

    typed = (int *)BASE - 1;

    Assert((unsigned)((int *)BASE + 1) == 0x4002, "int + 1 is 0x4002");
    Assert((unsigned)((int *)BASE - 1) == 0x3ffe, "int - 1 is 0x3ffe");
    Assert((unsigned)typed == 0x3ffe, "assigned int - 1 is 0x3ffe");
    Assert(_Generic((int *)BASE - 1, int *: 1, default: 0) == 1, "int - 1 stays int *");
    Assert((unsigned)((int *)BASE - 1 - 1) == 0x3ffc, "int - 1 - 1 is 0x3ffc");
    Assert(neg == 0x3ffe, "int + (-1) is 0x3ffe");
    Assert((unsigned)(3 + (int *)BASE) == 0x4006, "3 + int * is 0x4006");
    Assert((unsigned)((struct S *)0x6000 + 2) == 0x600c, "struct + 2 is 0x600c");
    Assert((unsigned)((long *)BASE + 1) == 0x4004, "long + 1 is 0x4004");
    Assert((unsigned)((int *)BASE + 1 + 1) == 0x4004, "two steps are 0x4004");
    Assert((unsigned)((int *)(BASE + 1)) == 0x4001, "cast of a sum stays 0x4001");
    Assert((unsigned)((char *)BASE + 3) == 0x4003, "char + 3 stays 0x4003");
    Assert((unsigned)((int *)BASE + i) == 0x4006, "variable offset stays 0x4006");
    p += 3;
    Assert((unsigned)p == 0x4006, "p += 3 stays 0x4006");
    Assert(((int *)0x4010 - (int *)BASE) == 8, "pointer difference stays 8");
    Assert((unsigned)bare_sub() == 0x4002, "bare subscript stays 0x4002");
    Assert(cast_sub() == 0x4002, "unsigned subscript is 0x4002");
    Assert((unsigned)((int *)BASE + 'a') == 0x40c2, "int + 'a' is 0x40c2");
    Assert((unsigned)((int *)BASE + E2) == 0x4004, "int + E2 is 0x4004");
    Assert((unsigned)((int *)BASE + Eneg) == 0x3ffe, "int + Eneg is 0x3ffe");
    Assert((unsigned)((int *)BASE - E2) == 0x3ffc, "int - E2 is 0x3ffc");
    Assert((unsigned)((int *)BASE + (int)'a') == 0x40c2, "int + (int)'a' is 0x40c2");
    Assert((unsigned)((int *)BASE + (E2 + 1)) == 0x4006, "int + (E2 + 1) is 0x4006");
    Assert((unsigned)((int *)BASE + (int)E2) == 0x4004, "int + (int)E2 is 0x4004");
    Assert((unsigned)((int *)BASE + (unsigned char)200) == 0x4190, "int + (unsigned char)200 is 0x4190");
    Assert((unsigned)((int *)BASE + (signed char)-100) == 0x3f38, "int + (signed char)-100 is 0x3f38");
    Assert((unsigned)((unsigned)(int *)BASE + 1) == 0x4001, "unsigned cast + 1 is 0x4001");
    Assert((unsigned)((unsigned)(int *)BASE + 2) == 0x4002, "unsigned cast + 2 is 0x4002");
    Assert((unsigned)((unsigned)(struct S *)0x6000 + 2) == 0x6002, "unsigned struct cast + 2 is 0x6002");
    Assert((int)(int *)BASE + 1 == 0x4001, "int cast + 1 is 0x4001");
    Assert((unsigned)((int *)BASE + 1) == 0x4002, "wrapped pointer sum stays 0x4002");
    Assert((unsigned)((unsigned)(int *)BASE
        + 1) == 0x4001, "multiline unsigned cast + 1 is 0x4001");
    Assert((unsigned)((unsigned)(int *)BASE
        + 2) == 0x4002, "multiline unsigned cast + 2 is 0x4002");
    Assert((unsigned)((unsigned)((int *)BASE + 1)
        + 1) == 0x4003, "multiline wrapped cast + 1 is 0x4003");
    Assert((unsigned)((unsigned)(int *)BASE \
        + 1) == 0x4001, "continued unsigned cast + 1 is 0x4001");
    Assert((unsigned)(int *)
        BASE + 1 == 0x4001, "pointer operand on the next line + 1 is 0x4001");
    Assert((unsigned)
        (int *)BASE + 1 == 0x4001, "integer cast then operand cast + 1 is 0x4001");
    Assert((unsigned)
        (int *)BASE
        + 1 == 0x4001, "integer cast, operand cast, tail on line 3 is 0x4001");
    Assert((unsigned)
        ((int *)BASE) + 1 == 0x4001, "integer cast then parenthesised operand + 1 is 0x4001");
    Assert((long)
        (int *)BASE + 1 == 0x4001, "long cast then operand cast + 1 is 0x4001");
    Assert((unsigned)
        (int *)BASE - 1 == 0x3fff, "integer cast then operand cast - 1 is 0x3fff");
    Assert((unsigned)((int *)
        BASE + 2) == 0x4004, "pointer cast, name on the next line + 2 is 0x4004");
    Assert((unsigned)((int *)
        0x4000 + 2) == 0x4004, "pointer cast, number on the next line + 2 is 0x4004");
    Assert((unsigned)((int *)
        (BASE) + 2) == 0x4004, "pointer cast, parenthesised number on the next line + 2 is 0x4004");
    Assert((unsigned)((int *)(unsigned)
        0x4000 + 2) == 0x4004, "trailing cast, number on the next line + 2 is 0x4004");
    Assert((unsigned)((int *)(int *)
        0x4000 + 2) == 0x4004, "trailing pointer cast, number on the next line + 2 is 0x4004");
    Assert((unsigned)((int *)(unsigned)
        BASE + 2) == 0x4004, "trailing cast, name on the next line + 2 is 0x4004");
    Assert((unsigned)((int *)(unsigned)
        (BASE) + 2) == 0x4004, "trailing cast, parenthesised name + 2 is 0x4004");
    Assert((unsigned)((int *)(int *)
        BASE + 2) == 0x4004, "trailing pointer cast, name on the next line + 2 is 0x4004");
    Assert((unsigned)((int *)BASE + (int)2.5) == 0x4004, "int + (int)2.5 is 0x4004");
    Assert((unsigned)((int *)BASE + (int)2.0) == 0x4004, "int + (int)2.0 is 0x4004");
    Assert((unsigned)((int *)BASE + (long long)2.5) == 0x4004, "int + (long long)2.5 is 0x4004");
    Assert((unsigned)((int *)BASE + (unsigned)3.9) == 0x4006, "int + (unsigned)3.9 is 0x4006");
    Assert((unsigned)((int *)BASE + (unsigned)-2.5) == 0x3ffc, "int + (unsigned)-2.5 is 0x3ffc");
    Assert((unsigned)((int *)BASE + (int)2.5f16) == 0x4004, "int + (int)2.5f16 is 0x4004");
    /* sccz80 folds (int)2.5k. 80cc emits l_fix16_f2sint. The 8080,
       8085 and gbz80 clibs do not provide that call. */
#if !defined(__80CC) || (!defined(__8080) && !defined(__GBZ80))
    Assert((unsigned)((int *)BASE + (int)2.5k) == 0x4004, "int + (int)2.5k is 0x4004");
#endif
#ifndef __80CC
    /* 80cc leaves (int)2.5lk as a call to l_fix32_f2sint. */
    Assert((unsigned)((int *)BASE + (int)2.5lk) == 0x4004, "int + (int)2.5lk is 0x4004");
#endif
    {
        int *vp = (int *)BASE;

        Assert((unsigned)(vp + (int)2.5) == 0x4004, "variable pointer + (int)2.5 is 0x4004");
    }
}

static void test_static(void)
{
    Assert((unsigned)st_p == 0x4002, "static int + 1 is 0x4002");
    Assert((unsigned)st_m == 0x3ffe, "static int - 1 is 0x3ffe");
    Assert((unsigned)st_f == 0x4006, "static 3 + int * is 0x4006");
    Assert((unsigned)st_q == 0x600c, "static struct + 2 is 0x600c");
    Assert((unsigned)st_l == 0x4004, "static long + 1 is 0x4004");
    Assert((unsigned)st_two == 0x4004, "static two steps are 0x4004");
    Assert((unsigned)st_back == 0x3ffc, "static two subtracts are 0x3ffc");
    Assert((unsigned)st_cast == 0x4001, "static cast of a sum stays 0x4001");
    Assert((unsigned)st_c == 0x4003, "static char + 3 stays 0x4003");
    Assert((unsigned)st_sub == 0x4002, "static subscript stays 0x4002");
    Assert((unsigned)st_neg == 0x3ffe, "static int + (-1) is 0x3ffe");
    Assert((unsigned)st_cha == 0x40c2, "static int + 'a' is 0x40c2");
    Assert((unsigned)st_e2 == 0x4004, "static int + E2 is 0x4004");
    Assert((unsigned)st_en == 0x3ffe, "static int + Eneg is 0x3ffe");
    Assert((unsigned)st_me == 0x3ffc, "static int - E2 is 0x3ffc");
    Assert((unsigned)st_ica == 0x40c2, "static int + (int)'a' is 0x40c2");
    Assert((unsigned)st_ep == 0x4006, "static int + (E2 + 1) is 0x4006");
    Assert((unsigned)st_ie == 0x4004, "static int + (int)E2 is 0x4004");
    Assert((unsigned)st_uc == 0x4190, "static int + (unsigned char)200 is 0x4190");
    Assert((unsigned)st_sc == 0x3f38, "static int + (signed char)-100 is 0x3f38");
#ifndef __80CC
    Assert(st_iu1 == 0x4001, "static unsigned cast + 1 is 0x4001");
    Assert(st_iu2 == 0x4002, "static unsigned cast + 2 is 0x4002");
    Assert(st_su == 0x6002, "static unsigned struct cast + 2 is 0x6002");
    Assert(st_ii == 0x4001, "static int cast + 1 is 0x4001");
    Assert(st_ml == 0x4001, "static multiline unsigned cast + 1 is 0x4001");
    Assert(st_m3 == 0x4001, "static pointer operand on the next line + 1 is 0x4001");
    Assert(st_m1 == 0x4002, "static multiline unsigned cast + 2 is 0x4002");
    Assert(st_m5 == 0x4003, "static multiline wrapped cast + 1 is 0x4003");
    Assert(st_arr[1] == 0x4002, "static array tail on the next line is 0x4002");
    Assert(st_bs == 0x4001, "static continued unsigned cast + 1 is 0x4001");
    Assert(st_y1 == 0x4001, "static integer cast then operand cast + 1 is 0x4001");
    Assert(st_y2 == 0x4001, "static integer cast, tail on line 3 is 0x4001");
    Assert(st_y3 == 0x4001, "static integer cast then parenthesised operand + 1 is 0x4001");
    Assert(st_y5 == 0x4001, "static long cast then operand cast + 1 is 0x4001");
    Assert(st_ym == 0x3fff, "static integer cast then operand cast - 1 is 0x3fff");
    Assert(st_ya[0] == 0x4001, "static array integer cast then operand cast + 1 is 0x4001");
    Assert(st_ys.b == 0x4001, "static member integer cast then operand cast + 1 is 0x4001");
    {
        static unsigned loc_ml = (unsigned)(int *)BASE
            + 1;
        static unsigned loc_y = (unsigned)
            (int *)BASE + 1;

        Assert(loc_ml == 0x4001, "function static multiline cast + 1 is 0x4001");
        Assert(loc_y == 0x4001, "function static integer cast then operand cast + 1 is 0x4001");
    }
    Assert((unsigned)st_ak == 0x4004, "static int + (int)2.5k is 0x4004");
    Assert((unsigned)st_alk == 0x4004, "static int + (int)2.5lk is 0x4004");
    Assert((unsigned)st_q1 == 0x4004, "static pointer cast, name on the next line + 2 is 0x4004");
    Assert((unsigned)st_q2 == 0x4004, "static pointer cast, number on the next line + 2 is 0x4004");
    Assert((unsigned)st_q4 == 0x4004, "static pointer cast, parenthesised number + 2 is 0x4004");
    Assert((unsigned)st_s2 == 0x4004, "static trailing cast, number on the next line + 2 is 0x4004");
    Assert((unsigned)st_s8 == 0x4004, "static trailing pointer cast, number on the next line + 2 is 0x4004");
    Assert((unsigned)st_t1 == 0x4004, "static trailing cast, name on the next line + 2 is 0x4004");
    Assert((unsigned)st_t2 == 0x4004, "static trailing cast, parenthesised name + 2 is 0x4004");
    Assert((unsigned)st_t3 == 0x4004, "static trailing pointer cast, name on the next line + 2 is 0x4004");
#endif
    Assert(st_up == 0x4002, "static wrapped pointer sum stays 0x4002");
    Assert((unsigned)st_f25 == 0x4004, "static int + (int)2.5 is 0x4004");
    Assert((unsigned)st_f20 == 0x4004, "static int + (int)2.0 is 0x4004");
    Assert((unsigned)st_fll == 0x4004, "static int + (long long)2.5 is 0x4004");
    Assert((unsigned)st_fu == 0x4006, "static int + (unsigned)3.9 is 0x4006");
    Assert((unsigned)st_fn == 0x3ffc, "static int + (unsigned)-2.5 is 0x3ffc");
    Assert((unsigned)st_f16 == 0x4004, "static int + (int)2.5f16 is 0x4004");
}

int suite_constptr(void)
{
    suite_setup("Constant pointer scale");
    suite_add_test(test_runtime);
    suite_add_test(test_static);
    return suite_run();
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    exit(suite_constptr());
}
