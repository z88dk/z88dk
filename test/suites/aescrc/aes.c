#include <aes.h>
#include <stdint.h>
#include <string.h>
#include "test.h"

/* FIPS-197 appendix C.1. */
static const uint8_t key_c1[16] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
    0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f
};

static const uint8_t plain_c1[16] = {
    0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
    0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff
};

static const uint8_t cipher_c1[16] = {
    0x69, 0xc4, 0xe0, 0xd8, 0x6a, 0x7b, 0x04, 0x30,
    0xd8, 0xcd, 0xb7, 0x80, 0x70, 0xb4, 0xc5, 0x5a
};

/* FIPS-197 appendix B. */
static const uint8_t key_b[16] = {
    0x2b, 0x7e, 0x15, 0x16, 0x28, 0xae, 0xd2, 0xa6,
    0xab, 0xf7, 0x15, 0x88, 0x09, 0xcf, 0x4f, 0x3c
};

static const uint8_t plain_b[16] = {
    0x32, 0x43, 0xf6, 0xa8, 0x88, 0x5a, 0x30, 0x8d,
    0x31, 0x31, 0x98, 0xa2, 0xe0, 0x37, 0x07, 0x34
};

static const uint8_t cipher_b[16] = {
    0x39, 0x25, 0x84, 0x1d, 0x02, 0xdc, 0x09, 0xfb,
    0xdc, 0x11, 0x85, 0x97, 0x19, 0x6a, 0x0b, 0x32
};

static void load(uint8_t *block, const uint8_t *plain)
{
    int i;

    for (i = 0; i < 16; i++)
        block[i] = plain[i];
}

static void round_trip(const uint8_t *key, const uint8_t *plain,
                       const uint8_t *cipher, char *tag)
{
    aes128_ctx ctx;
    aes128_ctx saved;
    uint8_t block[16];

    aes128_setkey(&ctx, key);
    memcpy(&saved, &ctx, sizeof saved);
    load(block, plain);
    aes128_encrypt(&ctx, block);
    Assert(memcmp(block, cipher, 16) == 0, tag);
    Assert(memcmp(&ctx, &saved, sizeof saved) == 0, "encrypt keeps context");
    aes128_decrypt(&ctx, block);
    Assert(memcmp(block, plain, 16) == 0, "decrypt round trip");
    Assert(memcmp(&ctx, &saved, sizeof saved) == 0, "decrypt keeps context");
}

static void aes_known(void)
{
    aes128_ctx ctx;
    uint8_t block[16];
    void (*setk)(aes128_ctx *, const uint8_t *) __smallc = &aes128_setkey;
    void (*enc)(const aes128_ctx *, uint8_t *) __smallc = &aes128_encrypt;
    void (*dec)(const aes128_ctx *, uint8_t *) __smallc = &aes128_decrypt;

    round_trip(key_c1, plain_c1, cipher_c1, "FIPS-197 C.1 encrypt");
    round_trip(key_b, plain_b, cipher_b, "FIPS-197 B encrypt");

    load(block, plain_c1);
    setk(&ctx, key_c1);
    enc(&ctx, block);
    Assert(memcmp(block, cipher_c1, 16) == 0, "function pointer encrypt");
    dec(&ctx, block);
    Assert(memcmp(block, plain_c1, 16) == 0, "function pointer decrypt");

    load(block, plain_c1);
    aes128_setkey(&ctx, key_c1);
    aes128_encrypt(&ctx, block);
    Assert(memcmp(block, cipher_c1, 16) == 0, "callee encrypt");
    aes128_decrypt(&ctx, block);
    Assert(memcmp(block, plain_c1, 16) == 0, "callee decrypt");
}

/* key == ctx is a supported alias. The block stays a separate buffer. */
static void aes_key_alias(void)
{
    aes128_ctx aliased;
    aes128_ctx separate;
    uint8_t block[16];
    int i;

    for (i = 0; i < 16; i++)
        aliased.rk[i] = key_c1[i];
    aes128_setkey(&aliased, aliased.rk);
    aes128_setkey(&separate, key_c1);
    Assert(memcmp(aliased.rk, separate.rk, AES128_CTX) == 0, "key aliases context");
    load(block, plain_c1);
    aes128_encrypt(&aliased, block);
    Assert(memcmp(block, cipher_c1, 16) == 0, "encrypt after key alias");
}

/* FIPS-197 appendix C.3. Nr is 14 because the context is 15 round keys. */
static const uint8_t key_c3[32] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
    0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
    0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
    0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f
};

static const uint8_t cipher_c3[16] = {
    0x8e, 0xa2, 0xb7, 0xca, 0x51, 0x67, 0x45, 0xbf,
    0xea, 0xfc, 0x49, 0x90, 0x4b, 0x49, 0x60, 0x89
};

