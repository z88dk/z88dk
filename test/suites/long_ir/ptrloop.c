/* A local pointer that walks a buffer inside a loop, held in DE across it.
 * The pointer's frame slot is never written, so every shape must either keep
 * the pointer resident to the end of the loop or give the slot a value.
 *
 *  sum_bytes   byte sum over an array
 *  crc8        bitwise CRC-8 with a counted inner loop
 *  find_first  the pointer is read after the loop
 *  sum_n       a bound from a parameter; the loop may not run at all
 *  fill_ramp   byte stores through the pointer
 *  count_down  the pointer steps backwards
 *  nest        the inner pointer restarts for each row
 *  twice       two loops one after the other
 *  with_call   a call inside the loop
 *  local_arr   a walk over a local array, the pointer a frame address
 *  call_before a call before the loop; the pointer still rides DE
 *  call_inside a call in every iteration; the pointer stays out of DE
 *  call_after  the pointer read after a call that follows the loop
 *  crc_len     the pointer read after the loop, which may not run
 *  crc_stop    the same with an early exit
 */
#include "test.h"

#define SUM_BYTES 32
#define CRC8 30
#define SUM_N10 1007
#define SUM_N64 8224
#define FILL_RAMP 289
#define COUNT_DOWN 84
#define NEST 496
#define TWICE 4128
#define CALL_INSIDE 1816
#define CALL_AFTER 5616
#define LOCAL_ARR 0x0303u
#define CRC_LEN0 0
#define CRC_LEN7 22023u
#define CRC_LEN64 7744u
#define CRC_STOP20 63508u
#define CRC_STOP_NONE 7744u

static unsigned char buf[64];
static unsigned char grid[4][8];
static volatile int sink;

static void fill_buf(void)
{
    for (int i = 0; i < 64; i++) buf[i] = (unsigned char)(i * 37 + 11);
}

/* the byte loop: the walking pointer needs no slot */
static int sum_bytes(void)
{
    unsigned char s = 0;
    for (int i = 0; i < 64; i++) s = (unsigned char)(s + buf[i]);
    return s;
}

static int crc8(void)
{
    unsigned char crc = 0;
    for (int i = 0; i < 64; i++) {
        crc ^= buf[i];
        for (unsigned char b = 0; b < 8; b++) {
            if (crc & 0x80)
                crc = (unsigned char)((crc << 1) ^ 0x07);
            else
                crc = (unsigned char)(crc << 1);
        }
    }
    return crc;
}

/* the pointer is read after the loop */
static int find_first(unsigned char v)
{
    const unsigned char *p = buf;
    const unsigned char *end = buf + 64;
    while (p < end && *p != v) p++;
    return (int)(p - buf);
}

/* the loop is skipped when n is 0 */
static int sum_n(unsigned n)
{
    unsigned char *p = buf;
    unsigned char *end = buf + n;
    int s = 0;
    while (p < end) { s += *p; p++; }
    return s;
}

/* byte stores through the pointer */
static int fill_ramp(void)
{
    unsigned char *p = buf;
    unsigned char k = 3;
    while (p < buf + 40) { *p++ = k; k = (unsigned char)(k + 5); }
    return buf[0] + buf[17] + buf[39];
}

/* the loop runs backwards */
static int count_down(void)
{
    const unsigned char *p = buf + 63;
    int s = 0;
    while (p >= buf + 8) { s += *p & 3; p--; }
    return s;
}

/* nested loops, the inner pointer restarts each row */
static int nest(void)
{
    int total = 0;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 8; c++) grid[r][c] = (unsigned char)(r * 8 + c);
    for (int r = 0; r < 4; r++) {
        unsigned char x = 0;
        for (int c = 0; c < 8; c++) x = (unsigned char)(x + grid[r][c]);
        total += x;
    }
    return total;
}

/* two loops one after the other */
static int twice(void)
{
    unsigned char a = 0, b = 0;
    for (int i = 0; i < 32; i++) a = (unsigned char)(a + buf[i]);
    for (int i = 32; i < 64; i++) b ^= buf[i];
    return a * 256 + b;
}

