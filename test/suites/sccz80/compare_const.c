#include "test.h"
#include <stdio.h>
#include <stdlib.h>

void test_compare1_char()
{
    char a = 0;
    char b = 1;

    if ( a == 1 ) { Assert(0, "a == 1"); }
    if ( b == 1 ) { } else { Assert(0, "b == 1"); } 
    Assert( b == 1, "(b == 1)");
    Assert( (a == 1) == 0, "(a == 1) == 0");
 
    if ( a != 1 ) { } else { Assert(0, "b != 1"); }
    if ( b != 1 ) { Assert(0, "b != 1"); } 

    if ( a < 1 ) {} else { Assert(0, "a < 1"); }
    if ( b < 1 ) { Assert(0, "b < 1"); } 
    if ( a <= 1 ) {} else { Assert(0, "a <= 1"); }
    if ( b <= 1 ) {} else { Assert(0, "b <= 1"); } 

    if ( a > 1 ) { Assert(0, "a > 1"); }
    if ( b > 1 ) { Assert(0, "b > 1"); } 
    if ( a >= 1 ) { Assert(0, "a >= 1"); }
    if ( b >= 1 ) {} else{ Assert(0, "b >= 1"); } 
}

void test_compare1_uchar()
{
    unsigned char a = 0;
    unsigned char b = 1;

    if ( a == 1 ) { Assert(0, "a == 1"); }
    if ( b == 1 ) { } else { Assert(0, "b == 1"); } 
    Assert( b == 1, "(b == 1)");
    Assert( (a == 1) == 0, "(a == 1) == 0");
 
    if ( a != 1 ) { } else { Assert(0, "b != 1"); }
    if ( b != 1 ) { Assert(0, "b != 1"); } 

    if ( a < 1 ) {} else { Assert(0, "a < 1"); }
    if ( b < 1 ) { Assert(0, "b < 1"); } 
    if ( a <= 1 ) {} else { Assert(0, "a <= 1"); }
    if ( b <= 1 ) {} else { Assert(0, "b <= 1"); } 

    if ( a > 1 ) { Assert(0, "a > 1"); }
    if ( b > 1 ) { Assert(0, "b > 1"); } 
    if ( a >= 1 ) { Assert(0, "a >= 1"); }
    if ( b >= 1 ) {} else{ Assert(0, "b >= 1"); } 
}

void test_compare1_int()
{
    int a = 0;
    int b = 1;

    if ( a == 1 ) { Assert(0, "a == 1"); }
    if ( b == 1 ) { } else { Assert(0, "b == 1"); } 
    Assert( b == 1, "(b == 1)");
    Assert( (a == 1) == 0, "(a == 1) == 0");
 
    if ( a != 1 ) { } else { Assert(0, "b != 1"); }
    if ( b != 1 ) { Assert(0, "b != 1"); } 

    if ( a < 1 ) {} else { Assert(0, "a < 1"); }
    if ( b < 1 ) { Assert(0, "b < 1"); } 
    if ( a <= 1 ) {} else { Assert(0, "a <= 1"); }
    if ( b <= 1 ) {} else { Assert(0, "b <= 1"); } 

    if ( a > 1 ) { Assert(0, "a > 1"); }
    if ( b > 1 ) { Assert(0, "b > 1"); } 
    if ( a >= 1 ) { Assert(0, "a >= 1"); }
    if ( b >= 1 ) {} else{ Assert(0, "b >= 1"); } 
}

void test_compare1_uint()
{
    unsigned int a = 0;
    unsigned int b = 1;

    if ( a == 1 ) { Assert(0, "a == 1"); }
    if ( b == 1 ) { } else { Assert(0, "b == 1"); } 
    Assert( b == 1, "(b == 1)");
    Assert( (a == 1) == 0, "(a == 1) == 0");
 
    if ( a != 1 ) { } else { Assert(0, "b != 1"); }
    if ( b != 1 ) { Assert(0, "b != 1"); } 

    if ( a < 1 ) {} else { Assert(0, "a < 1"); }
    if ( b < 1 ) { Assert(0, "b < 1"); } 
    if ( a <= 1 ) {} else { Assert(0, "a <= 1"); }
    if ( b <= 1 ) {} else { Assert(0, "b <= 1"); } 

    if ( a > 1 ) { Assert(0, "a > 1"); }
    if ( b > 1 ) { Assert(0, "b > 1"); } 
    if ( a >= 1 ) { Assert(0, "a >= 1"); }
    if ( b >= 1 ) {} else{ Assert(0, "b >= 1"); } 
}

