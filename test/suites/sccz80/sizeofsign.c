#include "test.h"

/* C90 sizeof has type size_t (unsigned int). A signed result makes
   (sizeof(int) - 3) negative. An unsigned result does not. */

struct SzPair {
    int a;
    int b;
};

void test_sizeof_unsigned(void)
{
    Assert(((sizeof(int) - 3) < 0) == 0, "(sizeof(int)-3) < 0");
    Assert(((sizeof(struct SzPair) - 5) < 0) == 0, "(sizeof(struct)-5) < 0");
    Assert(sizeof(int) == 2, "sizeof(int) == 2");
    Assert(sizeof(struct SzPair) == 4, "sizeof(struct) == 4");
    Assert((sizeof(int) > -1) == 0, "sizeof(int) > -1");
}

int suite_sizeofsign(void)
{
    suite_setup("sizeof unsigned");
    suite_add_test(test_sizeof_unsigned);
    return suite_run();
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    exit(suite_sizeofsign());
}
