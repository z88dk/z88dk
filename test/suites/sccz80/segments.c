#include "test.h"
#include <string.h>

/* Constants go to the section of the #pragma constseg above them, and the data of a function is not put in the
   way of its code when both go to one section. */

#define IN(p, sec) ((unsigned int)(p) - (unsigned int)sec##_head < (unsigned int)sec##_size)
extern unsigned char _SEG_C1_head[], _SEG_C1_size[];
extern unsigned char _SEG_C2_head[], _SEG_C2_size[];
extern unsigned char _SEG_ONE_head[], _SEG_ONE_size[];

const char *in_default(void) { return "shared"; }

#pragma constseg SEG_C1

const char *in_c1(void)     { return "shared"; }
const char *in_c1_tail(void) { return "tail of one" + 5; }
int   digit_c1(char c)      { return "0123456789"[c - '0']; }
static const char *const table_c1[] = { "alpha", "beta" + 1, "shared" };
double    half_c1(double x)    { return x * 0.5; }
long long big_c1(long long x)  { return x + 0x123456789LL; }

#pragma constseg SEG_C2

const char *in_c2(void)     { return "shared"; }
const char *name_c2(void)   { return __func__; }
static const char *const table_c2[] = { "gamma", "delta" + 1 };
double    half_c2(double x)    { return x * 0.5; }
long long big_c2(long long x)  { return x + 0x123456789LL; }

#pragma constseg SEG_C1

const char *again_c1(void)  { return "back again"; }

/* Code, constants and data in one section */
#pragma codeseg  SEG_ONE
#pragma constseg SEG_ONE
#pragma dataseg  SEG_ONE

int lookup(int i)
{
    static const unsigned char table[] = { 0xC9, 0x11, 0x22, 0x33 };
    return table[i];
}

int count(void)
{
    static int n = 0xC9;
    int i, sum = 0;

    for (i = 0; i < 3; i++) {
        static unsigned char step[3] = { 1, 2, 0xC9 };
        sum += step[i];
    }
    return n++ + sum;
}

int local_image(int x)
{
    int  v[4] = { 0xC9, 2, 3, 4 };
    char s[] = "text";
    struct { char c; const char *p; } r = { 'q', "literal" };

    v[1] += x;
    return v[0] + v[1] + v[2] + v[3] + s[3] + r.c + r.p[0];
}

int local_values(int x)
{
    int v[3] = { 5, x, 0xC9 };
    return v[0] + v[1] + v[2];
}

const char *name_one(void) { return __func__; }
const char *in_one(void)   { return "shared"; }

#pragma codeseg  code_compiler
#pragma constseg rodata_compiler
#pragma dataseg  data_compiler

void test_strings(void)
{
    assertEqual(strcmp(in_default(), "shared"), 0);
    assertEqual(strcmp(in_c1(), "shared"), 0);
    assertEqual(strcmp(in_c2(), "shared"), 0);
    assertEqual(strcmp(in_one(), "shared"), 0);
    assertEqual(strcmp(again_c1(), "back again"), 0);
    assertEqual(strcmp(in_c1_tail(), "of one"), 0);
    assertEqual(digit_c1('7'), '7');
    assertEqual(strcmp(name_c2(), "name_c2"), 0);

    assertEqual(IN(in_default(), _SEG_C1), 0);
    assertEqual(IN(in_default(), _SEG_C2), 0);
    assertEqual(IN(in_default(), _SEG_ONE), 0);
    assertEqual(IN(in_c1(), _SEG_C1), 1);
    assertEqual(IN(in_c1_tail(), _SEG_C1), 1);
    assertEqual(IN(again_c1(), _SEG_C1), 1);
    assertEqual(IN(in_c2(), _SEG_C2), 1);
    assertEqual(IN(name_c2(), _SEG_C2), 1);
    assertEqual(IN(in_one(), _SEG_ONE), 1);
}

void test_tables(void)
{
    assertEqual(strcmp(table_c1[0], "alpha"), 0);
    assertEqual(strcmp(table_c1[1], "eta"), 0);
    assertEqual(strcmp(table_c1[2], "shared"), 0);
    assertEqual(strcmp(table_c2[0], "gamma"), 0);
    assertEqual(strcmp(table_c2[1], "elta"), 0);
    assertEqual(IN(table_c1, _SEG_C1), 1);
    assertEqual(IN(table_c1[0], _SEG_C1), 1);
    assertEqual(IN(table_c1[1], _SEG_C1), 1);
    assertEqual(IN(table_c2, _SEG_C2), 1);
    assertEqual(IN(table_c2[1], _SEG_C2), 1);
}

void test_numbers(void)
{
    assertEqual((int)half_c1(8.0), 4);
    assertEqual((int)half_c2(6.0), 3);
    assertEqual(big_c1(1) == 0x12345678aLL, 1);
    assertEqual(big_c2(2) == 0x12345678bLL, 1);
}

void test_one_section(void)
{
    assertEqual(lookup(0), 0xC9);
    assertEqual(lookup(3), 0x33);
    assertEqual(count(), 0xC9 + 3 + 0xC9);
    assertEqual(count(), 0xCA + 3 + 0xC9);
    assertEqual(local_image(1), 0xC9 + 3 + 3 + 4 + 't' + 'q' + 'l');
    assertEqual(local_values(9), 5 + 9 + 0xC9);
    assertEqual(strcmp(name_one(), "name_one"), 0);
    assertEqual(IN(name_one(), _SEG_ONE), 1);
}

int main(int argc, char *argv[])
{
    suite_setup("Section pragmas");
    suite_add_test(test_strings);
    suite_add_test(test_tables);
    suite_add_test(test_numbers);
    suite_add_test(test_one_section);
    return suite_run();
}
