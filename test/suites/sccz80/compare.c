#include "test.h"
#include <stdio.h>
#include <stdlib.h>

#define ENABLE_LLTESTS 1


void test_uint_boundaries() 
{
    unsigned int  a = 20000;

    Assert( a < 30000, "a < 30000");
    Assert( (a < 20000) == 0, "a < 20000");
    Assert( (a < 10000) == 0, "a < 10000");
}

void test_int_boundaries() 
{
    int  a = 20000;

    Assert( a < 30000, "a < 30000");
    Assert( (a < 20000) == 0, "a < 20000");
    Assert( (a < 10000) == 0, "a < 10000");
    Assert( (a < -10000) == 0, "a < -10000");

    a = -10000;
    Assert( a < 30000, "a < 30000");
    Assert( a < 20000, "a < 20000");
    Assert( a < 10000, "a < 10000");
    Assert( a < -5000, "a < -500");
    Assert( (a < -10000) == 0, "a < -10000");  

}


void test_uint_compare() 
{
    unsigned int  a = 10;
    unsigned int  b = 0xc012;

    Assert( a < b, "a < b");
    if ( a < b ) {} else { Assert(0, "a < b"); }
    Assert( a <= b, "a <= b");
    if ( a <= b ) {} else { Assert(0, "a <= b"); }
    Assert( a != b, "a != b");
    if ( a != b ) {} else { Assert(0, "a != b"); }
    Assert( a == a, "a == a");
    if ( a == a ) {} else { Assert(0, "a == b"); }
    Assert( (a > b) == 0, "a > b");
    if ( a > b ) { Assert(0, "a > b"); }
    Assert( (a >= b) == 0, "a >= b");
    if ( a >= b ) { Assert(0, "a >= b"); }

    Assert( ( a > b) == 0, "a > b");
    if ( a > b ) { Assert(0, "a > b"); }
    Assert( (a >= b) == 0, "a >= b");
    if ( a >= b ) { Assert(0, "a <= b"); }

    Assert( b >  a, "b > a");
    if ( b > a ) {} else { Assert(0, "b > a"); }
    Assert( b >= a, "b >= a");
    if ( b >= a ) {} else { Assert(0, "b >= a"); }
}


void test_long_compare() 
{
    long  a = -10;
    long  b = 20;

    Assert( a < b, "a < b");
    if ( a < b ) {} else { Assert(0, "a < b"); }
    Assert( a <= b, "a <= b");
    if ( a <= b ) {} else { Assert(0, "a <= b"); }
    Assert( a != b, "a != b");
    if ( a != b ) {} else { Assert(0, "a != b"); }
    Assert( a == a, "a == a");
    if ( a == a ) {} else { Assert(0, "a == b"); }
    Assert( b >  a, "b > a");

    Assert( (a > b) == 0, "a > b");
    if ( a > b )  { Assert(0, "a > b"); }
    Assert( (a >= b) == 0, "a >= b");
    if ( a >= b ) { Assert(0, "a <= b"); }



    Assert( (a > b) == 0, "a > b");
    if ( a > b ) { Assert(0, "a < b"); }
    Assert( (a >= b) == 0, "a >= b");
    if ( a >= b ) { Assert(0, "a <= b"); }


    if ( b > a ) {} else { Assert(0, "b > a"); }
    Assert( b >= a, "b >= a");
    if ( b >= a ) {} else { Assert(0, "b >= a"); }
}

