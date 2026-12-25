/* `i++` / `i--` whose old value is used, on a word that is the top of the stack: stepped as
   pop hl; inc hl; push hl; dec hl (poststep-tos), which leaves DE alone. Checked with other values
   live in registers across the step, and with a copy of the counter taken before it.
   tosstep_asm.ok checks the form on the 8080. */
#include "test.h"

static unsigned char buf[80];
static unsigned int words[40];

/* the md5 buffer fill: counter, source pointer and length all live, wrapped at a limit */
__attribute__((noinline)) unsigned int fill(unsigned char *in, unsigned int len, unsigned char *out, int at)
{
    unsigned int wraps = 0;
    while (len--) {
        out[at++] = *in++;
        if (at == 0x40) { wraps += out[0] + out[63]; at = 0; }
    }
    return wraps * 100u + at;
}

__attribute__((noinline)) unsigned int down(unsigned int *t, int n, unsigned int k)
{
    unsigned int s = 0;
    int i = n;
    while (i > 0) { s += t[i--] ^ k; s = (s << 1) | (s >> 15); }
    return s;
}

/* a copy of the counter is live over the step: it must keep the old value, the counter the new */
__attribute__((noinline)) unsigned int copy_live(unsigned int *t, int n)
{
    int i = 0, j;
    unsigned int s = 0;
    while (i < n) {
        j = i;
        t[i++] = s;
        s += j * 3 + i;
        if (j + 1 != i) return 0xdead;
    }
    return s;
}

/* a long is live over the step */
__attribute__((noinline)) unsigned long mix(unsigned char *p, int n)
{
    unsigned long h = 5381;
    int i = 0;
    while (i < n) h = h * 33 + p[i++];
    return h + i;
}

__attribute__((noinline)) int many(int a, int b, int c, int d)
{
    int i = a, r = 0;
    do {
        r += (i++ & b) + c;
        r ^= d;
        if (r & 1) r += i--, i++;
    } while (i < a + 9);
    return r + i;
}

static unsigned char in[150];

static void test_step(void)
{
    volatile unsigned int i;
    unsigned int e;
    unsigned long h = 5381;
    for (i = 0; i < 150; i++) in[i] = (unsigned char)(i * 7 + 3);
    Assert(fill(in, 150, buf, 5) == 40227u, "fill");
    for (i = 0; i < 27; i++) if (buf[i] != in[i + 123]) break;
    Assert(i == 27, "fill bytes");
    for (i = 0; i < 40; i++) words[i] = i * 1001u;
    Assert(down(words, 39, 0x55aa) == 23706u, "down");
    Assert(copy_live(words, 40) == 3160u, "copy live");
    e = 0;
    for (i = 0; i < 40; i++) { if (words[i] != e) break; e += i * 3 + i + 1; }
    Assert(i == 40, "copy live words");
    for (i = 0; i < 60; i++) h = h * 33 + in[i];
    Assert(mix(in, 60) == h + 60, "long live");
    Assert(many(3, 6, 11, 0x21) == 160, "many");
}

int main(void)
{
    suite_setup("Post-step of the top stack word");
    suite_add_test(test_step);
    return suite_run();
}