static void aes256_known(void)
{
    aes256_ctx ctx;
    aes256_ctx saved;
    uint8_t block[16];
    void (*setk)(aes256_ctx *, const uint8_t *) __smallc = &aes256_setkey;
    void (*enc)(const aes256_ctx *, uint8_t *) __smallc = &aes256_encrypt;
    void (*dec)(const aes256_ctx *, uint8_t *) __smallc = &aes256_decrypt;

    aes256_setkey(&ctx, key_c3);
    memcpy(&saved, &ctx, sizeof saved);
    load(block, plain_c1);
    aes256_encrypt(&ctx, block);
    Assert(memcmp(block, cipher_c3, 16) == 0, "FIPS-197 C.3 encrypt");
    Assert(memcmp(&ctx, &saved, sizeof saved) == 0, "aes256 encrypt keeps context");
    aes256_decrypt(&ctx, block);
    Assert(memcmp(block, plain_c1, 16) == 0, "aes256 decrypt round trip");
    Assert(memcmp(&ctx, &saved, sizeof saved) == 0, "aes256 decrypt keeps context");

    load(block, plain_c1);
    setk(&ctx, key_c3);
    enc(&ctx, block);
    Assert(memcmp(block, cipher_c3, 16) == 0, "function pointer aes256");
    dec(&ctx, block);
    Assert(memcmp(block, plain_c1, 16) == 0, "function pointer aes256 decrypt");

    load(block, plain_c1);
    aes256_setkey(&ctx, key_c3);
    aes256_encrypt(&ctx, block);
    Assert(memcmp(block, cipher_c3, 16) == 0, "callee aes256");
    aes256_decrypt(&ctx, block);
    Assert(memcmp(block, plain_c1, 16) == 0, "callee aes256 decrypt");
}

extern uint8_t aes_sbox_table[256];
extern uint8_t aes_invsbox_table[256];

static int same256(const uint8_t *a, const uint8_t *b)
{
    int i;

    for (i = 0; i < 256; i++) {
        if (a[i] != b[i])
            return 0;
    }
    return 1;
}

/* Tab path. The first setkey fills the table. Both ABIs. */
static void aes_tab_known(void)
{
    aes128_ctx ctx;
    aes256_ctx ctx256;
    uint8_t block[16];
    uint8_t snap[256];
    uint8_t isnap[256];
    int i;
    void (*setk)(aes128_ctx *, const uint8_t *) __smallc = &aes128_setkey_tab;
    void (*enc)(const aes128_ctx *, uint8_t *) __smallc = &aes128_encrypt_tab;
    void (*dec)(const aes128_ctx *, uint8_t *) __smallc = &aes128_decrypt_tab;
    void (*setk256)(aes256_ctx *, const uint8_t *) __smallc = &aes256_setkey_tab;
    void (*enc256)(const aes256_ctx *, uint8_t *) __smallc = &aes256_encrypt_tab;
    void (*dec256)(const aes256_ctx *, uint8_t *) __smallc = &aes256_decrypt_tab;

    load(block, plain_c1);
    aes128_setkey_tab(&ctx, key_c1);
    aes128_encrypt_tab(&ctx, block);
    Assert(memcmp(block, cipher_c1, 16) == 0, "tab C.1 callee");
    Assert(aes_sbox_table[0] == 0x63, "sbox[0]");
    Assert(aes_sbox_table[1] == 0x7c, "sbox[1]");
    Assert(aes_sbox_table[255] == 0x16, "sbox[255]");
    for (i = 0; i < 256; i++)
        snap[i] = aes_sbox_table[i];
    aes_init_sbox();
    Assert(same256(snap, aes_sbox_table), "init sbox idempotent");

    load(block, plain_c1);
    setk(&ctx, key_c1);
    enc(&ctx, block);
    Assert(memcmp(block, cipher_c1, 16) == 0, "tab C.1 pointer");
    dec(&ctx, block);
    Assert(memcmp(block, plain_c1, 16) == 0, "tab C.1 pointer decrypt");
    Assert(aes_invsbox_table[0] == 0x52, "inv[0]");
    Assert(aes_invsbox_table[0x63] == 0x00, "inv[0x63]");
    for (i = 0; i < 256; i++)
        Assert(aes_invsbox_table[aes_sbox_table[i]] == (uint8_t)i, "inv permutation");
    for (i = 0; i < 256; i++)
        isnap[i] = aes_invsbox_table[i];
    aes_init_invsbox();
    Assert(same256(isnap, aes_invsbox_table), "init invsbox idempotent");
    Assert(same256(snap, aes_sbox_table), "inv init keeps sbox");

    load(block, cipher_c1);
    aes128_decrypt_tab(&ctx, block);
    Assert(memcmp(block, plain_c1, 16) == 0, "tab C.1 callee decrypt");

    load(block, plain_c1);
    aes128_setkey(&ctx, key_c1);
    aes128_encrypt(&ctx, block);
    Assert(memcmp(block, cipher_c1, 16) == 0, "fly still C.1 after init");

    load(block, plain_c1);
    aes256_setkey_tab(&ctx256, key_c3);
    aes256_encrypt_tab(&ctx256, block);
    Assert(memcmp(block, cipher_c3, 16) == 0, "tab C.3 callee");
    aes256_decrypt_tab(&ctx256, block);
    Assert(memcmp(block, plain_c1, 16) == 0, "tab C.3 callee decrypt");
    load(block, plain_c1);
    setk256(&ctx256, key_c3);
    enc256(&ctx256, block);
    Assert(memcmp(block, cipher_c3, 16) == 0, "tab C.3 pointer");
    dec256(&ctx256, block);
    Assert(memcmp(block, plain_c1, 16) == 0, "tab C.3 pointer decrypt");
}

int test_aes(void)
{
    suite_setup("AES");
    suite_add_test(aes_known);
    suite_add_test(aes_key_alias);
    suite_add_test(aes256_known);
    suite_add_test(aes_tab_known);
    return suite_run();
}
