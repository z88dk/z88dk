#include "test.h"
#include <stdint.h>

/* A ?: with a comparison in an arm, used as a condition, and one whose arms have different types. The result is a value: the test of it must not look
   at the carry that the comparison left. */

static unsigned char a, b;
static unsigned int  w;
static long          l;
static long long     q;
static double        d;

static int t1(int c)  { if (c ? a < b : a > b) return 1; return 0; }
static int t2(int c)  { return c ? a < b : a > b; }
static int t3(int c)  { if (!(c ? a == b : w != 14)) return 1; return 0; }
static int t4(int c)  { int n = 0; while (c ? a < b : w < 5) { n++; a++; w++; } return n; }
static int t5(int c)  { if ((c ? a == 1 : b == 1) && w) return 1; return 0; }
static int t6(int c)  { if (c ? a == 1 : w) return 1; return 0; }
static int t7(int c)  { if (c ? w : a == 1) return 1; return 0; }
static int t8(void)   { if (1 ? a < b : a > b) return 1; return 0; }
static int t9(void)   { if (0 ? a < b : a > b) return 1; return 0; }
static int t10(int c) { if (c ? l < 5 : l > 70000) return 1; return 0; }
static int t11(int c) { if (c ? l : a < b) return 1; return 0; }
static int t12(int c) { if (c ? a < b : l) return 1; return 0; }
static int t13(int c) { if (c ? !a : !b) return 1; return 0; }
static int t15(int c) { int n = 0; for (; c ? a != b : a == b; a++) n++; return n; }
static int t16(int c) { return (c ? a < b : a > b) ? 7 : 9; }
static int t17(int c) { if (c ? (a > 3 ? a < b : a > b) : a == b) return 1; return 0; }
static int t18(int c) { int n = 0; do n++; while (c ? n < a : n < b); return n; }
static int t19(int c) { if (w || (c ? a < b : a > b)) return 1; return 0; }
static int t20(int c) { if (c ? d < 2.0 : d > 2.0) return 1; return 0; }
static int t21(int c) { if (c ? q < 5 : q > 5) return 1; return 0; }
static int t22(int c) { if (c ? q : a < b) return 1; return 0; }
static int t23(int c) { if ((c ? *&a >> 4 != 14 : (*&a & 15) != 14)) return 1; return 0; }

static void set(unsigned char x, unsigned char y, unsigned int z) { a = x; b = y; w = z; }

void test_both_arms(void)
{
    set(1, 2, 3);
    assertEqual(t1(1), 1); assertEqual(t1(0), 0);
    assertEqual(t2(1), 1); assertEqual(t2(0), 0);
    assertEqual(t3(1), 1); assertEqual(t3(0), 0);
    assertEqual(t8(), 1);  assertEqual(t9(), 0);
    assertEqual(t16(1), 7); assertEqual(t16(0), 9);
    assertEqual(t17(1), 0); assertEqual(t17(0), 0);
    assertEqual(t13(1), 0);
    set(2, 1, 14);
    assertEqual(t1(1), 0); assertEqual(t1(0), 1);
    assertEqual(t3(0), 1);
    assertEqual(t8(), 0);  assertEqual(t9(), 1);
    assertEqual(t17(1), 1);
    set(4, 0, 0);
    assertEqual(t13(1), 0); assertEqual(t13(0), 1);
    assertEqual(t19(1), 0); assertEqual(t19(0), 1);
}

void test_one_arm(void)
{
    set(1, 2, 3);
    assertEqual(t5(1), 1); assertEqual(t5(0), 0);
    assertEqual(t6(1), 1); assertEqual(t6(0), 1);
    assertEqual(t7(1), 1); assertEqual(t7(0), 1);
    set(2, 1, 0);
    assertEqual(t6(1), 0); assertEqual(t6(0), 0);
    assertEqual(t7(1), 0); assertEqual(t7(0), 0);
}

