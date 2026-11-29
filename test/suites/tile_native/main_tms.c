/*
 * The two TMS9918 graphics II tile backends against a VRAM that is an array in
 * RAM. See mock_tms.asm.
 *
 * tile_init (8 bit ids) gets the tilemap: a draw is one write to the name table,
 * and tile_define uploads the tile to VRAM.
 * tile16_init (16 bit ids) gets the pattern copy: a draw copies the tile's 8
 * pattern rows and 8 colour rows into the cell's own pattern slot, 8 * (y * 32 +
 * x) in the pattern generator and in the colour table, as the console does, and
 * the name table is not touched.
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
extern uint8_t  vpoke_calls, setwrt_calls;
extern uint16_t spec_funcs[3];         /* the console's clear, print and scroll */
extern uint8_t  tms_attribute;
extern uint16_t font32_ptr;

#define MODE1_CLS    0x1111            /* mock_tms.asm's mode 1 console */
#define MODE1_PRINTC 0x2222
#define MODE1_SCROLL 0x3333
#define G2_MARK      0x5555            /* what the console has before: graphics II's, say */

static uint8_t font[96 * 8];           /* the console font, characters 32 to 127 */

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

static void set_mode(uint8_t m)
{
    uint16_t i;

    for (i = 0; i < 96 * 8; ++i)
        font[i] = (uint8_t)((i * 7 + 3) & 0x7F);       /* never the 0xEE that means "not written" */
    font32_ptr = (uint16_t)font;
    tms_attribute = 0xF1;
    spec_funcs[0] = spec_funcs[1] = spec_funcs[2] = G2_MARK;
    _tms9918_screen_mode = m;
    _tms9918_pattern_name = NAME;          /* graphics II's tables, as the console sets them */
    _tms9918_pattern_generator = PG;
    _tms9918_colour_table = CT;
}

static void clear_vram(void)
{
    memset(vram, 0xEE, sizeof(vram));      /* a mark, to see what is written */
    vpoke_calls = setwrt_calls = 0;
}

/* the tilemap: tile_init */
static void use_map(uint8_t m)
{
    set_mode(m);
    tile_init(32, 24, shadow);
    clear_vram();
}

/* the pattern copy: tile16_init */
static void use_copy(uint8_t m)
{
    set_mode(m);
    tile16_init(32, 24, shadow16);
    clear_vram();
}

static uint16_t changed(void)
{
    uint16_t i, n = 0;

    for (i = 0; i < VRAM_BYTES; ++i)
        if (vram[i] != 0xEE)
            ++n;
    return n;
}

/* the cell's own pattern slot, as the pattern copy leaves it */
static int cell_is(uint8_t x, uint8_t y, const uint8_t *t)
{
    uint16_t slot = ((uint16_t)y * 32 + x) * 8;
    uint8_t r;

    for (r = 0; r < 8; ++r)
        if (vram[PG + slot + r] != t[r] || vram[CT + slot + r] != t[8 + r])
            return 0;
    return 1;
}

/* a tile as the tilemap's define leaves it: in all three banks */
static int tile_in_all_banks(uint8_t id, const uint8_t *t)
{
    uint8_t bank, r;

    for (bank = 0; bank < 3; ++bank)
        for (r = 0; r < 8; ++r)
            if (vram[PG + bank * 0x800 + id * 8 + r] != t[r] ||
                vram[CT + bank * 0x800 + id * 8 + r] != t[8 + r])
                return 0;
    return 1;
}

static void test_selection(void)
{
    struct tile_caps *c;

    use_map(2);
    c = tile_getcaps();
    assertEqual(c->level, TILE_ATTR_ROWS);
    assertEqual(c->format, TILE_FMT_1BPP_ROWCOL);
    assertEqual(c->bytes, 16);
    use_copy(2);
    assertEqual(tile_getcaps()->format, TILE_FMT_1BPP_ROWCOL);

    use_map(1);                            /* graphics 1: the generic console backend, either way */
    assertEqual(tile_getcaps()->format, TILE_FMT_1BPP);
    use_copy(1);
    assertEqual(tile_getcaps()->format, TILE_FMT_1BPP);
    use_map(0);
    assertEqual(tile_getcaps()->format, TILE_FMT_1BPP);
}

static void test_the_front_ends_get_different_backends(void)
{
    use_map(2);
    tile_art_table(table, 100, 3);
    tile_put(5, 10, 101);
    assertEqual(vram[NAME + 10 * 32 + 5], 101);    /* tile_init: a name */
    assertEqual(changed(), 1);

    use_copy(2);
    tile_art_table(table, 100, 3);
    tile_define(101, tile_a);
    tile16_put(5, 10, 101);
    assertEqual(vram[NAME + 10 * 32 + 5], 0xEE);   /* tile16_init: the name table is left alone */
    assertEqual(cell_is(5, 10, tile_a), 1);
}

/* ---- the tilemap (tile_init) */

