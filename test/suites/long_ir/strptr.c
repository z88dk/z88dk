/* A string literal as an address constant in a static initialiser: `"abc" + 1`, `"abc" - 0`, `&"abc"[2]`, with casts and
 * parentheses round it. Each is the address of that character within the literal.
 */
#include "test.h"

static const char *a = "abc" + 1;
static const char *b = &"abc"[2];
static const char *c = ((const char *)"nested");
static const char *d = (const char *)("par");
static const char *e = (const char *)u8"xyz" + 2;
static const char *f = &"hello"[0];
static const char *g = "abc" - 0;
static const char *h = ("abc" + 1);
static const unsigned char *i = (const unsigned char *)&"qrs"[1];
static const char *t[] = { "one" + 1, &"two"[1], ((char *)"three") };
static struct S { const char *p; int n; } st = { "four" + 2, 5 };
static char arr[] = ("arr");
static const char *last = &"end"[3];

static void test_offsets(void)
{
    assertEqual(a[0], 'b');
    assertEqual(a[1], 'c');
    assertEqual(b[0], 'c');
    assertEqual(b[1], 0);
    assertEqual(c[0], 'n');
    assertEqual(d[0], 'p');
    assertEqual(e[0], 'z');
    assertEqual(f[0], 'h');
    assertEqual(g[0], 'a');
    assertEqual(h[0], 'b');
    assertEqual(i[0], 'r');
    assertEqual(i[1], 's');
    assertEqual(last[0], 0);
}

static void test_aggregates(void)
{
    assertEqual(t[0][0], 'n');
    assertEqual(t[1][0], 'w');
    assertEqual(t[2][0], 't');
    assertEqual(st.p[0], 'u');
    assertEqual(st.p[1], 'r');
    assertEqual(st.n, 5);
    assertEqual(sizeof(arr), 4);
    assertEqual(arr[0], 'a');
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("string literal addresses");
    suite_add_test(test_offsets);
    suite_add_test(test_aggregates);
    return suite_run();
}