void test_loops(void)
{
    set(0, 3, 0); assertEqual(t4(1), 3);
    set(0, 0, 0); assertEqual(t4(0), 5);
    set(1, 4, 0); assertEqual(t15(1), 3);
    set(4, 4, 0); assertEqual(t15(0), 1);
    set(3, 6, 0); assertEqual(t18(1), 3); assertEqual(t18(0), 6);
}

void test_wide(void)
{
    set(1, 2, 0);
    l = 65536;
    assertEqual(t10(1), 0); assertEqual(t10(0), 0);
    assertEqual(t11(1), 1); assertEqual(t11(0), 1);
    assertEqual(t12(1), 1); assertEqual(t12(0), 1);
    set(2, 1, 0);
    l = 0;
    assertEqual(t10(1), 1); assertEqual(t10(0), 0);
    assertEqual(t11(1), 0); assertEqual(t11(0), 0);
    assertEqual(t12(1), 0); assertEqual(t12(0), 0);
    d = 1.0; assertEqual(t20(1), 1); assertEqual(t20(0), 0);
    d = 3.0; assertEqual(t20(1), 0); assertEqual(t20(0), 1);
    q = 1;   assertEqual(t21(1), 1); assertEqual(t21(0), 0); assertEqual(t22(1), 1); assertEqual(t22(0), 0);
    q = 0;   assertEqual(t22(1), 0);
    set(0xe0, 0, 0); assertEqual(t23(1), 0); assertEqual(t23(0), 1);
    set(0x0e, 0, 0); assertEqual(t23(1), 1); assertEqual(t23(0), 0);
}

/* One arm is converted to the type of the other */
static int          i;
static unsigned int u;
static double r1(int c) { return c ? d : a; }
static double r2(int c) { return c ? i : d; }
static double r3(int c) { return c ? d : a < b; }
static double r4(int c) { return c ? a < b : d; }
static double r5(int c) { return c ? u : d; }
static double r6(int c) { return c ? l : 1.5; }
static int    r7(int c) { return (int)((c ? 1.5 : 3) * 2); }
static long   r8(int c) { return c ? l : a < b; }
static long   r9(int c) { return c ? !a : l; }
static long long r10(int c) { return c ? q : i; }
static long long r11(int c) { return c ? a < b : q; }

void test_mixed_types(void)
{
    set(2, 3, 0);
    i = -4; u = 60000; l = 65536; d = 0.5; q = 0x100000001LL;
    assertEqual((int)(r1(1) * 4), 2); assertEqual((int)r1(0), 2);
    assertEqual((int)r2(1), -4);      assertEqual((int)(r2(0) * 4), 2);
    assertEqual((int)(r3(1) * 4), 2); assertEqual((int)r3(0), 1);
    assertEqual((int)r4(1), 1);       assertEqual((int)(r4(0) * 4), 2);
    assertEqual((long)r5(1) == 60000, 1);
    assertEqual((long)r6(1) == 65536, 1);
    assertEqual(r7(1), 3);            assertEqual(r7(0), 6);
    assertEqual(r8(1) == 65536, 1);   assertEqual(r8(0) == 1, 1);
    assertEqual(r9(1) == 0, 1);       assertEqual(r9(0) == 65536, 1);
    assertEqual(r10(1) == q, 1);      assertEqual(r10(0) == -4, 1);
    assertEqual(r11(1) == 1, 1);      assertEqual(r11(0) == q, 1);
}

/* An arm that is built in 16 bits, for a long that is also read by the arms */
static signed char narrow[2] = { 5, -7 };
static int  word[2] = { 300, -300 };
static long neg_arm(long r, int j)  { r = r < 0 ? -r : -narrow[j]; return r; }
static long com_arm(long r, int j)  { r = r < 0 ? -r : ~word[j]; return r; }
static long sum_arm(long r, int j)  { long s = r; s = r > 9 ? s + 1 : word[j] + word[j]; return s + r; }

