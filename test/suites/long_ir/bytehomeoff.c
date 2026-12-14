/* A byte held in a D/E byte home across a byte dereference with a
 * displacement outside the inc/dec range: the address offset is added via
 * `ld de,768; add hl,de`, which clobbers DE. op_de_clean must report the
 * load as DE-clobbering so the home is flushed first.
 *
 * This is the shape that failed in stdcbench's compression validation on the
 * 8085: the first byte's D home was overwritten by the offset 768, and the
 * compare used 0x03 instead of buf[i].
 */
#include "test.h"

static unsigned char buf[1536];
static volatile unsigned char ga, gb;

#define NI __attribute__((noinline))

NI static void scan(void)
{
    unsigned int i;
    for (i = 0; i < 768; i++) {
        if (buf[i] != buf[i + 768]) {
            ga = buf[i];
            gb = buf[i + 768];
            break;
        }
    }
}

static void check_scan(void)
{
    unsigned int i;

    for (i = 0; i < 1536; i++)
        buf[i] = 0x11;
    ga = 0;
    gb = 0;
    scan();
    assertEqual((unsigned int)ga, 0U);
    assertEqual((unsigned int)gb, 0U);

    buf[3] = 0x22;
    buf[771] = 0x33;
    scan();
    assertEqual((unsigned int)ga, 0x22U);
    assertEqual((unsigned int)gb, 0x33U);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Byte home across offset deref");
    suite_add_test(check_scan);
    return suite_run();
}
