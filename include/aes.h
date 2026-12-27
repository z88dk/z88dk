#ifndef _AES_H
#define _AES_H

#include <stdint.h>
#include <sys/compiler.h>

/*
 * AES-128, on the fly. The context is 176 bytes and belongs to the
 * caller. There is no S-box table and no static state.
 *
 * aes128_encrypt and aes128_decrypt update block in place. That block
 * is the state and the output. block must not overlap ctx: the rounds
 * read the schedule while they write the block. setkey copies 16
 * bytes forward. key == ctx is safe. A key at or after ctx
 * (key == ctx + n) is also safe, because each source byte is read
 * before the write reaches it. A key that overlaps ctx from before
 * (key within the 15 bytes below ctx) is not safe: the write reaches
 * key bytes that have not been read yet.
 * encrypt and decrypt do not write the context.
 *
 * A call written aes128_encrypt(...) is the smallc callee. The
 * undecorated symbol is the smallc caller-cleanup entry, so a function
 * pointer can use it. aes128_encrypt_sdcc is the sdccdecl entry.
 * setkey and decrypt use the same three entries.
 *
 * FIPS-197 appendix C.1: key 00..0f and block 00112233..ff encrypt to
 * 69c4e0d86a7b0430d8cdb78070b4c55a.
 */

#define AES128_CTX 176

typedef struct { uint8_t rk[176]; } aes128_ctx;   /* 11 * 16 */

#ifdef __SDCC

extern void __LIB__ aes128_setkey_sdcc(aes128_ctx *ctx, const uint8_t *key);
extern void __LIB__ aes128_encrypt_sdcc(const aes128_ctx *ctx, uint8_t block[16]);
extern void __LIB__ aes128_decrypt_sdcc(const aes128_ctx *ctx, uint8_t block[16]);

#define aes128_setkey aes128_setkey_sdcc
#define aes128_encrypt aes128_encrypt_sdcc
#define aes128_decrypt aes128_decrypt_sdcc

#else

extern void __LIB__ aes128_setkey(aes128_ctx *ctx, const uint8_t *key) __smallc;
extern void __LIB__ aes128_setkey_callee(aes128_ctx *ctx, const uint8_t *key) __smallc __z88dk_callee;
extern void __LIB__ aes128_setkey_sdcc(aes128_ctx *ctx, const uint8_t *key) __z88dk_sdccdecl;

#define aes128_setkey(ctx, key) aes128_setkey_callee(ctx, key)

extern void __LIB__ aes128_encrypt(const aes128_ctx *ctx, uint8_t block[16]) __smallc;
extern void __LIB__ aes128_encrypt_callee(const aes128_ctx *ctx, uint8_t block[16]) __smallc __z88dk_callee;
extern void __LIB__ aes128_encrypt_sdcc(const aes128_ctx *ctx, uint8_t block[16]) __z88dk_sdccdecl;

#define aes128_encrypt(ctx, block) aes128_encrypt_callee(ctx, block)

extern void __LIB__ aes128_decrypt(const aes128_ctx *ctx, uint8_t block[16]) __smallc;
extern void __LIB__ aes128_decrypt_callee(const aes128_ctx *ctx, uint8_t block[16]) __smallc __z88dk_callee;
extern void __LIB__ aes128_decrypt_sdcc(const aes128_ctx *ctx, uint8_t block[16]) __z88dk_sdccdecl;

#define aes128_decrypt(ctx, block) aes128_decrypt_callee(ctx, block)

#endif

#endif
