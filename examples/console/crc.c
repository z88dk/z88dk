/*
 *	CRC console demo.
 *
 *	crc32, crc16_ccitt, and crc8 each take a buffer and a length.
 *	The buffer is read only. n is the number of bytes.
 *	crc32 is the PKZIP function. Init and xorout are 0xFFFFFFFF.
 *	crc32("123456789") returns 0xCBF43926.
 *	crc32 of an empty buffer returns 0.
 *	crc32_update chains buffers. Pass the previous result as crc.
 *	crc32_update does not apply the init or the final XOR.
 *	crc32_update(0xFFFFFFFF, "123456789", 9) returns 0x340BC6D9.
 *	An empty update returns the crc argument with no change.
 *	crc16_ccitt is CRC-16/CCITT-FALSE. Poly is 0x1021.
 *	Init is 0xFFFF and xorout is 0. "123456789" gives 0x29B1.
 *	crc8 uses poly 0x07, init 0xFF, and xorout 0.
 *	"123456789" gives 0xFB.
 *	Call the one-shot function for one buffer.
 *	Call the update function when the bytes arrive in parts.
 *
 *	This program prints the check values for "123456789".
 *	The second crc32 line is two crc32_update calls and the final XOR.
 *	crc32 cbf43926
 *	crc32 cbf43926
 *	crc16 29b1
 *	crc8 fb
 */


#include <stdio.h>
#include <stdint.h>
#include <crc.h>


static const char msg[] = "123456789";

static void hex32(const char *label, uint32_t v)
{
	static const char hex[] = "0123456789abcdef";
	int i;

	while (*label)
		putchar(*label++);
	putchar(' ');
	for (i = 28; i >= 0; i -= 4)
		putchar(hex[(v >> i) & 15]);
	putchar('\n');
}

static void hex16(const char *label, uint16_t v)
{
	static const char hex[] = "0123456789abcdef";
	int i;

	while (*label)
		putchar(*label++);
	putchar(' ');
	for (i = 12; i >= 0; i -= 4)
		putchar(hex[(v >> i) & 15]);
	putchar('\n');
}

static void hex8(const char *label, uint8_t v)
{
	static const char hex[] = "0123456789abcdef";

	while (*label)
		putchar(*label++);
	putchar(' ');
	putchar(hex[v >> 4]);
	putchar(hex[v & 15]);
	putchar('\n');
}

int main(void)
{
	uint32_t c32;
	uint16_t c16;
	uint8_t c8;

	c32 = crc32(msg, 9);
	hex32("crc32", c32);
	c32 = crc32_update(0xffffffffu, msg, 4);
	c32 = crc32_update(c32, msg + 4, 5);
	c32 ^= 0xffffffffu;
	hex32("crc32", c32);
	c16 = crc16_ccitt(msg, 9);
	hex16("crc16", c16);
	c8 = crc8(msg, 9);
	hex8("crc8", c8);
	return 0;
}
