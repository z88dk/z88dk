#include <crc.h>
#include <stddef.h>
#include <stdint.h>
#include "test.h"

static const char msg[] = "123456789";

static void crc16_known(void)
{
    uint16_t (*upd)(uint16_t, const void *, size_t) = crc16_ccitt_update;
    uint16_t (*one)(const void *, size_t) = crc16_ccitt;
    uint16_t c;

    Assert(crc16_ccitt(msg, 9) == 0x29B1, "crc16(\"123456789\")");
    Assert(crc16_ccitt_update(0xFFFF, msg, 9) == 0x29B1,
           "crc16_update from 0xFFFF");
    Assert(crc16_ccitt((const void *)0, 0) == 0xFFFF, "crc16 n=0");
    Assert(crc16_ccitt_update(0xFFFF, (const void *)0, 0) == 0xFFFF,
           "update n=0 keeps 0xFFFF");
    Assert(crc16_ccitt_update(0x1234, (const void *)0, 0) == 0x1234,
           "update n=0 keeps the incoming crc");
    Assert(crc16_ccitt("1", 1) == 0xC782, "crc16 one byte");
    c = crc16_ccitt_update(0xFFFF, msg, 4);
    c = crc16_ccitt_update(c, msg + 4, 5);
    Assert(c == 0x29B1, "split update 4+5");
    Assert(upd(0xFFFF, msg, 9) == 0x29B1,
           "function pointer caller-cleanup update");
    Assert(one(msg, 9) == 0x29B1,
           "function pointer caller-cleanup crc16");
    Assert(upd(0x1234, (const void *)0, 0) == 0x1234,
           "function pointer n=0");
    Assert(crc16_ccitt_update_sdcc(0xFFFF, msg, 9) == 0x29B1,
           "sdccdecl update");
    Assert(crc16_ccitt_sdcc(msg, 9) == 0x29B1, "sdccdecl crc16");
    Assert(crc16_ccitt_sdcc((const void *)0, 0) == 0xFFFF, "sdccdecl n=0");
}

int test_crc16(void)
{
    suite_setup("CRC-16");
    suite_add_test(crc16_known);
    return suite_run();
}
