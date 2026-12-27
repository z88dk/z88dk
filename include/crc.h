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
 * The C name is the same for every compiler. A written call is the
 * callee. The plain symbol stays caller-cleanup, so a function
 * pointer can use it. The pointer type carries __smallc. Without
 * that, SDCC pushes right to left. Classic SDCC uses the same
 * __smallc entries as sccz80 and 80cc. _name is that entry. ___name is the same
 * entry for the classic clang bridge.
 * The chaining core is asm_<name>_update. A one-shot has no
 * asm_<name> label. Its caller entry is asm_<name>_smallc and its
 * callee entry is asm_<name>_callee. An update uses
 * asm_<name>_update_smallc and asm_<name>_update_callee.
 * Each one-shot entry builds a frame for asm_<name>_update.
 * crc32_update, _crc32_update and ___crc32_update are
 * asm_crc32_update_smallc. The callee names are
 * asm_crc32_update_callee. The other names follow that.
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

extern uint32_t crc32_update(uint32_t crc, const void *buf, size_t n) __smallc;
extern uint32_t crc32_update_callee(uint32_t crc, const void *buf, size_t n) __smallc __z88dk_callee;
extern uint32_t crc32(const void *buf, size_t n) __smallc;
extern uint32_t crc32_callee(const void *buf, size_t n) __smallc __z88dk_callee;

extern uint16_t crc16_ccitt_update(uint16_t crc, const void *buf, size_t n) __smallc;
extern uint16_t crc16_ccitt_update_callee(uint16_t crc, const void *buf, size_t n) __smallc __z88dk_callee;
extern uint16_t crc16_ccitt(const void *buf, size_t n) __smallc;
extern uint16_t crc16_ccitt_callee(const void *buf, size_t n) __smallc __z88dk_callee;

extern uint8_t crc8_update(uint8_t crc, const void *buf, size_t n) __smallc;
extern uint8_t crc8_update_callee(uint8_t crc, const void *buf, size_t n) __smallc __z88dk_callee;
extern uint8_t crc8(const void *buf, size_t n) __smallc;
extern uint8_t crc8_callee(const void *buf, size_t n) __smallc __z88dk_callee;

#ifndef __STDC_ABI_ONLY
#define crc32_update(crc, buf, n) crc32_update_callee(crc, buf, n)
#define crc32(buf, n) crc32_callee(buf, n)
#define crc16_ccitt_update(crc, buf, n) crc16_ccitt_update_callee(crc, buf, n)
#define crc16_ccitt(buf, n) crc16_ccitt_callee(buf, n)
#define crc8_update(crc, buf, n) crc8_update_callee(crc, buf, n)
#define crc8(buf, n) crc8_callee(buf, n)
#endif

#else

extern uint32_t __LIB__ crc32_update(uint32_t crc, const void *buf, size_t n) __smallc;
extern uint32_t __LIB__ crc32_update_callee(uint32_t crc, const void *buf, size_t n) __smallc __z88dk_callee;
extern uint32_t __LIB__ crc32(const void *buf, size_t n) __smallc;
extern uint32_t __LIB__ crc32_callee(const void *buf, size_t n) __smallc __z88dk_callee;

extern uint16_t __LIB__ crc16_ccitt_update(uint16_t crc, const void *buf, size_t n) __smallc;
extern uint16_t __LIB__ crc16_ccitt_update_callee(uint16_t crc, const void *buf, size_t n) __smallc __z88dk_callee;
extern uint16_t __LIB__ crc16_ccitt(const void *buf, size_t n) __smallc;
extern uint16_t __LIB__ crc16_ccitt_callee(const void *buf, size_t n) __smallc __z88dk_callee;

extern uint8_t __LIB__ crc8_update(uint8_t crc, const void *buf, size_t n) __smallc;
extern uint8_t __LIB__ crc8_update_callee(uint8_t crc, const void *buf, size_t n) __smallc __z88dk_callee;
extern uint8_t __LIB__ crc8(const void *buf, size_t n) __smallc;
extern uint8_t __LIB__ crc8_callee(const void *buf, size_t n) __smallc __z88dk_callee;

#ifndef __STDC_ABI_ONLY
#define crc32_update(crc, buf, n) crc32_update_callee(crc, buf, n)
#define crc32(buf, n) crc32_callee(buf, n)
#define crc16_ccitt_update(crc, buf, n) crc16_ccitt_update_callee(crc, buf, n)
#define crc16_ccitt(buf, n) crc16_ccitt_callee(buf, n)
#define crc8_update(crc, buf, n) crc8_update_callee(crc, buf, n)
#define crc8(buf, n) crc8_callee(buf, n)
#endif

#endif

#endif
