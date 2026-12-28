#ifndef _AES_H
#define _AES_H

#include <stdint.h>
#include <sys/compiler.h>

/*
 * AES-128 and AES-256. The context belongs to the caller.
 * The default entries compute the S-box on the fly. That path has
 * no table and no static state.
 *
 * Define AES_USE_TABLE before this include when you encrypt or
 * decrypt more than one block. Filling the S-box costs about the
 * same as one block on the fly. Twelve function-like macros are
 * defined: six plain names and six _tab names. The six plain call
 * macros then use the _tab entries.
 * Those macros are aes128_setkey, aes128_encrypt, aes128_decrypt,
 * aes256_setkey, aes256_encrypt, and aes256_decrypt.
 * A _tab setkey fills a 256-byte BSS S-box and one ready byte on
 * first use. The first setkey calls aes_init_sbox when that ready
 * byte is clear. A _tab decrypt fills a second 256-byte inverse
 * and its ready byte. The first decrypt calls aes_init_invsbox
 * when that ready byte is clear. That init also fills the forward
 * S-box when the forward ready byte is clear.
 * A _tab encrypt reads the forward table. Call setkey, or call
 * aes_init_sbox before setkey. aes_init_sbox fills the table only.
 * setkey supplies the key schedule and that fill.
 * aes_init_sbox and aes_init_invsbox take no arguments. A second
 * call writes the same bytes. Call aes_init_sbox before setkey
 * when you want that fill outside setkey.
 * A program that names no table entry (_tab symbol, aes_init_sbox,
 * or aes_init_invsbox) links neither table. Calling aes_init_sbox
 * links the forward table; aes_init_invsbox links both.
 * A _tab encrypt or setkey links the forward table. A _tab decrypt
 * links the inverse table as well.
 * The plain symbol stays caller-cleanup for a function pointer.
 * AES_USE_TABLE does not retarget &name. A pointer to the plain
 * name calls the entry with no table. Use the _tab name for a
 * pointer that must use the table.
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
 * The C name is the same for every compiler. A written call is the
 * callee. The plain symbol stays caller-cleanup, so a function
 * pointer can use it. The pointer type carries __smallc. Without
 * that, SDCC pushes right to left. Classic SDCC uses the same
 * __smallc entries as sccz80 and 80cc. _name is that entry. ___name is the same
 * entry for the classic clang bridge.
 * aes128_encrypt, _aes128_encrypt and ___aes128_encrypt are
 * asm_aes128_encrypt_smallc. The callee names are
 * asm_aes128_encrypt_callee. setkey, decrypt, and the aes256
 * names follow that.
 * asm_aes128_encrypt is the register core (HL = block, DE = context).
 * aes256 uses that core's round steps. There is no second S-box.
 *
 * FIPS-197 appendix C.1: key 00..0f and block 00112233..ff encrypt to
 * 69c4e0d86a7b0430d8cdb78070b4c55a.
 *
 * AES-256 has its own context. The context is 240 bytes. That is
 * 15 round keys, so Nr is 14. aes128_ctx stays 176 bytes.
 *
 * Call aes256_setkey once with a 32-byte key. Then call
 * aes256_encrypt or aes256_decrypt for each 16-byte block.
 * The context stays valid until the caller reuses that memory.
 * encrypt and decrypt do not write the context.
 * The block is updated in place. The block must not overlap ctx.
 * setkey copies 32 bytes forward. key == ctx is safe.
 * A key at or after ctx (key == ctx + n) is safe.
 * A key in the 31 bytes before ctx is not safe.
 *
 * FIPS-197 appendix C.3: key 000102..1f and block 00112233..ff
 * encrypt to 8ea2b7ca516745bfeafc49904b496089.
 * Decrypt of that ciphertext returns the plaintext.
 * A console session for that vector prints these lines.
 * key 000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f
 * block 00112233445566778899aabbccddeeff
 * cipher 8ea2b7ca516745bfeafc49904b496089
 * plain 00112233445566778899aabbccddeeff
 */

#define AES128_CTX 176
#define AES256_CTX 240

typedef struct { uint8_t rk[176]; } aes128_ctx;   /* 11 * 16, Nr = 10 */
typedef struct { uint8_t rk[240]; } aes256_ctx;   /* 15 * 16, Nr = 14 */

#ifdef __SDCC

