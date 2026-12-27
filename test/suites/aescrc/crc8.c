#include <crc.h>
#include <stddef.h>
#include <stdint.h>
#include "test.h"

static const char msg[] = "123456789";

#ifndef __SDCC
extern uint8_t __LIB__ _crc8_update(uint8_t crc, const void *buf, size_t n) __z88dk_sdccdecl;
extern uint8_t __LIB__ _crc8(const void *buf, size_t n) __z88dk_sdccdecl;
#endif

static void crc8_known(void)
{
    uint8_t (*upd)(uint8_t, const void *, size_t) = &crc8_update;
    uint8_t (*one)(const void *, size_t) = &crc8;
    uint8_t c;

    Assert(crc8(msg, 9) == 0xFB, "crc8(\"123456789\")");
    Assert(crc8_update(0xFF, msg, 9) == 0xFB, "crc8_update from 0xFF");
    Assert(crc8((const void *)0, 0) == 0xFF, "crc8 n=0");
    Assert(crc8_update(0xFF, (const void *)0, 0) == 0xFF,
           "update n=0 keeps 0xFF");
    Assert(crc8_update(0x5A, (const void *)0, 0) == 0x5A,
           "update n=0 keeps the incoming crc");
    Assert(crc8("1", 1) == 0x64, "crc8 one byte");
    c = crc8_update(0xFF, msg, 4);
    c = crc8_update(c, msg + 4, 5);
    Assert(c == 0xFB, "split update 4+5");
    Assert(upd(0xFF, msg, 9) == 0xFB,
           "function pointer update");
    Assert(one(msg, 9) == 0xFB, "function pointer crc8");
    Assert(upd(0x5A, (const void *)0, 0) == 0x5A, "function pointer n=0");
#ifdef __SDCC
    Assert(crc8_update(0xFF, msg, 9) == 0xFB, "sdccdecl update");
    Assert(crc8(msg, 9) == 0xFB, "sdccdecl crc8");
    Assert(crc8((const void *)0, 0) == 0xFF, "sdccdecl n=0");
#else
    Assert(_crc8_update(0xFF, msg, 9) == 0xFB, "sdccdecl update");
    Assert(_crc8(msg, 9) == 0xFB, "sdccdecl crc8");
    Assert(_crc8((const void *)0, 0) == 0xFF, "sdccdecl n=0");
#endif
}

int test_crc8(void)
{
    suite_setup("CRC-8");
    suite_add_test(crc8_known);
    return suite_run();
}
