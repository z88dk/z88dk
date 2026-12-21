/* A storage class may follow a qualifier or a type keyword (C 6.7). */
#include "test.h"
#include <stdlib.h>

const static int a = 5;
int const static b = 6;
volatile static int c = 7;
const unsigned static int d = 8;
static const int e = 9;
const extern int f_ext;
const int f_ext = 10;
const typedef int cint;
static cint g = 11;
unsigned long static h = 12;

const static int fn(void)
{
    return 13;
}

const int g_ext = 31;

static int ext_in_block(void)
{
    const extern int g_ext;         /* the qualifier first, then the storage class */
    int const extern g_ext2;

    return g_ext + g_ext2;
}

const int g_ext2 = 11;

static int locals(void)
{
    const static int la = 14;
    int const static lb = 15;
    volatile static int lc = 1;

    lc++;
    return la + lb + lc;
}

/* The return type ends its line: the storage class lookahead must not read on. */
static int
split_line(void)
{
    return 16;
}

void test_storageorder(void)
{
    assertEqual(a, 5);
    assertEqual(b, 6);
    assertEqual(c, 7);
    assertEqual(d, 8);
    assertEqual(e, 9);
    assertEqual(f_ext, 10);
    assertEqual(g, 11);
    assertEqual((int)h, 12);
    assertEqual(fn(), 13);
    assertEqual(split_line(), 16);
    assertEqual(ext_in_block(), 42);
    assertEqual(locals(), 14 + 15 + 2);
    assertEqual(locals(), 14 + 15 + 3);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    suite_setup("storage class order");
    suite_add_test(test_storageorder);
    exit(suite_run());
}