extern void aes128_setkey(aes128_ctx *ctx, const uint8_t *key) __smallc;
extern void aes128_setkey_callee(aes128_ctx *ctx, const uint8_t *key) __smallc __z88dk_callee;
extern void aes128_encrypt(const aes128_ctx *ctx, uint8_t block[16]) __smallc;
extern void aes128_encrypt_callee(const aes128_ctx *ctx, uint8_t block[16]) __smallc __z88dk_callee;
extern void aes128_decrypt(const aes128_ctx *ctx, uint8_t block[16]) __smallc;
extern void aes128_decrypt_callee(const aes128_ctx *ctx, uint8_t block[16]) __smallc __z88dk_callee;
extern void aes256_setkey(aes256_ctx *ctx, const uint8_t *key) __smallc;
extern void aes256_setkey_callee(aes256_ctx *ctx, const uint8_t *key) __smallc __z88dk_callee;
extern void aes256_encrypt(const aes256_ctx *ctx, uint8_t block[16]) __smallc;
extern void aes256_encrypt_callee(const aes256_ctx *ctx, uint8_t block[16]) __smallc __z88dk_callee;
extern void aes256_decrypt(const aes256_ctx *ctx, uint8_t block[16]) __smallc;
extern void aes256_decrypt_callee(const aes256_ctx *ctx, uint8_t block[16]) __smallc __z88dk_callee;
extern void aes128_setkey_tab(aes128_ctx *ctx, const uint8_t *key) __smallc;
extern void aes128_setkey_tab_callee(aes128_ctx *ctx, const uint8_t *key) __smallc __z88dk_callee;
extern void aes128_encrypt_tab(const aes128_ctx *ctx, uint8_t block[16]) __smallc;
extern void aes128_encrypt_tab_callee(const aes128_ctx *ctx, uint8_t block[16]) __smallc __z88dk_callee;
extern void aes128_decrypt_tab(const aes128_ctx *ctx, uint8_t block[16]) __smallc;
extern void aes128_decrypt_tab_callee(const aes128_ctx *ctx, uint8_t block[16]) __smallc __z88dk_callee;
extern void aes256_setkey_tab(aes256_ctx *ctx, const uint8_t *key) __smallc;
extern void aes256_setkey_tab_callee(aes256_ctx *ctx, const uint8_t *key) __smallc __z88dk_callee;
extern void aes256_encrypt_tab(const aes256_ctx *ctx, uint8_t block[16]) __smallc;
extern void aes256_encrypt_tab_callee(const aes256_ctx *ctx, uint8_t block[16]) __smallc __z88dk_callee;
extern void aes256_decrypt_tab(const aes256_ctx *ctx, uint8_t block[16]) __smallc;
extern void aes256_decrypt_tab_callee(const aes256_ctx *ctx, uint8_t block[16]) __smallc __z88dk_callee;
extern void aes_init_sbox(void);
extern void aes_init_invsbox(void);

#ifndef __STDC_ABI_ONLY
#ifdef AES_USE_TABLE
#define aes128_setkey(ctx, key) aes128_setkey_tab_callee(ctx, key)
#define aes128_encrypt(ctx, block) aes128_encrypt_tab_callee(ctx, block)
#define aes128_decrypt(ctx, block) aes128_decrypt_tab_callee(ctx, block)
#define aes256_setkey(ctx, key) aes256_setkey_tab_callee(ctx, key)
#define aes256_encrypt(ctx, block) aes256_encrypt_tab_callee(ctx, block)
#define aes256_decrypt(ctx, block) aes256_decrypt_tab_callee(ctx, block)
#else
#define aes128_setkey(ctx, key) aes128_setkey_callee(ctx, key)
#define aes128_encrypt(ctx, block) aes128_encrypt_callee(ctx, block)
#define aes128_decrypt(ctx, block) aes128_decrypt_callee(ctx, block)
#define aes256_setkey(ctx, key) aes256_setkey_callee(ctx, key)
#define aes256_encrypt(ctx, block) aes256_encrypt_callee(ctx, block)
#define aes256_decrypt(ctx, block) aes256_decrypt_callee(ctx, block)
#endif
#define aes128_setkey_tab(ctx, key) aes128_setkey_tab_callee(ctx, key)
#define aes128_encrypt_tab(ctx, block) aes128_encrypt_tab_callee(ctx, block)
#define aes128_decrypt_tab(ctx, block) aes128_decrypt_tab_callee(ctx, block)
#define aes256_setkey_tab(ctx, key) aes256_setkey_tab_callee(ctx, key)
#define aes256_encrypt_tab(ctx, block) aes256_encrypt_tab_callee(ctx, block)
#define aes256_decrypt_tab(ctx, block) aes256_decrypt_tab_callee(ctx, block)
#endif

#else

