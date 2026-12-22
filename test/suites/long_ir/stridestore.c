/* A constant byte stored through a computed pointer, `dst[k] = 0` with k stepping by a stride
   read from memory. The address is made by the ADD just before the store, and the folded-
   immediate store loads only the address, so it rides HL into the store with no slot and no
   register home. Treated as a register-homed temporary it took BC from the stride, which was
   then reloaded from the stack on every trip. stridestore_asm.ok checks the stride is in BC. */
#include "test.h"

typedef unsigned char u8;
typedef unsigned int u16;

static u8 buf[80];
static u8 src[2];

static void kernel(u8 *dst, const u8 *s, u16 n)
{
    u16 stride, k;

    stride = (u16)(s[0] & 7) + 1;
    k = 0;
    while (k < n) {
        dst[k] = 0;
        k += stride;
    }
}

static void test_stridestore(void)
{
    u16 i, st, n;
    int bad;

    for (st = 1; st <= 8; st++) {
        for (n = 0; n <= 70; n += 7) {
            for (i = 0; i < 80; i++) buf[i] = 0xFF;
            src[0] = (u8)(st - 1);
            kernel(buf, src, n);
            bad = 0;
            for (i = 0; i < 80; i++) {
                u8 want = (i < n && (i % st) == 0) ? 0 : 0xFF;
                if (buf[i] != want) bad = 1;
            }
            Assert(!bad, "stride store");
        }
    }
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Constant stored through a computed pointer");
    suite_add_test(test_stridestore);
    return suite_run();
}
