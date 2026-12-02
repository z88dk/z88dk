#include <stdint.h>
#include <string.h>
#include <tile.h>
#include "test.h"

/*
 * The X1 320 x 200 backend, and the SPC-1500's (which has the same planes behind its
 * ports: tile_spc1500 builds this source with its own backend), against the Lua model of the machine (lib/ticks/memory/x1.lua): three
 * 16 KB planes, blue, red and green, behind the I/O ports $4000-$FFFF. A cell is
 * 24 bytes, the eight pixel rows of blue, then of red, then of green (bit 7 the left
 * pixel); row y of the character row r is at (y mod 8) * $800 + r * 40 + the column
 * in each plane.
 */

#define COLS 40
#define ROWS 25
#define NPIC 64
#define FIRST 300

extern uint8_t vget(uint16_t port) __z88dk_fastcall;
extern void vput(uint16_t port, uint8_t value) __smallc;
extern void vclear(void);

static uint8_t shadow[COLS * ROWS];
static uint16_t shadow16[COLS * ROWS];
static uint8_t art[NPIC * 24];
static uint8_t font[8 * 4];                 /* characters 0 to 3 */
static uint8_t made[24];
static uint16_t seed = 1;

static uint8_t rnd(void)
{
    seed = seed * 25173u + 13849u;
    return seed >> 8;
}

static uint16_t port(uint8_t p, uint8_t line, uint8_t x, uint8_t y)
{
    return 0x4000 * (p + 1) + line * 0x800 + y * COLS + x;
}

/* 0 if the cell shows tile (24 bytes), or tile = 0 for a blank one; else 1 + 8 * plane + line of the first byte that is wrong */
static uint8_t cell_check(uint8_t x, uint8_t y, const uint8_t *tile)
{
    uint8_t p, line;

    for (p = 0; p < 3; ++p)
        for (line = 0; line < 8; ++line)
            if (vget(port(p, line, x, y)) != (tile ? tile[p * 8 + line] : 0))
                return 1 + 8 * p + line;
    return 0;
}

static void reset(void)
{
    uint16_t i;

    vclear();
    for (i = 0; i < sizeof(art); ++i)
        art[i] = rnd() | 1;                 /* never blank */
    for (i = 0; i < sizeof(font); ++i)
        font[i] = rnd();
    tile_init(COLS, ROWS, shadow);
    tile_art_table(art, FIRST, NPIC);
    tile_glyph_font(font);
}

static void test_caps(void)
{
    struct tile_caps *c;

    reset();
    c = tile_getcaps();
    assertEqual(c->level, TILE_COLOUR);
    assertEqual(c->format, TILE_FMT_PLANAR3);
    assertEqual(c->bytes, 24);
}

static void test_one_cell(void)
{
    reset();
    tile16_init(COLS, ROWS, shadow16);
    tile16_put(5, 7, FIRST + 3);
    assertEqual(cell_check(5, 7, art + 3 * 24), 0);
    assertEqual(cell_check(4, 7, 0), 0);
    assertEqual(cell_check(6, 7, 0), 0);
    assertEqual(cell_check(5, 6, 0), 0);
    assertEqual(cell_check(5, 8, 0), 0);
}

static void test_corners(void)
{
    reset();
    tile16_init(COLS, ROWS, shadow16);
    tile16_put(0, 0, FIRST);
    tile16_put(COLS - 1, 0, FIRST + 1);
    tile16_put(0, ROWS - 1, FIRST + 2);
    tile16_put(COLS - 1, ROWS - 1, FIRST + 63);
    assertEqual(cell_check(0, 0, art), 0);
    assertEqual(cell_check(COLS - 1, 0, art + 24), 0);
    assertEqual(cell_check(0, ROWS - 1, art + 48), 0);
    assertEqual(cell_check(COLS - 1, ROWS - 1, art + 63 * 24), 0);
}

/* the low byte of a cell's address carries into the plane's high byte: columns whose offset crosses $FF */
static void test_every_cell(void)
{
    uint8_t x, y;
    uint8_t bad = 0;

    reset();
    tile16_init(COLS, ROWS, shadow16);
    for (y = 0; y < ROWS; ++y)
        for (x = 0; x < COLS; ++x)
            tile16_put(x, y, FIRST + (x + y * 7) % NPIC);
    for (y = 0; y < ROWS; ++y)
        for (x = 0; x < COLS; ++x)
            if (cell_check(x, y, art + ((x + y * 7) % NPIC) * 24))
                ++bad;
    assertEqual(bad, 0);
}

static void test_a_map_of_runs(void)
{
    static const uint16_t m[12] = {
        FIRST + 1, FIRST + 2, FIRST + 3, FIRST + 4,
        FIRST + 5, FIRST + 5, FIRST + 6, FIRST + 7,
        FIRST + 8, FIRST + 9, FIRST + 10, FIRST + 11};
    uint8_t x, y;

    reset();
    tile16_init(COLS, ROWS, shadow16);
    tile16_map(10, 20, 4, 3, m, 4);
    for (y = 0; y < 3; ++y)
        for (x = 0; x < 4; ++x)
            assertEqual(cell_check(10 + x, 20 + y, art + (m[y * 4 + x] - FIRST) * 24), 0);
    assertEqual(cell_check(9, 20, 0), 0);
    assertEqual(cell_check(14, 22, 0), 0);
    assertEqual(cell_check(10, 23, 0), 0);
}