extern void __LIB__ aes128_setkey(aes128_ctx *ctx, const uint8_t *key) __smallc;
extern void __LIB__ aes128_setkey_callee(aes128_ctx *ctx, const uint8_t *key) __smallc __z88dk_callee;
extern void __LIB__ aes128_encrypt(const aes128_ctx *ctx, uint8_t block[16]) __smallc;
extern void __LIB__ aes128_encrypt_callee(const aes128_ctx *ctx, uint8_t block[16]) __smallc __z88dk_callee;
extern void __LIB__ aes128_decrypt(const aes128_ctx *ctx, uint8_t block[16]) __smallc;
extern void __LIB__ aes128_decrypt_callee(const aes128_ctx *ctx, uint8_t block[16]) __smallc __z88dk_callee;
extern void __LIB__ aes256_setkey(aes256_ctx *ctx, const uint8_t *key) __smallc;
extern void __LIB__ aes256_setkey_callee(aes256_ctx *ctx, const uint8_t *key) __smallc __z88dk_callee;
extern void __LIB__ aes256_encrypt(const aes256_ctx *ctx, uint8_t block[16]) __smallc;
extern void __LIB__ aes256_encrypt_callee(const aes256_ctx *ctx, uint8_t block[16]) __smallc __z88dk_callee;
extern void __LIB__ aes256_decrypt(const aes256_ctx *ctx, uint8_t block[16]) __smallc;
extern void __LIB__ aes256_decrypt_callee(const aes256_ctx *ctx, uint8_t block[16]) __smallc __z88dk_callee;
extern void __LIB__ aes128_setkey_tab(aes128_ctx *ctx, const uint8_t *key) __smallc;
extern void __LIB__ aes128_setkey_tab_callee(aes128_ctx *ctx, const uint8_t *key) __smallc __z88dk_callee;
extern void __LIB__ aes128_encrypt_tab(const aes128_ctx *ctx, uint8_t block[16]) __smallc;
extern void __LIB__ aes128_encrypt_tab_callee(const aes128_ctx *ctx, uint8_t block[16]) __smallc __z88dk_callee;
extern void __LIB__ aes128_decrypt_tab(const aes128_ctx *ctx, uint8_t block[16]) __smallc;
extern void __LIB__ aes128_decrypt_tab_callee(const aes128_ctx *ctx, uint8_t block[16]) __smallc __z88dk_callee;
extern void __LIB__ aes256_setkey_tab(aes256_ctx *ctx, const uint8_t *key) __smallc;
extern void __LIB__ aes256_setkey_tab_callee(aes256_ctx *ctx, const uint8_t *key) __smallc __z88dk_callee;
extern void __LIB__ aes256_encrypt_tab(const aes256_ctx *ctx, uint8_t block[16]) __smallc;
extern void __LIB__ aes256_encrypt_tab_callee(const aes256_ctx *ctx, uint8_t block[16]) __smallc __z88dk_callee;
extern void __LIB__ aes256_decrypt_tab(const aes256_ctx *ctx, uint8_t block[16]) __smallc;
extern void __LIB__ aes256_decrypt_tab_callee(const aes256_ctx *ctx, uint8_t block[16]) __smallc __z88dk_callee;
extern void __LIB__ aes_init_sbox(void);
extern void __LIB__ aes_init_invsbox(void);

#ifndef __STDC_ABI_ONLY
#ifdef AES_USE_TABLE
#define aes128_setkey(ctx, key) aes128_setkey_tab_callee(ctx, key)
#define aes128_encrypt(ctx, block) aes128_encrypt_tab_callee(ctx, block)
#define aes128_decrypt(ctx, block) aes128_decrypt_tab_callee(ctx, block)
#define aes256_setkey(ctx, key) aes256_setkey_tab_callee(ctx, key)
#define aes256_encrypt(ctx, block) aes256_encrypt_tab_callee(ctx, block)
#define aes256_decrypt(ctx, block) aes256_decrypt_tab_callee(ctx, block)
#else
#define aes128_setkey(ctx, key) aes128_setkey_callee(ctx, key)
#define aes128_encrypt(ctx, block) aes128_encrypt_callee(ctx, block)
#define aes128_decrypt(ctx, block) aes128_decrypt_callee(ctx, block)
#define aes256_setkey(ctx, key) aes256_setkey_callee(ctx, key)
#define aes256_encrypt(ctx, block) aes256_encrypt_callee(ctx, block)
#define aes256_decrypt(ctx, block) aes256_decrypt_callee(ctx, block)
#endif
#define aes128_setkey_tab(ctx, key) aes128_setkey_tab_callee(ctx, key)
#define aes128_encrypt_tab(ctx, block) aes128_encrypt_tab_callee(ctx, block)
#define aes128_decrypt_tab(ctx, block) aes128_decrypt_tab_callee(ctx, block)
#define aes256_setkey_tab(ctx, key) aes256_setkey_tab_callee(ctx, key)
#define aes256_encrypt_tab(ctx, block) aes256_encrypt_tab_callee(ctx, block)
#define aes256_decrypt_tab(ctx, block) aes256_decrypt_tab_callee(ctx, block)
#endif

#endif

#endif
