/* The type specifiers may come in any order (C 6.7.2). */
#include "test.h"
#include <stdlib.h>

int unsigned iu = 21;
long unsigned int lui = 22;
int long il = 23;
char signed sc = -5;
short unsigned su = 25;
long long unsigned llu = 26;
int short ish = 27;
long int long ill = 28;
unsigned char uc = 29;
unsigned long ul = 30;

#define SAME(x, T) _Generic((x), T: 1, default: 0)

void test_specorder(void)
{
    assertEqual(SAME(iu, unsigned int), 1);
    assertEqual(SAME(lui, unsigned long), 1);
    assertEqual(SAME(il, long), 1);
    assertEqual(SAME(sc, signed char), 1);
    assertEqual(SAME(su, unsigned short), 1);
    assertEqual(SAME(llu, unsigned long long), 1);
    assertEqual(SAME(ish, short), 1);
    assertEqual(SAME(ill, long long), 1);
    assertEqual((int)sizeof(lui), 4);
    assertEqual((int)sizeof(il), 4);
    assertEqual((int)sizeof(llu), 8);
    assertEqual((int)sizeof(ill), 8);
    assertEqual(sc < 0, 1);
    assertEqual((unsigned int)(iu - 22) > 0, 1);
    assertEqual((int)iu + (int)lui + (int)il + (int)su + (int)llu + (int)ish + (int)ill, 21 + 22 + 23 + 25 + 26 + 27 + 28);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("type specifier order");
    suite_add_test(test_specorder);
    exit(suite_run());
}
