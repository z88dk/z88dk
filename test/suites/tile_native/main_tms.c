/*
 * The TMS9918 graphics II tile backend against a VRAM that is an array in RAM.
 * See mock_tms.asm.
 *
 * A tile is drawn by copying its 8 pattern rows and its 8 colour rows into the
 * cell's own pattern slot: 8 * (y * 32 + x) in the pattern generator and in the
 * colour table, as the console does. The name table is not touched.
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
static uint16_t shadow16[32 * 24];
static uint8_t table[4 * 16];

/* 8 pattern rows then 8 colour bytes (ink high, paper low) */
static const uint8_t tile_a[16] = {
    0x81, 0x42, 0x24, 0x18, 0x18, 0x24, 0x42, 0x81,
    0xF1, 0xE1, 0xD1, 0xC1, 0xB1, 0xA1, 0x91, 0x81
};
static const uint8_t tile_b[16] = {
    1, 2, 3, 4, 5, 6, 7, 8, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18
};
static const uint8_t two[32] = {
    21, 22, 23, 24, 25, 26, 27, 28, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28,
    31, 32, 33, 34, 35, 36, 37, 38, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38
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

/* the cell's tile as it is in VRAM */
static int cell_is(uint8_t x, uint8_t y, const uint8_t *t)
{
    uint16_t slot = ((uint16_t)y * 32 + x) * 8;
    uint8_t r;

    for (r = 0; r < 8; ++r)
        if (vram[PG + slot + r] != t[r] || vram[CT + slot + r] != t[8 + r])
            return 0;
    return 1;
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

static void test_draw_copies_the_tile_into_the_cells_slot(void)
{
    use_mode(2);
    tile_art_table(table, 100, 3);
    tile_define(101, tile_a);
    tile_put(5, 10, 101);
    assertEqual(cell_is(5, 10, tile_a), 1);
    assertEqual(ldirvm_calls, 2);          /* the patterns, then the colours */
    assertEqual(changed(), 16);            /* nothing else in VRAM, and not the name table */
    assertEqual(vram[NAME + 10 * 32 + 5], 0xEE);

    tile_put(5, 10, 101);                  /* the diff is the engine's */
    assertEqual(ldirvm_calls, 2);
}

static void test_the_three_thirds(void)
{
    use_mode(2);
    tile_art_table(table, 100, 3);
    tile_define(101, tile_a);
    tile_define(102, tile_b);
    tile_put(0, 0, 101);                   /* the first cell */
    tile_put(31, 7, 102);                  /* the last of the first third */
    tile_put(0, 8, 101);                   /* the first of the second: patterns 0x800 on */
    tile_put(31, 15, 102);
    tile_put(0, 16, 101);                  /* the third */
    tile_put(31, 23, 102);                 /* the last cell: slot 767 */
    assertEqual(cell_is(0, 0, tile_a), 1);
    assertEqual(cell_is(31, 7, tile_b), 1);
    assertEqual(cell_is(0, 8, tile_a), 1);
    assertEqual(cell_is(31, 15, tile_b), 1);
    assertEqual(cell_is(0, 16, tile_a), 1);
    assertEqual(cell_is(31, 23, tile_b), 1);
    assertEqual(vram[PG + 0x800 + 0], tile_a[0]);      /* the second third's first pattern */
    assertEqual(vram[CT + 0x1000 + 0], tile_a[8]);     /* the third's first colours */
    assertEqual(changed(), 96);
}

static void test_the_same_tile_in_two_cells(void)
{
    use_mode(2);
    tile_art_table(table, 100, 3);
    tile_define(101, tile_a);
    tile_put(1, 1, 101);
    tile_put(2, 1, 101);
    assertEqual(cell_is(1, 1, tile_a), 1);
    assertEqual(cell_is(2, 1, tile_a), 1);
    assertEqual(changed(), 32);            /* a copy for each, not a shared pattern */
}

static void test_16bit_ids(void)
{
    use_mode(2);
    tile16_init(32, 24, shadow16);
    memset(vram, 0xEE, sizeof(vram));
    ldirvm_calls = 0;
    tile_art_table(table, 300, 3);         /* 300, 301, 302: past what a name could hold */
    tile_define(301, tile_a);
    tile_define(302, tile_b);
    tile16_put(4, 4, 301);
    tile16_put(5, 4, 302);
    assertEqual(cell_is(4, 4, tile_a), 1);
    assertEqual(cell_is(5, 4, tile_b), 1);
    tile16_put(6, 4, 301 - 256);           /* the low byte alone is not the tile */
    assertEqual(changed(), 32);
    assertEqual(ldirvm_calls, 4);
}

static void test_map(void)
{
    static const uint8_t ids[6] = { 101, 102, 101, 102, 255, 101 };

    use_mode(2);
    tile_art_table(table, 100, 3);
    tile_define(101, tile_a);
    tile_define(102, tile_b);
    tile_map(4, 6, 3, 2, ids, 3);
    assertEqual(cell_is(4, 6, tile_a), 1);
    assertEqual(cell_is(5, 6, tile_b), 1);
    assertEqual(cell_is(6, 6, tile_a), 1);
    assertEqual(cell_is(4, 7, tile_b), 1);
    assertEqual(cell_is(6, 7, tile_a), 1);
    assertEqual(ldirvm_calls, 10);         /* five cells, two uploads each; the 255 is left */
    assertEqual(changed(), 80);
}

static void test_define_uploads_nothing(void)
{
    use_mode(2);
    tile_art_table(table, 100, 4);
    tile_defineset(102, 2, two);           /* fills the table: the screen is not touched */
    assertEqual(ldirvm_calls, 0);
    assertEqual(changed(), 0);
    tile_put(1, 1, 103);
    assertEqual(cell_is(1, 1, &two[16]), 1);
}

static void test_the_table_can_be_rom(void)
{
    use_mode(2);
    tile_art_table((void *)two, 200, 2);   /* registered already filled in, never defined into */
    tile_put(1, 1, 200);
    tile_put(2, 1, 201);
    assertEqual(cell_is(1, 1, &two[0]), 1);
    assertEqual(cell_is(2, 1, &two[16]), 1);
}

static void test_outside_the_range_draws_nothing(void)
{
    use_mode(2);
    tile_art_table(table, 100, 3);
    tile_put(1, 1, 99);
    tile_put(2, 1, 103);
    assertEqual(changed(), 0);
    assertEqual(ldirvm_calls, 0);

    tile_art_table(table, 250, 10);        /* past 254 as an 8 bit id, and 0xFFFF is never an id */
    tile_define(250, tile_a);
    tile_put(3, 1, 250);
    assertEqual(cell_is(3, 1, tile_a), 1); /* but 250..259 is a fine range for 16 bit ids */
}

int main(int argc, char *argv[])
{
    suite_setup("tile_tms");
    suite_add_test(test_selection);
    suite_add_test(test_draw_copies_the_tile_into_the_cells_slot);
    suite_add_test(test_the_three_thirds);
    suite_add_test(test_the_same_tile_in_two_cells);
    suite_add_test(test_16bit_ids);
    suite_add_test(test_map);
    suite_add_test(test_define_uploads_nothing);
    suite_add_test(test_the_table_can_be_rom);
    suite_add_test(test_outside_the_range_draws_nothing);
    return suite_run();
}
