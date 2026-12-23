/* A countdown's `dec` is placed last, so its test reuses the Z flag
   (--opt-disable=countdown). The entry into a while-form loop reaches the same
   test with other flags, and must still reload the counter. */
#include "test.h"

static unsigned char buf[40];

/* byte counter beside a walking pointer and a running word */
__attribute__((noinline)) unsigned mix4(const unsigned char *k)
{
    unsigned h = 5381;
    int i;
    for (i = 0; i < 4; i++) h = (h << 5) + h + *k++;
    return h;
}
/* indexed: LFTR would build an end pointer, which finds no register here, so
   the lftr-pick render counts down instead */
__attribute__((noinline)) unsigned mixi(const unsigned char *k)
{
    unsigned h = 5381;
    int i;
    for (i = 0; i < 4; i++) h = (h << 5) + h + k[i];
    return h;
}
/* a variable bound: entry goes to the test, which may run no trips */
__attribute__((noinline)) unsigned upto(const unsigned char *k, int n)
{
    unsigned h = 7;
    int i;
    for (i = 0; i < n; i++) h = h * 3 + k[i];
    return h;
}
/* two ways to the test: the step and a `continue` */
__attribute__((noinline)) unsigned skip(const unsigned char *k, unsigned char c)
{
    unsigned s = 0;
    while (c) {
        --c;
        if (k[c] & 1) continue;
        s += k[c];
    }
    return s;
}

static void test_countdown(void)
{
    int i;
    for (i = 0; i < 40; i++) buf[i] = (unsigned char)(i * 11 + 3);
    Assert(mix4(buf) == 0xf393, "four bytes");
    Assert(mixi(buf) == 0xf393, "four bytes, indexed");
    Assert(upto(buf, 0) == 7, "no trips");
    Assert(upto(buf, -3) == 7, "negative bound");
    Assert(upto(buf, 1) == 24, "one trip");
    Assert(upto(buf, 3) == 283, "three trips");
    Assert(skip(buf, 0) == 0, "while, no trips");
    Assert(skip(buf, 6) == 14 + 36 + 58, "while with continue");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("countdown flag reuse");
    suite_add_test(test_countdown);
    return suite_run();
}