static void test_only_changed_cells_are_drawn(void)
{
    uint16_t m[4], m2[4];
    uint8_t i;

    reset();
    tile16_init(COLS, ROWS, shadow16);
    for (i = 0; i < 4; ++i)
        m[i] = m2[i] = FIRST + i;
    tile16_map(0, 0, 4, 1, m, 4);
    vput(port(1, 0, 3, 0), 0x5A);               /* mark cell 3, row 0, red */
    tile16_map(0, 0, 4, 1, m, 4);               /* nothing changed */
    assertEqual(vget(port(1, 0, 3, 0)), 0x5A);
    m2[1] = FIRST + 9;
    tile16_map(0, 0, 4, 1, m2, 4);              /* cell 1 changes */
    assertEqual(cell_check(1, 0, art + 9 * 24), 0);
    assertEqual(vget(port(1, 0, 3, 0)), 0x5A);  /* cell 3 was not redrawn */
}

static void test_unknown_ids_are_skipped(void)
{
    static const uint16_t m[5] = {FIRST, FIRST + 500, FIRST + 1, 3, FIRST + 2};

    reset();
    tile16_init(COLS, ROWS, shadow16);
    tile16_map(4, 2, 5, 1, m, 5);
    assertEqual(cell_check(4, 2, art), 0);
    assertEqual(cell_check(5, 2, 0), 0);        /* above the table */
    assertEqual(cell_check(6, 2, art + 24), 0);
    assertEqual(cell_check(7, 2, 0), 0);        /* below it */
    assertEqual(cell_check(8, 2, art + 48), 0);
}

static void test_8_bit_ids(void)
{
    uint8_t ids[3] = {200, 201, 202};

    reset();
    tile_art_table(art, 200, NPIC);
    tile_map(3, 3, 3, 1, ids, 3);
    assertEqual(cell_check(3, 3, art), 0);
    assertEqual(cell_check(5, 3, art + 48), 0);
    tile_put(9, 9, 207);
    assertEqual(cell_check(9, 9, art + 7 * 24), 0);
}

static void test_made_up_tiles(void)
{
    uint8_t i, n;

    reset();
    for (n = 0; n < 8; ++n) {
        for (i = 0; i < 24; ++i)
            made[i] = rnd();
        tile_draw_art(n * 5, n * 3, made);
        assertEqual(cell_check(n * 5, n * 3, made), 0);
    }
}

static void test_art_defined_later(void)
{
    uint8_t t[24];
    uint8_t i;

    reset();
    for (i = 0; i < 24; ++i)
        t[i] = i + 1;
    tile_define(FIRST + 4, t);
    tile16_init(COLS, ROWS, shadow16);
    tile16_put(2, 2, FIRST + 4);
    assertEqual(cell_check(2, 2, t), 0);
}

/* ink in bits 0-2, paper in bits 3-5, a plane for each colour bit */
static void test_glyphs_in_every_colour(void)
{
    uint8_t tile[24];
    uint8_t attr, p, l, g;

    reset();
    for (attr = 0; attr < 64; ++attr) {
        tile_glyph(attr % COLS, 24 - attr / COLS, attr & 3, attr);
        for (p = 0; p < 3; ++p)
            for (l = 0; l < 8; ++l) {
                g = font[(attr & 3) * 8 + l];
                tile[p * 8 + l] = ((attr >> p & 1) ? g : 0) | ((attr >> (p + 3) & 1) ? (uint8_t)~g : 0);
            }
        assertEqual(cell_check(attr % COLS, 24 - attr / COLS, tile), 0);
    }
}

static void test_glyphs_do_not_touch_the_shadow(void)
{
    reset();
    tile16_init(COLS, ROWS, shadow16);
    tile16_put(6, 6, FIRST);
    tile_glyph(6, 6, 1, 7);
    tile16_put(6, 6, FIRST);                    /* the cell is still the picture's, so this draws nothing */
    assertEqual(cell_check(6, 6, art) == 0, 0);
}

int main(int argc, char *argv[])
{
#ifdef SPC1500
    suite_setup("tile_spc1500");
#else
    suite_setup("tile_x1");
#endif
    suite_add_test(test_caps);
    suite_add_test(test_one_cell);
    suite_add_test(test_corners);
    suite_add_test(test_every_cell);
    suite_add_test(test_a_map_of_runs);
    suite_add_test(test_only_changed_cells_are_drawn);
    suite_add_test(test_unknown_ids_are_skipped);
    suite_add_test(test_8_bit_ids);
    suite_add_test(test_made_up_tiles);
    suite_add_test(test_art_defined_later);
    suite_add_test(test_glyphs_in_every_colour);
    suite_add_test(test_glyphs_do_not_touch_the_shadow);
    return suite_run();
}
