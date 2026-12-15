/* A word kept in BC across a loop is shifted and updated in place: the CRC-16
 * step `if (c & 0x8000) c = (c << 1) ^ P; else c <<= 1;` runs as `sla c; rl b`
 * with the constant update through A straight into C and B, and `t = c << 1;
 * c = t OP k` is folded into `c <<= 1; c OP= k` first. Each form is checked
 * against a reference that computes the same thing a different way (a 32-bit
 * intermediate), so a lost carry, a stale HL, or a byte written to the wrong
 * half shows up as a wrong value. The loop has the benchmark's shape: a local
 * accumulator, a byte loop feeding it, and an inner bit counter.
 */
#include "test.h"

#define NI __attribute__((noinline))

static const unsigned char msg[] = "123456789";
static unsigned char buf[48];

/* CRC-16 over p[0..len), the benchmark's own form */
NI static unsigned int crc16_xmodem(const unsigned char *p, unsigned int len)
{
    unsigned int crc = 0;
    unsigned char i;
    while (len--) {
        crc ^= (unsigned int)*p++ << 8;
        for (i = 0; i < 8; i++) {
            if (crc & 0x8000)
                crc = (unsigned int)(crc << 1) ^ 0x1021;
            else
                crc <<= 1;
        }
    }
    return crc;
}

NI static unsigned int crc16_ccitt(const unsigned char *p, unsigned int len)
{
    unsigned int crc = 0xFFFF;
    unsigned char i;
    while (len--) {
        crc ^= (unsigned int)*p++ << 8;
        for (i = 0; i < 8; i++) {
            if (crc & 0x8000)
                crc = (unsigned int)(crc << 1) ^ 0x1021;
            else
                crc <<= 1;
        }
    }
    return crc;
}

/* the poly arm with each operator: if (x & 0x8000) x = (x << 1) OP k; else x <<= 1; */
static volatile unsigned int vk;

/* the real step uses a constant operand; the reference uses the same value
   through a volatile (a register operand), shifts by adding, and stays in 16
   bits, so it shares no code path with the loop under test */
#define STEP(name, OP, K) \
NI static unsigned int name(const unsigned char *p, unsigned int len) \
{ unsigned int x = 0xACE1u; unsigned char i; \
  while (len--) { x ^= (unsigned int)*p++ << 8; \
    for (i = 0; i < 8; i++) { \
      if (x & 0x8000) x = (unsigned int)(x << 1) OP (K); else x <<= 1; } } \
  return x; } \
NI static unsigned int name##_ref(const unsigned char *p, unsigned int len) \
{ unsigned int c = 0xACE1u, old, i; vk = (K); \
  while (len--) { c ^= (unsigned int)*p++ << 8; \
    for (i = 0; i < 8; i++) { \
      old = c; c = c + c; \
      if (old & 0x8000u) c = c OP vk; } } \
  return c; }

STEP(p_xor, ^, 0xA5C3u)
STEP(p_or,  |, 0x0101u)
STEP(p_and, &, 0x7FFEu)
STEP(p_add, +, 0x0303u)
STEP(p_sub, -, 0x0007u)

static void test_crc16_vectors(void)
{
    Assert(crc16_xmodem(msg, 9) == 0x31C3, "CRC-16/XMODEM of 123456789");
    Assert(crc16_ccitt(msg, 9) == 0x29B1, "CRC-16/CCITT-FALSE of 123456789");
    Assert(crc16_xmodem(msg, 0) == 0x0000, "empty input");
    Assert(crc16_ccitt(msg, 0) == 0xFFFF, "empty input leaves the seed");
}

static void test_poly_arm_operators(void)
{
    unsigned int i, n;
    for (i = 0; i < sizeof buf; i++)
        buf[i] = (unsigned char)(i * 37u + 11u);
    for (n = 0; n <= sizeof buf; n += 5) {
        Assert(p_xor(buf, n) == p_xor_ref(buf, n), "(x << 1) ^ k");
        Assert(p_or (buf, n) == p_or_ref (buf, n), "(x << 1) | k");
        Assert(p_and(buf, n) == p_and_ref(buf, n), "(x << 1) & k");
        Assert(p_add(buf, n) == p_add_ref(buf, n), "(x << 1) + k");
        Assert(p_sub(buf, n) == p_sub_ref(buf, n), "(x << 1) - k");
    }
    /* every byte value once, so both bytes of the state take every pattern */
    for (i = 0; i < 256; i += 16) {
        unsigned int k;
        for (k = 0; k < 16; k++) buf[k] = (unsigned char)(i + k);
        Assert(p_xor(buf, 16) == p_xor_ref(buf, 16), "xor, all byte values");
        Assert(p_sub(buf, 16) == p_sub_ref(buf, 16), "sub, all byte values");
    }
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("a word in BC shifted and updated in place");
    suite_add_test(test_crc16_vectors);
    suite_add_test(test_poly_arm_operators);
    return suite_run();
}