/* a call between the loop and its end */
static void touch(void) { sink++; }

static int with_call(void)
{
    unsigned char s = 0;
    for (int i = 0; i < 64; i++) { s = (unsigned char)(s + buf[i]); if (i == 31) touch(); }
    return s;
}

/* the byte and the bit counter hold BC: the pointer rides DE, is read after
   the loop, and the loop may not run */
static unsigned crc_len(unsigned n)
{
    const unsigned char *p = buf;
    const unsigned char *end = buf + n;
    unsigned char crc = 0;
    while (p < end) {
        crc ^= *p++;
        for (unsigned char b = 0; b < 8; b++) {
            if (crc & 0x80)
                crc = (unsigned char)((crc << 1) ^ 0x07);
            else
                crc = (unsigned char)(crc << 1);
        }
    }
    return (unsigned)crc * 256u + (unsigned)(p - buf);
}

/* the same with an early exit */
static unsigned crc_stop(unsigned char stop)
{
    const unsigned char *p = buf;
    unsigned char crc = 0;
    for (int i = 0; i < 64; i++) {
        if (*p == stop) break;
        crc ^= *p++;
        for (unsigned char b = 0; b < 8; b++) {
            if (crc & 0x80)
                crc = (unsigned char)((crc << 1) ^ 0x07);
            else
                crc = (unsigned char)(crc << 1);
        }
    }
    return (unsigned)crc * 256u + (unsigned)(p - buf);
}

/* a walk over a local array: the pointer starts as a frame address */
static unsigned local_arr(void)
{
    unsigned char b[6] = { 0, 1, 0, 1, 0, 1 };
    unsigned int plus = 0, minus = 6, i;
    for (i = 0; i < 6; ++i) {
        plus  += !b[i];
        minus -= !b[i];
    }
    return (plus << 8) | minus;
}

/* a call before the loop: the pointer still rides DE */
static int call_before(void)
{
    unsigned char crc = 0;
    touch();
    for (int i = 0; i < 64; i++) {
        crc ^= buf[i];
        for (unsigned char b = 0; b < 8; b++) {
            if (crc & 0x80)
                crc = (unsigned char)((crc << 1) ^ 0x07);
            else
                crc = (unsigned char)(crc << 1);
        }
    }
    return crc;
}

/* a call in every iteration: the pointer cannot live in DE */
static int call_inside(void)
{
    const unsigned char *p = buf;
    int s = 0;
    while (p < buf + 16) { s += *p; touch(); p++; }
    return s + (int)(p - buf);
}

/* the pointer is read after a call that follows the loop */
static int call_after(void)
{
    const unsigned char *p = buf;
    int s = 0;
    while (p < buf + 16) { s += *p & 7; p++; }
    touch();
    return s * 100 + (int)(p - buf);
}

static void check(void)
{
    fill_buf();
    assertEqual(sum_bytes(), SUM_BYTES);
    assertEqual(crc8(), CRC8);
    assertEqual(find_first(11 + 37 * 9), 9);
    assertEqual(find_first(2), 64);
    assertEqual(sum_n(0), 0);
    assertEqual(sum_n(10), SUM_N10);
    assertEqual(sum_n(64), SUM_N64);
    assertEqual(count_down(), COUNT_DOWN);
    assertEqual(nest(), NEST);
    assertEqual(twice(), TWICE);
    assertEqual(with_call(), SUM_BYTES);
    assertEqual(crc_len(0), CRC_LEN0);
    assertEqual(crc_len(7), CRC_LEN7);
    assertEqual(crc_len(64), CRC_LEN64);
    assertEqual(crc_stop(11 + 37 * 20), CRC_STOP20);
    assertEqual(crc_stop(2), CRC_STOP_NONE);
    assertEqual(call_before(), CRC8);
    assertEqual(call_inside(), CALL_INSIDE);
    assertEqual(call_after(), CALL_AFTER);
    assertEqual(local_arr(), LOCAL_ARR);
    assertEqual(fill_ramp(), FILL_RAMP);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("local pointer walking a buffer");
    suite_add_test(check);
    return suite_run();
}