void test_compare1_long()
{
    long a = 0;
    long b = 1;
    long c = -1000;

    if ( a == 1 ) { Assert(0, "a == 1"); }
    if ( b == 1 ) { } else { Assert(0, "b == 1"); } 
    Assert( b == 1, "(b == 1)");
    Assert( (a == 1) == 0, "(a == 1) == 0");
 
    if ( a != 1 ) { } else { Assert(0, "b != 1"); }
    if ( b != 1 ) { Assert(0, "b != 1"); } 

    if ( a < 1 ) {} else { Assert(0, "a < 1"); }
    if ( b < 1 ) { Assert(0, "b < 1"); } 
    if ( a <= 1 ) {} else { Assert(0, "a <= 1"); }
    if ( b <= 1 ) {} else { Assert(0, "b <= 1"); } 

    if ( a > 1 ) { Assert(0, "a > 1"); }
    if ( b > 1 ) { Assert(0, "b > 1"); } 
    if ( a >= 1 ) { Assert(0, "a >= 1"); }
    if ( b >= 1 ) {} else{ Assert(0, "b >= 1"); } 

    if (c < -1000 ) { Assert(0,"c < -1000"); }
    if (c < -500 )  {} else { Assert(0,"c < -500"); }
    if (c < 1000 )  {} else { Assert(0,"c < 1000"); }

    /* 0 < -1 must stay a signed compare. The 8080 helper is l_long_lt. */
    if (a < -1L ) { Assert(0, "0 < -1"); }
}

void test_compare1_ulong()
{
    unsigned long a = 0;
    unsigned long b = 1;

    if ( a == 1 ) { Assert(0, "a == 1"); }
    if ( b == 1 ) { } else { Assert(0, "b == 1"); } 
    Assert( b == 1, "(b == 1)");
    Assert( (a == 1) == 0, "(a == 1) == 0");
 
    if ( a != 1 ) { } else { Assert(0, "b != 1"); }
    if ( b != 1 ) { Assert(0, "b != 1"); } 

    if ( a < 1 ) {} else { Assert(0, "a < 1"); }
    if ( b < 1 ) { Assert(0, "b < 1"); } 
    if ( a <= 1 ) {} else { Assert(0, "a <= 1"); }
    if ( b <= 1 ) {} else { Assert(0, "b <= 1"); } 

    if ( a > 1 ) { Assert(0, "a > 1"); }
    if ( b > 1 ) { Assert(0, "b > 1"); } 
    if ( a >= 1 ) { Assert(0, "a >= 1"); }
    if ( b >= 1 ) {} else{ Assert(0, "b >= 1"); } 

    /* High bit set: a signed < would be false. Unsigned < is true for 0. */
    if ( a < 0xffffffffUL ) {} else { Assert(0, "0 < ffffffff"); }
    if ( a < 0x80000000UL ) {} else { Assert(0, "0 < 80000000"); }
    if ( a < 0x7fffffffUL ) {} else { Assert(0, "0 < 7fffffff"); }
    if ( a < 0xd349e2fdUL ) {} else { Assert(0, "0 < d349e2fd"); }
    if ( a <= 0xd349e2fdUL ) {} else { Assert(0, "0 <= d349e2fd"); }
    if ( a > 0xd349e2fdUL ) { Assert(0, "0 > d349e2fd"); }
    if ( a >= 0xd349e2fdUL ) { Assert(0, "0 >= d349e2fd"); }
    if ( a == 0xd349e2fdUL ) { Assert(0, "0 == d349e2fd"); }
    if ( a != 0xd349e2fdUL ) {} else { Assert(0, "0 != d349e2fd"); }

    /* Runtime value with the high bit, constant without it. */
    {
        volatile unsigned long run = 0xf2d6253bUL;
        if ( run < 0x7121f2d0UL ) { Assert(0, "f2d6253b < 7121f2d0"); }
        if ( run > 0x7121f2d0UL ) {} else { Assert(0, "f2d6253b > 7121f2d0"); }
    }
    /* High-bit left side against a positive constant. */
    {
        volatile unsigned long hibit = 0x80000000UL;
        if ( hibit < 0x7fffffffUL ) { Assert(0, "80000000 < 7fffffff"); }
        if ( a < hibit ) {} else { Assert(0, "0 < runtime 80000000"); }
    }
}

