/* long and long long multiplies in one program. On the r800 both use l_r800_mulu_32_32x32: linking
   them together gave a duplicate l_mulu_32_32x32, and the long long one used the software routine.
   mulmix_asm.ok checks which one is linked. */
#include "test.h"
static unsigned long A[] = { 0, 1, 0xffff, 0x10000UL, 0x12345678UL, 0x80000000UL, 0xffffffffUL, 0x00ff00ffUL, 0xdeadbeefUL };

/* the products again with shift and add only */
static unsigned long rl(unsigned long a, unsigned long b) { unsigned long r = 0; while (b) { if (b & 1) r += a; a <<= 1; b >>= 1; } return r; }
static unsigned long long rq(unsigned long long a, unsigned long long b) { unsigned long long r = 0; unsigned char i; for (i = 0; i < 64; i++) { if (b & 1) r += a; a += a; b >>= 1; } return r; }
static unsigned int bad;
__attribute__((noinline)) unsigned long ul(unsigned long a, unsigned long b) { return a * b; }
__attribute__((noinline)) long sl(long a, long b) { return a * b; }
__attribute__((noinline)) unsigned long long uq(unsigned long long a, unsigned long long b) { return a * b; }
__attribute__((noinline)) long long sq(long long a, long long b) { return a * b; }
static void t(void) { unsigned char i, j; for (i = 0; i < 9; i++) for (j = 0; j < 9; j++) {
  unsigned long x = A[i], y = A[j]; unsigned long long p, q;
  if (ul(x, y) != rl(x, y)) bad++;
  if ((unsigned long)sl((long)x, (long)y) != rl(x, y)) bad += 100;
  p = ((unsigned long long)x << 32) | A[(i + 3) % 9]; q = ((unsigned long long)A[(j + 5) % 9] << 32) | y;
  if (uq(p, q) != rq(p, q)) bad += 1000;
  if ((unsigned long long)sq((long long)p, (long long)q) != rq(p, q)) bad += 10000;
 } Assert(bad == 0, "products"); }
int main(void) { suite_setup("long and long long multiply together"); suite_add_test(t); return suite_run(); }
