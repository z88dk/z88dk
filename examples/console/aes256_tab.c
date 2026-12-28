/*
 *	AES-256 console demo with the S-box table.
 *
 *	Define AES_USE_TABLE before the include. The six call macros
 *	then use the _tab entries. Those macros are aes128_setkey,
 *	aes128_encrypt, aes128_decrypt, aes256_setkey, aes256_encrypt,
 *	and aes256_decrypt.
 *	Use the table when you encode more than one block. Filling the
 *	S-box costs about the same as one block on the fly.
 *	aes256.c computes the S-box on the fly and links no table.
 *	The forward table is 256 bytes of BSS plus one ready byte.
 *	Decrypt also links a 256-byte inverse and its ready byte.
 *	The first _tab setkey calls aes_init_sbox when the ready byte
 *	is clear. This program calls aes_init_sbox before setkey.
 *	A second call writes the same bytes. Both blocks share that fill.
 *	The first _tab decrypt calls aes_init_invsbox when its ready
 *	byte is clear. That call also fills the forward table when the
 *	forward ready byte is clear.
 *	A _tab encrypt reads the forward table. Call setkey, or call
 *	aes_init_sbox before setkey. aes_init_sbox fills the table only.
 *	setkey supplies the key schedule and that fill.
 *	AES_USE_TABLE does not retarget &name. A pointer to the plain
 *	name calls the entry with no table. Use the _tab name for a
 *	pointer that must use the table.
 *
 *	Call aes256_setkey once. Pass a 32-byte key and an aes256_ctx.
 *	The context is 240 bytes. That is 15 round keys, so Nr is 14.
 *	Keep the context until you reuse its memory.
 *	Then call aes256_encrypt on each 16-byte block.
 *	The function writes the ciphertext into that same block.
 *	Call aes256_decrypt to write the plaintext back.
 *	encrypt and decrypt do not write the context.
 *	The block must not overlap the context.
 *	setkey copies 32 bytes forward. key == ctx is safe.
 *	A key at or after the context is safe.
 *	A key in the 31 bytes before the context is not safe.
 *
 *	This program encodes two blocks with one key, then decodes them.
 *	The first block is FIPS-197 appendix C.3.
 *	key 000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f
 *	block 00112233445566778899aabbccddeeff
 *	block 000102030405060708090a0b0c0d0e0f
 *	cipher 8ea2b7ca516745bfeafc49904b496089
 *	cipher 5a6e045708fb7196f02e553d02c3a692
 *	plain 00112233445566778899aabbccddeeff
 *	plain 000102030405060708090a0b0c0d0e0f
 */


#define AES_USE_TABLE
#include <stdio.h>
#include <stdint.h>
#include <aes.h>


static const uint8_t key_c3[32] = {
	0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
	0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
	0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
	0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f
};

static const uint8_t plain_c3[16] = {
	0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
	0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff
};

static const uint8_t plain_b[16] = {
	0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
	0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f
};

static void hexout(const char *label, const uint8_t *p, int n)
{
	static const char hex[] = "0123456789abcdef";
	int i;

	while (*label)
		putchar(*label++);
	putchar(' ');
	for (i = 0; i < n; i++) {
		putchar(hex[p[i] >> 4]);
		putchar(hex[p[i] & 15]);
	}
	putchar('\n');
}

int main(void)
{
	aes256_ctx ctx;
	uint8_t block[2][16];
	int i;

	hexout("key", key_c3, 32);
	aes_init_sbox();
	aes256_setkey(&ctx, key_c3);
	for (i = 0; i < 16; i++) {
		block[0][i] = plain_c3[i];
		block[1][i] = plain_b[i];
	}
	hexout("block", block[0], 16);
	hexout("block", block[1], 16);
	aes256_encrypt(&ctx, block[0]);
	aes256_encrypt(&ctx, block[1]);
	hexout("cipher", block[0], 16);
	hexout("cipher", block[1], 16);
	aes256_decrypt(&ctx, block[0]);
	aes256_decrypt(&ctx, block[1]);
	hexout("plain", block[0], 16);
	hexout("plain", block[1], 16);
	return 0;
}