void test_compare1_long_i32_boundary()
{
    volatile long m = -2147483647L - 1;
    volatile long p = 2147483647L;
    volatile unsigned long hibit = 0x80000000UL;

    Assert(m < 1000L, "INT_MIN < 1000");
    Assert(m < 2147483647L, "INT_MIN < INT_MAX");
    Assert(m <= 1000L, "INT_MIN <= 1000");
    Assert(m <= (-2147483647L - 1), "INT_MIN <= INT_MIN");
    Assert((m > 1000L) == 0, "INT_MIN > 1000");
    Assert((m >= 1000L) == 0, "INT_MIN >= 1000");
    Assert((m >= -1L) == 0, "INT_MIN >= -1");
    Assert(m < -1L, "INT_MIN < -1");
    Assert(m <= -1L, "INT_MIN <= -1");
    Assert((m > -1L) == 0, "INT_MIN > -1");
    Assert(m == (-2147483647L - 1), "INT_MIN == INT_MIN");
    Assert(m != 1000L, "INT_MIN != 1000");

    Assert((p < (-2147483647L - 1)) == 0, "INT_MAX < INT_MIN");
    Assert(p > (-2147483647L - 1), "INT_MAX > INT_MIN");
    Assert(p >= (-2147483647L - 1), "INT_MAX >= INT_MIN");
    Assert((p <= (-2147483647L - 1)) == 0, "INT_MAX <= INT_MIN");
    Assert((p == (-2147483647L - 1)) == 0, "INT_MAX == INT_MIN");
    Assert(p != (-2147483647L - 1), "INT_MAX != INT_MIN");

    Assert((1000L < m) == 0, "1000 < INT_MIN");
    Assert((1000L <= m) == 0, "1000 <= INT_MIN");
    Assert(1000L > m, "1000 > INT_MIN");
    Assert(1000L >= m, "1000 >= INT_MIN");
    Assert((-2147483647L - 1) < p, "INT_MIN < INT_MAX const");
    Assert((2147483647L < m) == 0, "INT_MAX < INT_MIN const");
    Assert(m < -2147483647L, "INT_MIN < INT_MIN+1");

    Assert((hibit < 0x7fffffffUL) == 0, "0x80000000UL < 0x7fffffffUL");
    Assert(hibit > 0x7fffffffUL, "0x80000000UL > 0x7fffffffUL");
    Assert(0x7fffffffUL < hibit, "0x7fffffffUL < 0x80000000UL");
    Assert((hibit == 0x7fffffffUL) == 0, "hibit == imax");
    Assert(hibit != 0x7fffffffUL, "hibit != imax");
}

int suite_compare1()
{
    suite_setup("Compare1 Tests");
    suite_add_test(test_compare1_char);
    suite_add_test(test_compare1_uchar);
    suite_add_test(test_compare1_int);
    suite_add_test(test_compare1_uint);
    suite_add_test(test_compare1_long);
    suite_add_test(test_compare1_long_i32_boundary);
    suite_add_test(test_compare1_ulong);

    return suite_run();
}


int main(int argc, char *argv[])
{
    int  res = 0;

    res += suite_compare1();

    exit(res);
}