static void test_map_console_prints_through_the_name_table(void)
{
    uint16_t c;
    uint8_t bank, r;

    set_mode(2);
    memset(vram, 0xEE, sizeof(vram));
    tile_init(32, 24, shadow);
    assertEqual(spec_funcs[0], MODE1_CLS);         /* the mode 1 console, on graphics II */
    assertEqual(spec_funcs[1], MODE1_PRINTC);
    assertEqual(spec_funcs[2], MODE1_SCROLL);
    for (c = 32; c < 128; ++c)                     /* the font, as tiles, in all three banks */
        for (bank = 0; bank < 3; ++bank)
            for (r = 0; r < 8; ++r) {
                assertEqual(vram[PG + bank * 0x800 + c * 8 + r], font[(c - 32) * 8 + r]);
                assertEqual(vram[CT + bank * 0x800 + c * 8 + r], 0xF1);
            }
    assertEqual(changed(), 96 * 3 * 16);           /* and nothing else */
    assertEqual(vram[PG + 31 * 8], 0xEE);          /* below the font */
    assertEqual(vram[PG + 128 * 8], 0xEE);         /* and above it: the UDGs are the program's tiles */
    assertEqual(vram[NAME], 0xEE);                 /* the name table is not touched */
}

static void test_map_console_takes_the_colour_of_the_moment(void)
{
    set_mode(2);
    tms_attribute = 0x4A;
    memset(vram, 0xEE, sizeof(vram));
    tile_init(32, 24, shadow);
    assertEqual(vram[CT + 0x800 + 65 * 8 + 3], 0x4A);
    tms_attribute = 0x11;                          /* a colour set afterwards changes nothing */
    assertEqual(vram[CT + 0x800 + 65 * 8 + 3], 0x4A);
}

static void test_copy_and_the_other_modes_leave_the_console_alone(void)
{
    set_mode(2);
    memset(vram, 0xEE, sizeof(vram));
    tile16_init(32, 24, shadow16);                 /* the copy shares the screen with graphics II's console */
    assertEqual(spec_funcs[0], G2_MARK);
    assertEqual(spec_funcs[1], G2_MARK);
    assertEqual(changed(), 0);

    set_mode(1);
    memset(vram, 0xEE, sizeof(vram));
    tile_init(32, 24, shadow);                     /* graphics 1 has a console of its own */
    assertEqual(spec_funcs[1], G2_MARK);
    assertEqual(changed(), 0);
}

static void test_map_draw_is_a_name_table_write(void)
{
    use_map(2);
    tile_art_table(0, 100, 3);
    tile_put(5, 10, 101);
    assertEqual(vram[NAME + 10 * 32 + 5], 101);
    assertEqual(vpoke_calls, 1);
    assertEqual(setwrt_calls, 0);          /* no upload */
    assertEqual(changed(), 1);             /* nothing else in VRAM was touched */

    tile_put(5, 10, 101);                  /* the diff is the engine's */
    assertEqual(vpoke_calls, 1);

    tile_put(0, 0, 7);
    tile_put(31, 23, 250);
    assertEqual(vram[NAME + 0], 7);
    assertEqual(vram[NAME + 23 * 32 + 31], 250);
    assertEqual(changed(), 3);
}

static void test_map_map(void)
{
    static const uint8_t ids[6] = { 11, 12, 11, 12, 255, 11 };

    use_map(2);
    tile_map(4, 6, 3, 2, ids, 3);
    assertEqual(vram[NAME + 6 * 32 + 4], 11);
    assertEqual(vram[NAME + 6 * 32 + 5], 12);
    assertEqual(vram[NAME + 6 * 32 + 6], 11);
    assertEqual(vram[NAME + 7 * 32 + 4], 12);
    assertEqual(vram[NAME + 7 * 32 + 5], 0xEE);   /* the 255 */
    assertEqual(vram[NAME + 7 * 32 + 6], 11);
    assertEqual(vpoke_calls, 5);
}

static void test_map_define_uploads_to_all_three_banks(void)
{
    use_map(2);
    tile_art_table(0, 100, 3);
    tile_define(101, tile_a);
    assertEqual(setwrt_calls, 6);          /* patterns and colours, three banks each */
    assertEqual(tile_in_all_banks(101, tile_a), 1);
    assertEqual(changed(), 48);            /* and nothing else */
}

static void test_map_defineset(void)
{
    use_map(2);
    tile_art_table(0, 100, 4);
    tile_defineset(102, 2, two);
    assertEqual(setwrt_calls, 12);
    assertEqual(tile_in_all_banks(102, two), 1);
    assertEqual(tile_in_all_banks(103, &two[16]), 1);
    assertEqual(changed(), 96);
}

static void test_map_define_outside_the_range_is_ignored(void)
{
    use_map(2);
    tile_art_table(0, 100, 3);             /* 100, 101, 102 */
    tile_define(99, tile_a);
    tile_define(103, tile_a);
    tile_defineset(102, 2, two);           /* runs past the end */
    assertEqual(changed(), 0);
    assertEqual(setwrt_calls, 0);

    tile_art_table(0, 250, 10);            /* past 254: a name is 8 bits, nothing registered */
    tile_define(250, tile_a);
    tile_art_table(0, 300, 2);             /* not a name at all */
    tile_define(300, tile_a);
    assertEqual(changed(), 0);
}

