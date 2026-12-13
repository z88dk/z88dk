#include "test.h"

/* A non-power-of-two struct stride reaches the multiply helper from the
   array subscript path. The low 16 bits of the product do not depend on
   the operand's signedness, so the signed and unsigned subscripts must
   address the same elements.

   The two adjacent field stores are plain C for every compiler that runs
   this suite. They also pin the 80cc dead-park shape: dropping a park must
   keep a cached byte in A, or the second field is written with the first
   field's value. */

struct s127 {
    unsigned char x[127];
};

struct s511 {
    unsigned char x[511];
};

static struct s127 u127[10];
static struct s127 s127v[10];
static struct s511 u511[10];

void test_struct_index_127(void)
{
    unsigned int u;
    int i;

    for (u = 0; u < 10; u++) {
        u127[u].x[0] = (unsigned char)(u + 1);
        u127[u].x[126] = (unsigned char)(u + 11);
    }
    for (u = 0; u < 10; u++) {
        Assert(u127[u].x[0] == u + 1, "unsigned head");
        Assert(u127[u].x[126] == u + 11, "unsigned tail");
    }

    for (i = 0; i < 10; i++) {
        s127v[i].x[0] = (unsigned char)(i + 21);
        s127v[i].x[126] = (unsigned char)(i + 31);
    }
    for (i = 0; i < 10; i++) {
        Assert(s127v[i].x[0] == i + 21, "signed head");
        Assert(s127v[i].x[126] == i + 31, "signed tail");
    }
}

void test_struct_index_511(void)
{
    unsigned int u;

    for (u = 0; u < 10; u++) {
        u511[u].x[0] = (unsigned char)(u + 41);
        u511[u].x[510] = (unsigned char)(u + 51);
    }
    for (u = 0; u < 10; u++) {
        Assert(u511[u].x[0] == u + 41, "511 head");
        Assert(u511[u].x[510] == u + 51, "511 tail");
    }
}

/* x * 127 == (x << 7) - x, x * 255 == (x << 8) - x and
   x * 511 == (x << 9) - x all hold modulo 65536. Walk the unsigned range
   through the sign bit and check the signed path against the same bits. */
void test_const_multiply(void)
{
    static const unsigned int boundary[] = {
        0, 1, 2, 127, 128, 255, 256, 32767, 32768, 65534, 65535
    };
    unsigned int u;
    unsigned int bad = 0;
    unsigned int n;
    int i;

    for (u = 0; u < 65000; u += 251) {
        if (u * 127 != (unsigned int)((u << 7) - u))
            bad++;
        if (u * 255 != (unsigned int)((u << 8) - u))
            bad++;
        if (u * 511 != (unsigned int)((u << 9) - u))
            bad++;
    }
    for (n = 0; n < sizeof(boundary) / sizeof(boundary[0]); n++) {
        u = boundary[n];
        if (u * 127 != (unsigned int)((u << 7) - u))
            bad++;
        if (u * 255 != (unsigned int)((u << 8) - u))
            bad++;
        if (u * 511 != (unsigned int)((u << 9) - u))
            bad++;
    }
    Assert(bad == 0, "unsigned constant multiply");

    bad = 0;
    for (i = -128; i <= 128; i++) {
        u = (unsigned int)i;
        if ((unsigned int)(i * 127) != u * 127)
            bad++;
        if ((unsigned int)(i * 255) != u * 255)
            bad++;
    }
    for (i = -64; i <= 64; i++) {
        u = (unsigned int)i;
        if ((unsigned int)(i * 511) != u * 511)
            bad++;
    }
    Assert(bad == 0, "signed constant multiply");
}

int suite_mulscale(void)
{
    suite_setup("Constant multiply and struct index scaling");
    suite_add_test(test_struct_index_127);
    suite_add_test(test_struct_index_511);
    suite_add_test(test_const_multiply);
    return suite_run();
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    exit(suite_mulscale());
}