void test_long_compare_issue2311() 
{
    signed long  a;
    signed long  b;
  
    signed short i;


    i=0x1000; a = (signed long) i;
    i=0x9000; b = (signed long) i;

    signed long *_a = &a;
    signed long *_b = &b;


    Assert( (unsigned long)*_a < (unsigned long)*_b, "a < b");
    if ( (unsigned long)*_a < (unsigned long)*_b ) {} else { Assert(0, "a < b"); }
    Assert( (unsigned long)*_a <= (unsigned long)*_b, "a <= b");
    if ( (unsigned long)*_a <= (unsigned long)*_b ) {} else { Assert(0, "a <= b"); }
    Assert( (unsigned long)*_a != (unsigned long)*_b, "a != b");
    if ( (unsigned long)*_a != (unsigned long)*_b ) {} else { Assert(0, "a != b"); }
    Assert( (unsigned long)*_a == (unsigned long)*_a, "a == a");
    if ((unsigned long)*_a == (unsigned long)*_a ) {} else { Assert(0, "a == b"); }

    Assert( ((unsigned long)*_a > (unsigned long)*_a) == 0, "a > b");
    if ( (unsigned long)*_a > (unsigned long)*_b ) { Assert(0, "a > b"); }
    Assert( ((unsigned long)*_a >= (unsigned long)*_b) == 0, "b >= a");
    if ( (unsigned long)*_a >= (unsigned long)*_b ) { Assert(0, "b >= a"); }


    Assert( (unsigned long)*_b > (unsigned long)*_a, "b > a");
    if ( (unsigned long)*_b > (unsigned long)*_a ) {} else { Assert(0, "b > a"); }
    Assert( (unsigned long)*_b >= (unsigned long)*_a, "b >= a");
    if ( (unsigned long)*_b >= (unsigned long)*_a ) {} else { Assert(0, "b >= a"); }
}

void ulong_compare(unsigned long a, unsigned long b)
{
    Assert( a < b, "a < b");
    if ( a < b ) {} else { Assert(0, "a < b"); }
    Assert( a <= b, "a <= b");
    if ( a <= b ) {} else { Assert(0, "a <= b"); }
    Assert( a != b, "a != b");
    if ( a != b ) {} else { Assert(0, "a != b"); }
    Assert( a == a, "a == a");
    if ( a == a ) {} else { Assert(0, "a == b"); }
    Assert( b >  a, "b > a");

    Assert( (a > b) == 0, "a > b");
    if ( a > b ) { Assert(0, "a > b"); }
    Assert( (a >= b) == 0, "a >= b");
    if ( a >= b )  { Assert(0, "a <= b"); }


    if ( b > a ) {} else { Assert(0, "b > a"); }
    Assert( b >= a, "b >= a");
    if ( b >= a ) {} else { Assert(0, "b >= a"); }
}

void test_ulong_compare_0x1000_0xffff9000() 
{
    unsigned long  a = 0x1000;
    unsigned long  b = 0xffff9000;

    ulong_compare(a,b);
}

void test_ulong_compare_0x1000_0xf0009000() 
{
    unsigned long  a = 0x1000;
    unsigned long  b = 0xf0009000;

    ulong_compare(a,b);
}

void test_ulong_compare_0x1000_0xff009000() 
{
    unsigned long  a = 0x1000;
    unsigned long  b = 0xff009000;

    ulong_compare(a,b);
}

void test_ulong_compare_0x1000_0xf8009000() 
{
    unsigned long  a = 0x1000;
    unsigned long  b = 0xf8009000;

    ulong_compare(a,b);
}

void test_ulong_compare_0x1000_0xf0f09000() 
{
    unsigned long  a = 0x1000;
    unsigned long  b = 0xf0f09000;

    ulong_compare(a,b);
}

void test_ulong_compare_0x10_0x20() 
{
    unsigned long  a = 0x10;
    unsigned long  b = 0x20;

    ulong_compare(a,b);
}

/* a is stacked, b is primary — hits zwiden_stack_to_long on 8080/8085/gbz80 */
long add_si_long(int a, long b)
{
    return a + b;
}

long add_ui_long(unsigned int a, long b)
{
    return a + b;
}

void test_sint_long_promote()
{
    Assert( add_si_long(2, 3L) == 5L, "2 + 3L");
    Assert( add_si_long(-2, 3L) == 1L, "-2 + 3L");
    Assert( add_si_long(-2, -3L) == -5L, "-2 + -3L");
    Assert( add_si_long(32767, 1L) == 32768L, "32767 + 1L");
    Assert( add_si_long(-32768, -1L) == -32769L, "-32768 + -1L");
    Assert( add_si_long(-1, 0x10000L) == 65535L, "-1 + 0x10000L");
}

void test_uint_long_promote()
{
    Assert( add_ui_long(2, 3L) == 5L, "2u + 3L");
    Assert( add_ui_long(32768U, 1L) == 32769L, "32768u + 1L");
    Assert( add_ui_long(65535U, 1L) == 65536L, "65535u + 1L");
    Assert( add_ui_long(65535U, -1L) == 65534L, "65535u + -1L");
}
 
 

