/* A word DE home (the loop's length) across a byte `*dst++ = *from++` where `from` is not in a
   register: the stepped pointer is written back to its slot with store_hl, whose contract is
   DE = value, so DE was overwritten. z80-bench zx0 on the SM83 decoded wrong output. The
   result is checked against a copy done with indexes. */
#include "test.h"

typedef unsigned char u8;
typedef unsigned int u16;

static u8 a[96], b[96];

static u8 *copy(u8 *dst, u16 offset, u16 length)
{
    const u8 *from = dst - offset;

    while (length--)
        *dst++ = *from++;
    return dst;
}

static void reference(u8 *base, u16 start, u16 offset, u16 length)
{
    u16 i;

    for (i = 0; i < length; i++)
        base[start + i] = base[start + i - offset];
}

static void test_deldstep(void)
{
    u16 i, k;
    u8 *end;
    int same = 1;

    for (i = 0; i < 96; i++) a[i] = b[i] = (u8)(i * 29u + 7u);
    end = copy(a + 8, 3, 40);
    reference(b, 8, 3, 40);
    for (i = 0; i < 96; i++) if (a[i] != b[i]) same = 0;
    Assert(same, "overlapping copy, offset 3");
    Assert(end == a + 48, "returned pointer");

    for (k = 1; k < 6; k++) {
        for (i = 0; i < 96; i++) a[i] = b[i] = (u8)(i * 13u + k);
        copy(a + 20, k, (u16)(7 * k));
        reference(b, 20, k, (u16)(7 * k));
        same = 1;
        for (i = 0; i < 96; i++) if (a[i] != b[i]) same = 0;
        Assert(same, "offsets 1 to 5");
    }
    Assert(copy(a + 10, 2, 0) == a + 10, "length 0");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("DE home across a spilled *p++ load");
    suite_add_test(test_deldstep);
    return suite_run();
}
