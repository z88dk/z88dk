/* A byte counter homed in E while a pointer local on the top of the stack is stepped. Storing the
   pointer with `pop de; push hl` destroyed the counter, so runs came out the wrong length. The other
   shapes move the pointer off the top of the stack and into other orders. */
#include "test.h"

typedef unsigned char u8;

#define ESC 0xEE

static void decode(u8 *out, const u8 *src, unsigned int n)
{
    u8 escape = src[0], left = 0, buffer = 0, next;
    const u8 *in = src + 1;
    unsigned int i;

    for (i = 0; i < n; i++) {
        if (!left) {
            next = *in++;
            if (next != escape) { out[i] = next; continue; }
            left = *in++;
            buffer = *in++;
        }
        left--;
        out[i] = buffer;
    }
}

/* the same, with a second pointer and a word total live beside it */
static unsigned int decode_two(u8 *out, const u8 *src, unsigned int n)
{
    u8 escape = src[0], left = 0, buffer = 0, next;
    const u8 *in = src + 1;
    u8 *put = out;
    unsigned int i, total = 0;

    for (i = 0; i < n; i++) {
        if (!left) {
            next = *in++;
            if (next != escape) { *put++ = next; total += next; continue; }
            left = *in++;
            buffer = *in++;
        }
        left--;
        *put++ = buffer;
        total += buffer;
    }
    return total;
}

static const u8 packed[] = { ESC, 1, ESC, 4, 7, 2, 3, ESC, 5, 9, 4 };
static const u8 want[] = { 1, 7, 7, 7, 7, 2, 3, 9, 9, 9, 9, 9, 4 };

static u8 got[sizeof want];

static void check(const char *what)
{
    u8 i;

    for (i = 0; i < sizeof want; i++) {
        Assert(got[i] == want[i], what);
        got[i] = 0;
    }
}

static void test_tosdehome(void)
{
    unsigned int total;

    decode(got, packed, sizeof want);
    check("decode");
    total = decode_two(got, packed, sizeof want);
    check("decode_two");
    Assert(total == 83, "decode_two total");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Pointer stored while a byte is homed in E");
    suite_add_test(test_tosdehome);
    return suite_run();
}