#ifdef ENABLE_LLTESTS
void test_llong_compare() 
{
    long long a = -10;
    long long b = 20;

    Assert( a < b, "a < b");
    if ( a < b ) {} else { Assert(0, "a < b"); }
    Assert( a <= b, "a <= b");
    if ( a <= b ) {} else { Assert(0, "a <= b"); }
    Assert( a != b, "a != b");
    if ( a != b ) {} else { Assert(0, "a != b"); }
    Assert( a == a, "a == a");
    if ( a == a ) {} else { Assert(0, "a == b"); }
    Assert( b >  a, "b > a");
    Assert( (a > b) == 0, "a > b");
    if ( a > b ) { Assert(0, "a < b"); }
    Assert( (a >= b) == 0, "a <= b");
    if ( a >= b ) { Assert(0, "a <= b"); }


    if ( b > a ) {} else { Assert(0, "b > a"); }
    Assert( b >= a, "b >= a");
    if ( b >= a ) {} else { Assert(0, "b >= a"); }
}

void test_ullong_compare() 
{
    unsigned long long a = 10;
    unsigned long long b = 20;

    Assert( a < b, "a < b");
    if ( a < b ) {} else { Assert(0, "a < b"); }
    Assert( a <= b, "a <= b");
    if ( a <= b ) {} else { Assert(0, "a <= b"); }
    Assert( a != b, "a != b");
    if ( a != b ) {} else { Assert(0, "a != b"); }
    Assert( a == a, "a == a");
    if ( a == a ) {} else { Assert(0, "a == b"); }
    Assert( (a > b) == 0, "a > b");
    if ( a > b ) { Assert(0, "a > b"); }
    Assert( (a >= b) == 0, "a >= b");
    if ( a >= b )  { Assert(0, "a <= b"); }


    Assert( b >  a, "b > a");
    if ( b > a ) {} else { Assert(0, "b > a"); }
    Assert( b >= a, "b >= a");
    if ( b >= a ) {} else { Assert(0, "b >= a"); }
}
#endif


void test_long_compare_i32_boundary()
{
    volatile long a = -2147483647L - 1;
    volatile long b = 2147483647L;
    volatile long n1 = -1L;
    volatile long m1 = -2147483647L;

    Assert(a < b, "INT_MIN < INT_MAX");
    Assert(a <= b, "INT_MIN <= INT_MAX");
    Assert((a > b) == 0, "INT_MIN > INT_MAX");
    Assert((a >= b) == 0, "INT_MIN >= INT_MAX");
    Assert((a == b) == 0, "INT_MIN == INT_MAX");
    Assert(a != b, "INT_MIN != INT_MAX");

    Assert((b < a) == 0, "INT_MAX < INT_MIN");
    Assert((b <= a) == 0, "INT_MAX <= INT_MIN");
    Assert(b > a, "INT_MAX > INT_MIN");
    Assert(b >= a, "INT_MAX >= INT_MIN");
    Assert((b == a) == 0, "INT_MAX == INT_MIN");
    Assert(b != a, "INT_MAX != INT_MIN");

    Assert(a < n1, "INT_MIN < -1");
    Assert(a <= n1, "INT_MIN <= -1");
    Assert((a > n1) == 0, "INT_MIN > -1");
    Assert((a >= n1) == 0, "INT_MIN >= -1");
    Assert(a < m1, "INT_MIN < INT_MIN+1");
    Assert(m1 > a, "INT_MIN+1 > INT_MIN");
    Assert(a == a, "INT_MIN == INT_MIN");
    Assert(a >= a, "INT_MIN >= INT_MIN");
    Assert(a <= a, "INT_MIN <= INT_MIN");
}

