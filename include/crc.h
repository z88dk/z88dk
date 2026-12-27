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
 */

#ifdef __SDCC

extern uint32_t __LIB__ crc32_update_sdcc(uint32_t crc, const void *buf, size_t n);
extern uint32_t __LIB__ crc32_sdcc(const void *buf, size_t n);

#define crc32_update crc32_update_sdcc
#define crc32        crc32_sdcc

#else

extern uint32_t __LIB__ crc32_update(uint32_t crc, const void *buf, size_t n) __smallc;
extern uint32_t __LIB__ crc32_update_callee(uint32_t crc, const void *buf, size_t n) __smallc __z88dk_callee;
extern uint32_t __LIB__ crc32_update_sdcc(uint32_t crc, const void *buf, size_t n) __z88dk_sdccdecl;

#define crc32_update(c, b, n) crc32_update_callee(c, b, n)

extern uint32_t __LIB__ crc32(const void *buf, size_t n) __smallc;
extern uint32_t __LIB__ crc32_callee(const void *buf, size_t n) __smallc __z88dk_callee;
extern uint32_t __LIB__ crc32_sdcc(const void *buf, size_t n) __z88dk_sdccdecl;

#define crc32(b, n) crc32_callee(b, n)

#endif

#endif
