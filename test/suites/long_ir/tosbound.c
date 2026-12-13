/* A pointer loop `while (p < end)` whose end lives at the top of the stack is
 * tested with `pop hl; push hl` and a register subtract (tos-bound-cmp), not an
 * address walk. The loops below hold a data pointer in BC and a byte in a
 * register, so the bound is spilled to the stack. Each is checked against the
 * same computation through volatile locals.
 */
#include "test.h"

#define NI __attribute__((noinline))

static signed char gbuf[200];

NI static signed char mix(signed char *data, unsigned int len)
{
    signed char acc = -1;
    signed char *end = data + len;
    while (data < end) {
        signed char b = *data++;
        if (b < 0) acc = (signed char)(acc - b);
        else       acc = (signed char)(acc + b);
        acc = (signed char)((acc << 1) ^ b);
    }
    return acc;
}

NI static signed char mix_ref(signed char *data, unsigned int len)
{
    volatile signed char acc = -1;
    volatile signed char *volatile p = data;
    signed char *volatile end = data + len;
    while (p < end) {
        signed char b = *p;
        p = p + 1;
        if (b < 0) acc = (signed char)(acc - b);
        else       acc = (signed char)(acc + b);
        acc = (signed char)((acc << 1) ^ b);
    }
    return acc;
}

NI static unsigned char sum8(unsigned char *data, unsigned int len)
{
    unsigned char s = 0x5a;
    unsigned char *end = data + len;
    while (data < end) {
        s ^= *data++;
        s = (s & 0x80) ? (unsigned char)((s << 1) ^ 7) : (unsigned char)(s << 1);
    }
    return s;
}

NI static unsigned char sum8_ref(unsigned char *data, unsigned int len)
{
    volatile unsigned char s = 0x5a;
    volatile unsigned int i;
    for (i = 0; i < len; i++) {
        s = s ^ data[i];
        s = (s & 0x80) ? (unsigned char)((s << 1) ^ 7) : (unsigned char)(s << 1);
    }
    return s;
}

static void test_mix(void)
{
    unsigned i;
    for (i = 0; i < sizeof gbuf; i++) gbuf[i] = (signed char)(i * 37 + 11);
    for (i = 0; i <= 40; i++) Assert(mix(gbuf, i) == mix_ref(gbuf, i), "mix");
    Assert(mix(gbuf, sizeof gbuf) == mix_ref(gbuf, sizeof gbuf), "mix full");
}

static void test_sum8(void)
{
    unsigned i;
    for (i = 0; i <= 40; i++) Assert(sum8((unsigned char *)gbuf, i) == sum8_ref((unsigned char *)gbuf, i), "sum8");
    Assert(sum8((unsigned char *)gbuf, sizeof gbuf) == sum8_ref((unsigned char *)gbuf, sizeof gbuf), "sum8 full");
}

/* A call in the loop writes HL, so the bound cannot stay there: the pin has to give
   way and the loop still stop in the right place. */
NI static unsigned char bump(unsigned char c) { return (unsigned char)(c * 3u + 1u); }

NI static unsigned char with_call(unsigned char *data, unsigned int len)
{
    unsigned char s = 7;
    unsigned char *end = data + len;
    while (data < end)
        s = (unsigned char)(s ^ bump(*data++));
    return s;
}

NI static unsigned char with_call_ref(unsigned char *data, unsigned int len)
{
    volatile unsigned char s = 7;
    volatile unsigned int i;
    for (i = 0; i < len; i++)
        s = (unsigned char)(s ^ bump(data[i]));
    return s;
}

/* The bound is also read inside the loop, so HL is written there. */
NI static unsigned int reread(unsigned char *data, unsigned int len)
{
    unsigned int n = 0;
    unsigned char *end = data + len;
    while (data < end) {
        n = n + (unsigned int)(end - data) + *data;
        data++;
    }
    return n;
}

NI static unsigned int reread_ref(unsigned char *data, unsigned int len)
{
    volatile unsigned int n = 0;
    volatile unsigned int i;
    for (i = 0; i < len; i++)
        n = n + (len - i) + data[i];
    return n;
}

static void test_call(void)
{
    unsigned i;
    for (i = 0; i <= 30; i++) {
        Assert(with_call((unsigned char *)gbuf, i) == with_call_ref((unsigned char *)gbuf, i), "with_call");
        Assert(reread((unsigned char *)gbuf, i) == reread_ref((unsigned char *)gbuf, i), "reread");
    }
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("stack-top loop bound");
    suite_add_test(test_mix);
    suite_add_test(test_sum8);
    suite_add_test(test_call);
    return suite_run();
}
