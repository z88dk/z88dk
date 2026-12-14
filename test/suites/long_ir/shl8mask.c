/* A masked byte feeding a word `<< 8` (uint8_t y: (y & 0x18) << 8).  The
 * narrowed AND byte can stay in A with its slot store skipped as dst-dead;
 * SHL >= 8 must not take its direct slot-read path over the A cache (it read
 * the stale slot and broke the ZX tile backend's pixel address). */
#include "test.h"

static volatile unsigned int arg;

static unsigned int high(unsigned int y)
{
    return (unsigned int)(y & 0x18u) << 8;
}

static unsigned int pixel(unsigned int y, unsigned int x)
{
    return (unsigned int)((y & 0x18u) << 8)
         + (unsigned int)((y & 7u) << 5) + x;
}

static void check_shl8mask(void)
{
    arg = 0x00u; assertEqual(high(arg), 0x0000u);
    arg = 0x18u; assertEqual(high(arg), 0x1800u);
    arg = 0xffffu; assertEqual(high(arg), 0x1800u);
    arg = 0x0100u; assertEqual(high(arg), 0x0000u);
    arg = 0x12u; assertEqual(pixel(arg, 3u), 0x1000u + 0x40u + 3u);
    arg = 0x1bu; assertEqual(pixel(arg, 0u), 0x1800u + 0x60u);
    arg = 0x00u; assertEqual(pixel(arg, 255u), 255u);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Narrowed byte feeding word shift");
    suite_add_test(check_shl8mask);
    return suite_run();
}