/* ---- the pattern copy (tile16_init) */

static void test_copy_draw_copies_the_tile_into_the_cells_slot(void)
{
    use_copy(2);
    tile_art_table(table, 100, 3);
    tile_define(101, tile_a);
    tile16_put(5, 10, 101);
    assertEqual(cell_is(5, 10, tile_a), 1);
    assertEqual(setwrt_calls, 2);          /* the pattern's address, then the colours' */
    assertEqual(changed(), 16);            /* nothing else in VRAM, and not the name table */
    assertEqual(vram[NAME + 10 * 32 + 5], 0xEE);

    tile16_put(5, 10, 101);                /* the diff is the engine's */
    assertEqual(setwrt_calls, 2);
}

static void test_copy_the_three_thirds(void)
{
    use_copy(2);
    tile_art_table(table, 100, 3);
    tile_define(101, tile_a);
    tile_define(102, tile_b);
    tile16_put(0, 0, 101);                 /* the first cell */
    tile16_put(31, 7, 102);                /* the last of the first third */
    tile16_put(0, 8, 101);                 /* the first of the second: patterns 0x800 on */
    tile16_put(31, 15, 102);
    tile16_put(0, 16, 101);                /* the third */
    tile16_put(31, 23, 102);               /* the last cell: slot 767 */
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

static void test_copy_the_same_tile_in_two_cells(void)
{
    use_copy(2);
    tile_art_table(table, 100, 3);
    tile_define(101, tile_a);
    tile16_put(1, 1, 101);
    tile16_put(2, 1, 101);
    assertEqual(cell_is(1, 1, tile_a), 1);
    assertEqual(cell_is(2, 1, tile_a), 1);
    assertEqual(changed(), 32);            /* a copy for each, not a shared pattern */
}

static void test_copy_16bit_ids(void)
{
    use_copy(2);
    tile_art_table(table, 300, 3);         /* 300, 301, 302: past what a name could hold */
    tile_define(301, tile_a);
    tile_define(302, tile_b);
    tile16_put(4, 4, 301);
    tile16_put(5, 4, 302);
    assertEqual(cell_is(4, 4, tile_a), 1);
    assertEqual(cell_is(5, 4, tile_b), 1);
    tile16_put(6, 4, 301 - 256);           /* the low byte alone is not the tile */
    assertEqual(changed(), 32);
    assertEqual(setwrt_calls, 4);
}

static void test_copy_define_uploads_nothing(void)
{
    use_copy(2);
    tile_art_table(table, 100, 4);
    tile_defineset(102, 2, two);           /* fills the table: the screen is not touched */
    assertEqual(setwrt_calls, 0);
    assertEqual(changed(), 0);
    tile16_put(1, 1, 103);
    assertEqual(cell_is(1, 1, &two[16]), 1);
}

static void test_copy_the_table_can_be_rom(void)
{
    use_copy(2);
    tile_art_table((void *)two, 200, 2);   /* registered already filled in, never defined into */
    tile16_put(1, 1, 200);
    tile16_put(2, 1, 201);
    assertEqual(cell_is(1, 1, &two[0]), 1);
    assertEqual(cell_is(2, 1, &two[16]), 1);
}

static void test_copy_outside_the_range_draws_nothing(void)
{
    use_copy(2);
    tile_art_table(table, 100, 3);
    tile16_put(1, 1, 99);
    tile16_put(2, 1, 103);
    assertEqual(changed(), 0);
    assertEqual(setwrt_calls, 0);

    tile_art_table(table, 0xFFFE, 2);      /* runs past 0xFFFF: nothing registered */
    tile16_put(3, 1, 0xFFFE);
    assertEqual(changed(), 0);
}

int main(int argc, char *argv[])
{
    suite_setup("tile_tms");
    suite_add_test(test_selection);
    suite_add_test(test_the_front_ends_get_different_backends);
    suite_add_test(test_map_console_prints_through_the_name_table);
    suite_add_test(test_map_console_takes_the_colour_of_the_moment);
    suite_add_test(test_copy_and_the_other_modes_leave_the_console_alone);
    suite_add_test(test_map_draw_is_a_name_table_write);
    suite_add_test(test_map_map);
    suite_add_test(test_map_define_uploads_to_all_three_banks);
    suite_add_test(test_map_defineset);
    suite_add_test(test_map_define_outside_the_range_is_ignored);
    suite_add_test(test_copy_draw_copies_the_tile_into_the_cells_slot);
    suite_add_test(test_copy_the_three_thirds);
    suite_add_test(test_copy_the_same_tile_in_two_cells);
    suite_add_test(test_copy_16bit_ids);
    suite_add_test(test_copy_define_uploads_nothing);
    suite_add_test(test_copy_the_table_can_be_rom);
    suite_add_test(test_copy_outside_the_range_draws_nothing);
    return suite_run();
}
