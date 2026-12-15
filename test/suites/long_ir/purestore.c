/* A function that stores through a pointer parameter has an effect, so a call
 * to it with the result unused must stay (ADR 0174 treats stores into the
 * function's own frame as no effect). A parameter that the body advances
 * (`out++`) has a def in the IR, but its value came from the caller: stores
 * through it are the caller's memory. A function that only writes its own
 * local array is still pure and its dropped call must not change anything.
 */
#include "test.h"

#define NI __attribute__((noinline))

/* the advanced parameter, with a local table the result is built from */
NI static void ps_fill(char *out, unsigned long n)
{
    static const unsigned long p[] = { 100UL, 10UL, 1UL };
    unsigned char i;
    for (i = 0; i < 3; i++) {
        char c = '0';
        while (n >= p[i]) { n -= p[i]; c++; }
        *out++ = c;
    }
    *out = 0;
}

NI static void ps_copy(char *out, const char *in)
{
    while ((*out++ = *in++) != 0)
        ;
}

NI static void ps_index(unsigned char *out, unsigned char v)
{
    unsigned char i;
    for (i = 0; i < 4; i++)
        out[i] = (unsigned char)(v + i);
}

/* writes only its own array: no effect but its result */
NI static unsigned char ps_local(unsigned char v)
{
    unsigned char t[4], i, s = 0;
    for (i = 0; i < 4; i++)
        t[i] = (unsigned char)(v + i);
    for (i = 0; i < 4; i++)
        s = (unsigned char)(s + t[i]);
    return s;
}

static void test_advanced_param(void)
{
    char b[8] = "xxxxxxx";
    ps_fill(b, 123UL);
    Assert(b[0] == '1' && b[1] == '2' && b[2] == '3' && b[3] == 0, "digits stored through out++");
    ps_copy(b, "ab");
    Assert(b[0] == 'a' && b[1] == 'b' && b[2] == 0, "copy stored through out++");
}

static void test_indexed_param(void)
{
    unsigned char a[4] = { 0, 0, 0, 0 };
    ps_index(a, 7);
    Assert(a[0] == 7 && a[3] == 10, "indexed store through the parameter");
}

static void test_local_array_pure(void)
{
    ps_local(3);
    Assert(ps_local(3) == 18, "a function that writes only its own array");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("stores through a pointer parameter keep the call");
    suite_add_test(test_advanced_param);
    suite_add_test(test_indexed_param);
    suite_add_test(test_local_array_pure);
    return suite_run();
}
