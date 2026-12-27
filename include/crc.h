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
 * A call written crc32_update(...) is the smallc callee. The
 * undecorated symbol is the smallc caller-cleanup entry, so a function
 * pointer can use it. crc32_update_sdcc is the sdccdecl entry.
 * crc16_ccitt and crc8 use the same three entries.
 *
 * crc16_ccitt is CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF, xorout 0).
 * "123456789" -> 0x29B1. crc8 is poly 0x07, init 0xFF, xorout 0.
 * "123456789" -> 0xFB.
 */

#ifdef __SDCC

extern uint32_t __LIB__ crc32_update_sdcc(uint32_t crc, const void *buf, size_t n);
extern uint32_t __LIB__ crc32_sdcc(const void *buf, size_t n);

#define crc32_update crc32_update_sdcc
#define crc32        crc32_sdcc

extern uint16_t __LIB__ crc16_ccitt_update_sdcc(uint16_t crc, const void *buf, size_t n);
extern uint16_t __LIB__ crc16_ccitt_sdcc(const void *buf, size_t n);

#define crc16_ccitt_update crc16_ccitt_update_sdcc
#define crc16_ccitt        crc16_ccitt_sdcc

extern uint8_t __LIB__ crc8_update_sdcc(uint8_t crc, const void *buf, size_t n);
extern uint8_t __LIB__ crc8_sdcc(const void *buf, size_t n);

#define crc8_update crc8_update_sdcc
#define crc8        crc8_sdcc

#else

extern uint32_t __LIB__ crc32_update(uint32_t crc, const void *buf, size_t n) __smallc;
extern uint32_t __LIB__ crc32_update_callee(uint32_t crc, const void *buf, size_t n) __smallc __z88dk_callee;
extern uint32_t __LIB__ crc32_update_sdcc(uint32_t crc, const void *buf, size_t n) __z88dk_sdccdecl;

#define crc32_update(c, b, n) crc32_update_callee(c, b, n)

extern uint32_t __LIB__ crc32(const void *buf, size_t n) __smallc;
extern uint32_t __LIB__ crc32_callee(const void *buf, size_t n) __smallc __z88dk_callee;
extern uint32_t __LIB__ crc32_sdcc(const void *buf, size_t n) __z88dk_sdccdecl;

#define crc32(b, n) crc32_callee(b, n)

extern uint16_t __LIB__ crc16_ccitt_update(uint16_t crc, const void *buf, size_t n) __smallc;
extern uint16_t __LIB__ crc16_ccitt_update_callee(uint16_t crc, const void *buf, size_t n) __smallc __z88dk_callee;
extern uint16_t __LIB__ crc16_ccitt_update_sdcc(uint16_t crc, const void *buf, size_t n) __z88dk_sdccdecl;

#define crc16_ccitt_update(c, b, n) crc16_ccitt_update_callee(c, b, n)

extern uint16_t __LIB__ crc16_ccitt(const void *buf, size_t n) __smallc;
extern uint16_t __LIB__ crc16_ccitt_callee(const void *buf, size_t n) __smallc __z88dk_callee;
extern uint16_t __LIB__ crc16_ccitt_sdcc(const void *buf, size_t n) __z88dk_sdccdecl;

#define crc16_ccitt(b, n) crc16_ccitt_callee(b, n)

extern uint8_t __LIB__ crc8_update(uint8_t crc, const void *buf, size_t n) __smallc;
extern uint8_t __LIB__ crc8_update_callee(uint8_t crc, const void *buf, size_t n) __smallc __z88dk_callee;
extern uint8_t __LIB__ crc8_update_sdcc(uint8_t crc, const void *buf, size_t n) __z88dk_sdccdecl;

#define crc8_update(c, b, n) crc8_update_callee(c, b, n)

extern uint8_t __LIB__ crc8(const void *buf, size_t n) __smallc;
extern uint8_t __LIB__ crc8_callee(const void *buf, size_t n) __smallc __z88dk_callee;
extern uint8_t __LIB__ crc8_sdcc(const void *buf, size_t n) __z88dk_sdccdecl;

#define crc8(b, n) crc8_callee(b, n)

#endif

#endif
