#ifndef _CRC_H
#define _CRC_H

#include <stddef.h>
#include <stdint.h>
#include <sys/compiler.h>

/*
 * Bit-serial CRC. crc32_update does not apply the PKZIP init or the
 * final XOR, so blocks chain. crc32() is the PKZIP/Ethernet function
 * (init and xorout 0xFFFFFFFF). "123456789" -> 0xCBF43926.
 *
 * The C name is the same for every compiler. sccz80 and 80cc declare
 * it __smallc: the symbol is the name itself, and the caller pops the
 * arguments. SDCC declares it __z88dk_sdccdecl: the symbol is the name
 * with one leading underscore. The register core is asm_<name>, or
 * asm_<name>_update for the chaining form. asm_<name>_smallc,
 * asm_<name>_sdcc and asm_<name>_callee are the convention shims.
 * crc32_update is defc'd to asm_crc32_update_smallc. _crc32_update is
 * defc'd to asm_crc32_update_sdcc. The other names follow that.
 *
 * crc16_ccitt is CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF, xorout 0).
 * "123456789" -> 0x29B1. crc8 is poly 0x07, init 0xFF, xorout 0.
 * "123456789" -> 0xFB.
 *
 * Call crc32 for one buffer. The result is the PKZIP value.
 * Call crc32_update to chain buffers. Pass the previous result.
 * crc32_update does not apply the init or the final XOR.
 * crc32_update(0xFFFFFFFF, "123456789", 9) returns 0x340BC6D9.
 * crc32 of an empty buffer returns 0.
 * An empty update returns the crc argument with no change.
 * The buffer is read only. n is the number of bytes.
 * crc16_ccitt and crc8 follow the same call order.
 * A console session on "123456789" prints these lines.
 * The second crc32 line is two updates and the final XOR.
 * crc32 cbf43926
 * crc32 cbf43926
 * crc16 29b1
 * crc8 fb
 */

#ifdef __SDCC

extern uint32_t __LIB__ crc32_update(uint32_t crc, const void *buf, size_t n) __z88dk_sdccdecl;
extern uint32_t __LIB__ crc32(const void *buf, size_t n) __z88dk_sdccdecl;

extern uint16_t __LIB__ crc16_ccitt_update(uint16_t crc, const void *buf, size_t n) __z88dk_sdccdecl;
extern uint16_t __LIB__ crc16_ccitt(const void *buf, size_t n) __z88dk_sdccdecl;

extern uint8_t __LIB__ crc8_update(uint8_t crc, const void *buf, size_t n) __z88dk_sdccdecl;
extern uint8_t __LIB__ crc8(const void *buf, size_t n) __z88dk_sdccdecl;

#else

extern uint32_t __LIB__ crc32_update(uint32_t crc, const void *buf, size_t n) __smallc;
extern uint32_t __LIB__ crc32(const void *buf, size_t n) __smallc;

extern uint16_t __LIB__ crc16_ccitt_update(uint16_t crc, const void *buf, size_t n) __smallc;
extern uint16_t __LIB__ crc16_ccitt(const void *buf, size_t n) __smallc;

extern uint8_t __LIB__ crc8_update(uint8_t crc, const void *buf, size_t n) __smallc;
extern uint8_t __LIB__ crc8(const void *buf, size_t n) __smallc;

#endif

#endif
