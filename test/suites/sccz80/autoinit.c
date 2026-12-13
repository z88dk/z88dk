#include "test.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void test_string_array(void)
{
     char    string[] = "HelloThere";

     assertEqual(0, strcmp(string,"HelloThere"));
     assertEqual(11, sizeof(string));
}

/* As in C, an array initialised from a string holds the first len characters and no terminating NUL when the text is
   as long as the array or longer. The compiler warns about the longer one. */
void test_string_array_overflow(void)
{
     char    string[5] = "HelloThere";

     assertEqual(0, memcmp(string, "Hello", 5));
     assertEqual('o', string[4]);
     assertEqual(5, sizeof(string));
}

void test_string_array_exact_fit(void)
{
     char    string[5] = "Hello";
     char    three[3] = "abc";

     assertEqual(0, memcmp(string, "Hello", 5));
     assertEqual('o', string[4]);
     assertEqual(5, sizeof(string));
     assertEqual('a', three[0]);
     assertEqual('b', three[1]);
     assertEqual('c', three[2]);
}

static char global_exact[3] = "abc";
static char global_over[4] = "abcdefgh";

void test_string_array_global(void)
{
     assertEqual(3, sizeof(global_exact));
     assertEqual('a', global_exact[0]);
     assertEqual('b', global_exact[1]);
     assertEqual('c', global_exact[2]);
     assertEqual(0, memcmp(global_over, "abcd", 4));
}


void test_string_array_underflow(void)
{
     char    string[20] = "HelloThere";

     assertEqual(0, strcmp(string,"HelloThere"));
     assertEqual(20, sizeof(string));
}

void test_int_array(void)
{
    int numbers[] = { 1, 2, 3, 4};

    assertEqual(8, sizeof(numbers));
    assertEqual(1, numbers[0]);
}

void test_double_array(void)
{
    double_t numbers[] = { 1.0, 2.0, 3.0, 4.0};

    assertEqual(24, sizeof(numbers));
    assertEqual(1.0, numbers[0]);
}


struct ts {
    long  l;
    int   i;
    char *s;
};

void test_struct(void)
{
    struct ts val = { 0xdeadbeef, 23, "Hello"};

    assertEqual(8, sizeof(val));
    assertEqual(0xdeadbeef, val.l);
    assertEqual(23, val.i);
    assertEqual(0, strcmp(val.s,"Hello"));
}

void test_struct_array(void)
{
    struct ts val[] = {
        { 0xdeadbeef, 23, "Hello"},
        { 0x5ca1ab1e, 12, "Goodbye" }
    };

    assertEqual(16, sizeof(val));
    assertEqual(0xdeadbeef, val[0].l);
    assertEqual(23, val[0].i);
    assertEqual(0, strcmp(val[0].s,"Hello"));

    assertEqual(0x5ca1ab1e, val[1].l);
    assertEqual(12, val[1].i);
    assertEqual(0, strcmp(val[1].s,"Goodbye"));
}


int suite_autoinit()
{
    suite_setup("Auto aggregate variables");

    suite_add_test(test_string_array);
    suite_add_test(test_string_array_overflow);
    suite_add_test(test_string_array_exact_fit);
    suite_add_test(test_string_array_global);
    suite_add_test(test_string_array_underflow);
    suite_add_test(test_int_array);
    suite_add_test(test_double_array);
    suite_add_test(test_struct);
    suite_add_test(test_struct_array);

    return suite_run();
}


int main(int argc, char *argv[])
{
    int  res = 0;

    res += suite_autoinit();

    exit(res);
}