void test_narrow_arm_of_long(void)
{
    assertEqual(neg_arm(-70000L, 0) == 70000L, 1);
    assertEqual(neg_arm(70000L, 0) == -5L, 1);
    assertEqual(neg_arm(70000L, 1) == 7L, 1);
    assertEqual(com_arm(70000L, 0) == -301L, 1);
    assertEqual(com_arm(0L, 1) == 299L, 1);
    assertEqual(sum_arm(70000L, 0) == 140001L, 1);
    assertEqual(sum_arm(-70000L, 0) == -69400L, 1);
    assertEqual(sum_arm(-1L, 1) == -601L, 1);
}

/* A condition whose address is a constant: the object is read, its address is not the value */
struct rec { int k; unsigned char f; long g[2]; };
static unsigned char  cz[4], cn[4] = { 1, 1, 0x80, 1 };
static unsigned int   wz[4], wn[4] = { 0x100, 0x100, 0x100, 0x100 };
static long           lz[2], ln[2] = { 0x10000L, 0x10000L };
static double         dz[2], dn[2] = { 0.5, 0.5 };
static struct rec     sz = { 1, 0, { 0, 0 } }, sn = { 0, 1, { 0x10000L, 0x10000L } };
static unsigned char *cp;
static struct rec    *sp;

static int e1(void)  { return cz[0] ? 1 : 2; }
static int e2(void)  { return cz[2] ? 1 : 2; }
static int e3(void)  { return *cz ? 1 : 2; }
static int e4(void)  { return wz[1] ? 1 : 2; }
static int e5(void)  { return lz[1] ? 1 : 2; }
static int e6(void)  { return dz[1] ? 1 : 2; }
static int e7(void)  { return sz.f ? 1 : 2; }
static int e8(void)  { return sz.g[1] ? 1 : 2; }
static int e9(void)  { return cp[1] ? 1 : 2; }
static int e10(void) { return *cp ? 1 : 2; }
static int e11(void) { return sp->f ? 1 : 2; }
static int e12(void) { unsigned int v[2] = { 0, 0 }; return v[1] ? 1 : 2; }
static int e13(void) { return wz[1] ?: 7; }
static int e14(void) { return cn[2] ? 1 : 2; }
static int e15(void) { return wn[1] ? 1 : 2; }
static int e16(void) { return ln[1] ? 1 : 2; }
static int e17(void) { return dn[1] ? 1 : 2; }
static int e18(void) { return sn.g[1] ? 1 : 2; }
static int e19(void) { return wn[1] ?: 7; }
static int e20(void) { return cz ? 1 : 2; }

void test_read_of_condition(void)
{
    cp = cz; sp = &sz;
    assertEqual(e1(), 2);   assertEqual(e2(), 2);   assertEqual(e3(), 2);
    assertEqual(e4(), 2);   assertEqual(e5(), 2);   assertEqual(e6(), 2);
    assertEqual(e7(), 2);   assertEqual(e8(), 2);   assertEqual(e9(), 2);
    assertEqual(e10(), 2);  assertEqual(e11(), 2);  assertEqual(e12(), 2);
    assertEqual(e13(), 7);
    cp = cn; sp = &sn;
    assertEqual(e9(), 1);   assertEqual(e10(), 1);  assertEqual(e11(), 1);
    assertEqual(e14(), 1);  assertEqual(e15(), 1);  assertEqual(e16(), 1);
    assertEqual(e17(), 1);  assertEqual(e18(), 1);  assertEqual(e19(), 0x100);
    assertEqual(e20(), 1);  /* an array itself is an address */
}

int main(int argc, char *argv[])
{
    suite_setup("Condition with a comparison in an arm");
    suite_add_test(test_both_arms);
    suite_add_test(test_one_arm);
    suite_add_test(test_loops);
    suite_add_test(test_wide);
    suite_add_test(test_mixed_types);
    suite_add_test(test_narrow_arm_of_long);
    suite_add_test(test_read_of_condition);
    return suite_run();
}
