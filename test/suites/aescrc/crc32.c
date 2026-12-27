#include <crc.h>
#include <stddef.h>
#include <stdint.h>
#include "test.h"

static const char msg[] = "123456789";

static void crc32_known(void)
{
    uint32_t (*upd)(uint32_t, const void *, size_t) = crc32_update;
    uint32_t (*one)(const void *, size_t) = crc32;
    uint32_t c;

    Assert(crc32(msg, 9) == 0xCBF43926UL, "crc32(\"123456789\")");
    Assert(crc32_update(0xFFFFFFFFUL, msg, 9) == 0x340BC6D9UL,
           "crc32_update from 0xFFFFFFFF");
    Assert(crc32((const void *)0, 0) == 0UL, "crc32 n=0");
    Assert(crc32_update(0xFFFFFFFFUL, (const void *)0, 0) == 0xFFFFFFFFUL,
           "update n=0 keeps 0xFFFFFFFF");
    Assert(crc32_update(0x12345678UL, (const void *)0, 0) == 0x12345678UL,
           "update n=0 keeps the incoming crc");
    Assert(crc32("1", 1) == 0x83DCEFB7UL, "crc32 one byte");
    Assert(crc32_update(0xFFFFFFFFUL, "1", 1) == 0x7C231048UL,
           "update one byte");
    c = crc32_update(0xFFFFFFFFUL, msg, 4);
    c = crc32_update(c, msg + 4, 5);
    Assert(c == 0x340BC6D9UL, "split update 4+5");
    Assert(upd(0xFFFFFFFFUL, msg, 9) == 0x340BC6D9UL,
           "function pointer caller-cleanup update");
    Assert(one(msg, 9) == 0xCBF43926UL,
           "function pointer caller-cleanup crc32");
    Assert(upd(0xFFFFFFFFUL, (const void *)0, 0) == 0xFFFFFFFFUL,
           "function pointer n=0");
    Assert(crc32_update_sdcc(0xFFFFFFFFUL, msg, 9) == 0x340BC6D9UL,
           "sdccdecl update");
    Assert(crc32_sdcc(msg, 9) == 0xCBF43926UL, "sdccdecl crc32");
    Assert(crc32_sdcc((const void *)0, 0) == 0UL, "sdccdecl crc32 n=0");
}

int test_crc32(void)
{
    suite_setup("CRC-32");
    suite_add_test(crc32_known);
    return suite_run();
}