void test_long_compare_partial_bytes()
{
    volatile long a, b, base;

    /* MSB differs, same positive sign */
    a = 0x01000000L; b = 0x02000000L;
    Assert(a < b, "01 00 00 00 < 02 00 00 00");
    Assert(a <= b, "01 00 00 00 <= 02 00 00 00");
    Assert((a > b) == 0, "01 00 00 00 > 02 00 00 00");
    Assert((a >= b) == 0, "01 00 00 00 >= 02 00 00 00");
    Assert(b > a, "02 00 00 00 > 01 00 00 00");
    Assert((b < a) == 0, "02 00 00 00 < 01 00 00 00");
    Assert(a != b, "01 00 00 00 != 02 00 00 00");

    /* MSB differs, same negative sign */
    a = -0x01000000L; b = -0x02000000L;
    Assert(a > b, "ff 00 00 00 > fe 00 00 00");
    Assert(a >= b, "ff 00 00 00 >= fe 00 00 00");
    Assert((a < b) == 0, "ff 00 00 00 < fe 00 00 00");
    Assert((a <= b) == 0, "ff 00 00 00 <= fe 00 00 00");
    Assert(b < a, "fe 00 00 00 < ff 00 00 00");

    /* MSB differs, unlike signs */
    a = -1L; b = 0x01000000L;
    Assert(a < b, "-1 < 01 00 00 00");
    Assert((a > b) == 0, "-1 > 01 00 00 00");
    Assert(b > a, "01 00 00 00 > -1");
    Assert((b < a) == 0, "01 00 00 00 < -1");

    /* second byte differs, lower bytes opposite extremes */
    a = 0x00010000L; b = 0x0000ffffL;
    Assert(a > b, "00 01 00 00 > 00 00 ff ff");
    Assert(a >= b, "00 01 00 00 >= 00 00 ff ff");
    Assert((a < b) == 0, "00 01 00 00 < 00 00 ff ff");
    Assert((a <= b) == 0, "00 01 00 00 <= 00 00 ff ff");
    Assert(b < a, "00 00 ff ff < 00 01 00 00");

    /* third byte differs, fourth byte opposite extremes */
    a = 0x12340100L; b = 0x123400ffL;
    Assert(a > b, "12 34 01 00 > 12 34 00 ff");
    Assert((a < b) == 0, "12 34 01 00 < 12 34 00 ff");
    Assert(b <= a, "12 34 00 ff <= 12 34 01 00");
    Assert((b > a) == 0, "12 34 00 ff > 12 34 01 00");

    /* fourth byte differs, negative prefix bytes above equal */
    base = -0x01000000L;
    a = base + 1L; b = base;
    Assert(a > b, "ff 00 00 01 > ff 00 00 00");
    Assert((a < b) == 0, "ff 00 00 01 < ff 00 00 00");
    Assert(b < a, "ff 00 00 00 < ff 00 00 01");

    /* equal non-zero values */
    a = 0x12345678L; b = a;
    Assert(a == b, "12 34 56 78 == 12 34 56 78");
    Assert((a != b) == 0, "12 34 56 78 != 12 34 56 78");
    Assert(a <= b, "12 34 56 78 <= 12 34 56 78");
    Assert(a >= b, "12 34 56 78 >= 12 34 56 78");
    Assert((a < b) == 0, "12 34 56 78 < 12 34 56 78");
    Assert((a > b) == 0, "12 34 56 78 > 12 34 56 78");
}

int suite_compare()
{
    suite_setup("Compare Tests");
    suite_add_test(test_uint_compare);
    suite_add_test(test_uint_boundaries);
    suite_add_test(test_int_boundaries);
    suite_add_test(test_long_compare);
    suite_add_test(test_long_compare_i32_boundary);
    suite_add_test(test_long_compare_partial_bytes);
    suite_add_test(test_long_compare_issue2311);
    suite_add_test(test_ulong_compare_0x1000_0xffff9000);
    suite_add_test(test_ulong_compare_0x1000_0xf0009000);
    suite_add_test(test_ulong_compare_0x1000_0xff009000);
    suite_add_test(test_ulong_compare_0x1000_0xf8009000);
    suite_add_test(test_ulong_compare_0x1000_0xf0f09000);
    suite_add_test(test_ulong_compare_0x10_0x20);
    suite_add_test(test_sint_long_promote);
    suite_add_test(test_uint_long_promote);
#ifdef ENABLE_LLTESTS
    suite_add_test(test_llong_compare);
    suite_add_test(test_ullong_compare);
#endif
    return suite_run();
}


int main(int argc, char *argv[])
{
    int  res = 0;

    res += suite_compare();

    exit(res);
}
