/*
 *	AES-256 console demo.
 *
 *	Call aes256_setkey once. Pass a 32-byte key and an aes256_ctx.
 *	The context is 240 bytes. That is 15 round keys, so Nr is 14.
 *	Keep the context until you reuse its memory.
 *	Then call aes256_encrypt on one 16-byte block.
 *	The function writes the ciphertext into that same block.
 *	Call aes256_decrypt to write the plaintext back.
 *	encrypt and decrypt do not write the context.
 *	The block must not overlap the context.
 *	setkey copies 32 bytes forward. key == ctx is safe.
 *	A key at or after the context is safe.
 *	A key in the 31 bytes before the context is not safe.
 *	This program computes the S-box on the fly. There is no table.
 *	The round steps are the AES-128 steps.
 *	Use aes256_tab.c when you encode more than one block.
 *	The table is faster after that first block.
 *
 *	This program prints the FIPS-197 appendix C.3 vector.
 *	key 000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f
 *	block 00112233445566778899aabbccddeeff
 *	cipher 8ea2b7ca516745bfeafc49904b496089
 *	plain 00112233445566778899aabbccddeeff
 */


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
	uint8_t block[16];
	int i;

	hexout("key", key_c3, 32);
	hexout("block", plain_c3, 16);
	for (i = 0; i < 16; i++)
		block[i] = plain_c3[i];
	aes256_setkey(&ctx, key_c3);
	aes256_encrypt(&ctx, block);
	hexout("cipher", block, 16);
	aes256_decrypt(&ctx, block);
	hexout("plain", block, 16);
	return 0;
}
