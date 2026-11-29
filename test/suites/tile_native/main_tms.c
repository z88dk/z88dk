/*
 * The TMS9918 graphics II tile backend against a VRAM that is an array in RAM.
 * See mock_tms.asm.
 */
#include <stdint.h>
#include <string.h>
#include <tile.h>
#include "test.h"

#define NAME  0x1800
#define PG    0x0000
#define CT    0x2000
#define VRAM_BYTES 0x3800

extern uint8_t  _tms9918_screen_mode;
extern uint16_t _tms9918_pattern_name, _tms9918_pattern_generator, _tms9918_colour_table;
extern uint8_t  vram[VRAM_BYTES];
extern uint8_t  vpoke_calls, ldirvm_calls;

static uint8_t shadow[32 * 24];

/* 8 pattern rows then 8 colour bytes (ink high, paper low) */
static const uint8_t tile_a[16] = {
    0x81, 0x42, 0x24, 0x18, 0x18, 0x24, 0x42, 0x81,
    0xF1, 0xE1, 0xD1, 0xC1, 0xB1, 0xA1, 0x91, 0x81
};
static const uint8_t two[32] = {
    1, 2, 3, 4, 5, 6, 7, 8, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18,
    21, 22, 23, 24, 25, 26, 27, 28, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28
};

static void use_mode(uint8_t m)
{
    _tms9918_screen_mode = m;
    _tms9918_pattern_name = NAME;          /* graphics II's tables, as the console sets them */
    _tms9918_pattern_generator = PG;
    _tms9918_colour_table = CT;
    tile_init(32, 24, shadow);
    memset(vram, 0xEE, sizeof(vram));      /* a mark, to see what is written */
    vpoke_calls = ldirvm_calls = 0;
}

static uint16_t changed(void)
{
    uint16_t i, n = 0;

    for (i = 0; i < VRAM_BYTES; ++i)
        if (vram[i] != 0xEE)
            ++n;
    return n;
}

static void test_selection(void)
{
    struct tile_caps *c;

    use_mode(2);
    c = tile_getcaps();
    assertEqual(c->level, TILE_ATTR_ROWS);
    assertEqual(c->format, TILE_FMT_1BPP_ROWCOL);
    assertEqual(c->bytes, 16);

    use_mode(1);                           /* graphics 1: the generic console backend */
    assertEqual(tile_getcaps()->format, TILE_FMT_1BPP);
    use_mode(0);
    assertEqual(tile_getcaps()->format, TILE_FMT_1BPP);
    use_mode(2);
    assertEqual(tile_getcaps()->format, TILE_FMT_1BPP_ROWCOL);
}

static void test_draw_is_a_name_table_write(void)
{
    use_mode(2);
    tile_art_table(0, 100, 3);
    tile_put(5, 10, 101);
    assertEqual(vram[NAME + 10 * 32 + 5], 101);
    assertEqual(vpoke_calls, 1);
    assertEqual(ldirvm_calls, 0);
    assertEqual(changed(), 1);             /* nothing else in VRAM was touched */

    tile_put(5, 10, 101);                  /* the diff is the engine's */
    assertEqual(vpoke_calls, 1);

    tile_put(0, 0, 7);
    tile_put(31, 23, 250);
    assertEqual(vram[NAME + 0], 7);
    assertEqual(vram[NAME + 23 * 32 + 31], 250);
    assertEqual(changed(), 3);
}

static void test_map(void)
{
    static const uint8_t ids[6] = { 11, 12, 11, 12, 255, 11 };

    use_mode(2);
    tile_map(4, 6, 3, 2, ids, 3);
    assertEqual(vram[NAME + 6 * 32 + 4], 11);
    assertEqual(vram[NAME + 6 * 32 + 5], 12);
    assertEqual(vram[NAME + 6 * 32 + 6], 11);
    assertEqual(vram[NAME + 7 * 32 + 4], 12);
    assertEqual(vram[NAME + 7 * 32 + 5], 0xEE);   /* the 255 */
    assertEqual(vram[NAME + 7 * 32 + 6], 11);
    assertEqual(vpoke_calls, 5);
}

static void test_define_uploads_to_all_three_banks(void)
{
    uint8_t bank, r;

    use_mode(2);
    tile_art_table(0, 100, 3);
    tile_define(101, tile_a);
    assertEqual(ldirvm_calls, 6);          /* patterns and colours, three banks each */
    for (bank = 0; bank < 3; ++bank)
        for (r = 0; r < 8; ++r) {
            assertEqual(vram[PG + bank * 0x800 + 101 * 8 + r], tile_a[r]);
            assertEqual(vram[CT + bank * 0x800 + 101 * 8 + r], tile_a[8 + r]);
        }
    assertEqual(changed(), 48);            /* and nothing else */
}

static void test_defineset(void)
{
    uint8_t bank, r;

    use_mode(2);
    tile_art_table(0, 100, 4);
    tile_defineset(102, 2, two);
    assertEqual(ldirvm_calls, 12);
    for (bank = 0; bank < 3; ++bank)
        for (r = 0; r < 8; ++r) {
            assertEqual(vram[PG + bank * 0x800 + 102 * 8 + r], two[r]);
            assertEqual(vram[CT + bank * 0x800 + 102 * 8 + r], two[8 + r]);
            assertEqual(vram[PG + bank * 0x800 + 103 * 8 + r], two[16 + r]);
            assertEqual(vram[CT + bank * 0x800 + 103 * 8 + r], two[24 + r]);
        }
    assertEqual(changed(), 96);
}

static void test_define_outside_the_range_is_ignored(void)
{
    use_mode(2);
    tile_art_table(0, 100, 3);             /* 100, 101, 102 */
    tile_define(99, tile_a);
    tile_define(103, tile_a);
    tile_defineset(102, 2, two);           /* runs past the end */
    assertEqual(changed(), 0);
    assertEqual(ldirvm_calls, 0);

    tile_art_table(0, 250, 10);            /* past 254: nothing registered */
    tile_define(250, tile_a);
    assertEqual(changed(), 0);
}

int main(int argc, char *argv[])
{
    suite_setup("tile_tms");
    suite_add_test(test_selection);
    suite_add_test(test_draw_is_a_name_table_write);
    suite_add_test(test_map);
    suite_add_test(test_define_uploads_to_all_three_banks);
    suite_add_test(test_defineset);
    suite_add_test(test_define_outside_the_range_is_ignored);
    return suite_run();
}
