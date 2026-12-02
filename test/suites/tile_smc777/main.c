#include <stdint.h>
#include <string.h>
#include <tile.h>
#include "test.h"

/*
 * The SMC-777 320 x 200 backend, against the Lua model of the machine
 * (lib/ticks/memory/smc777.lua): 32 KB of graphics RAM behind the I/O ports, 4 bits a
 * pixel (the left pixel in the high nibble), 160 bytes a pixel row. A cell is 32 bytes,
 * eight lines of four; line l of the character row r is at l * $1000 + r * 160 + x * 4.
 * The machine's colour in a nibble is blue 1, green 2, red 4.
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
static uint8_t art[NPIC * 32];
static uint8_t font[8 * 4];                 /* characters 0 to 3 */
static uint8_t made[32];
static uint16_t seed = 1;

static uint8_t rnd(void)
{
    seed = seed * 25173u + 13849u;
    return seed >> 8;
}

/* the port address of byte b of line l of the cell: C has bit 7 set and the high byte, B the low byte */
static uint16_t port(uint8_t l, uint8_t x, uint8_t y, uint8_t b)
{
    uint16_t off = l * 0x1000 + y * 160 + x * 4 + b;

    return 0x80 | (off >> 8) | ((off & 255) << 8);
}

/* 0 if the cell shows tile (32 bytes), or tile = 0 for a blank one; else 1 + 4 * line + byte of the first one that is wrong */
static uint8_t cell_check(uint8_t x, uint8_t y, const uint8_t *tile)
{
    uint8_t l, b;

    for (l = 0; l < 8; ++l)
        for (b = 0; b < 4; ++b)
            if (vget(port(l, x, y, b)) != (tile ? tile[l * 4 + b] : 0))
                return 1 + 4 * l + b;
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
    assertEqual(c->format, TILE_FMT_CHUNKY4);
    assertEqual(c->bytes, 32);
}

static void test_one_cell(void)
{
    reset();
    tile16_init(COLS, ROWS, shadow16);
    tile16_put(5, 7, FIRST + 3);
    assertEqual(cell_check(5, 7, art + 3 * 32), 0);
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
    assertEqual(cell_check(COLS - 1, 0, art + 32), 0);
    assertEqual(cell_check(0, ROWS - 1, art + 64), 0);
    assertEqual(cell_check(COLS - 1, ROWS - 1, art + 63 * 32), 0);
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
            if (cell_check(x, y, art + ((x + y * 7) % NPIC) * 32))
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
            assertEqual(cell_check(10 + x, 20 + y, art + (m[y * 4 + x] - FIRST) * 32), 0);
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
    vput(port(0, 3, 0, 0), 0x5A);               /* mark cell 3 */
    tile16_map(0, 0, 4, 1, m, 4);               /* nothing changed */
    assertEqual(vget(port(0, 3, 0, 0)), 0x5A);
    m2[1] = FIRST + 9;
    tile16_map(0, 0, 4, 1, m2, 4);              /* cell 1 changes */
    assertEqual(cell_check(1, 0, art + 9 * 32), 0);
    assertEqual(vget(port(0, 3, 0, 0)), 0x5A);  /* cell 3 was not redrawn */
}

static void test_unknown_ids_are_skipped(void)
{
    static const uint16_t m[5] = {FIRST, FIRST + 500, FIRST + 1, 3, FIRST + 2};

    reset();
    tile16_init(COLS, ROWS, shadow16);
    tile16_map(4, 2, 5, 1, m, 5);
    assertEqual(cell_check(4, 2, art), 0);
    assertEqual(cell_check(5, 2, 0), 0);        /* above the table */
    assertEqual(cell_check(6, 2, art + 32), 0);
    assertEqual(cell_check(7, 2, 0), 0);        /* below it */
    assertEqual(cell_check(8, 2, art + 64), 0);
}

static void test_8_bit_ids(void)
{
    uint8_t ids[3] = {200, 201, 202};

    reset();
    tile_art_table(art, 200, NPIC);
    tile_map(3, 3, 3, 1, ids, 3);
    assertEqual(cell_check(3, 3, art), 0);
    assertEqual(cell_check(5, 3, art + 64), 0);
    tile_put(9, 9, 207);
    assertEqual(cell_check(9, 9, art + 7 * 32), 0);
}

static void test_made_up_tiles(void)
{
    uint8_t i, n;

    reset();
    for (n = 0; n < 8; ++n) {
        for (i = 0; i < 32; ++i)
            made[i] = rnd();
        tile_draw_art(n * 5, n * 3, made);
        assertEqual(cell_check(n * 5, n * 3, made), 0);
    }
}

static void test_art_defined_later(void)
{
    uint8_t t[32];
    uint8_t i;

    reset();
    for (i = 0; i < 32; ++i)
        t[i] = i + 1;
    tile_define(FIRST + 4, t);
    tile16_init(COLS, ROWS, shadow16);
    tile16_put(2, 2, FIRST + 4);
    assertEqual(cell_check(2, 2, t), 0);
}

/* ink in bits 0-2, paper in bits 3-5 (blue 1, red 2, green 4), the machine's nibble has red and green the other way round */
static void test_glyphs_in_every_colour(void)
{
    static const uint8_t hw[8] = {0, 1, 4, 5, 2, 3, 6, 7};
    uint8_t tile[32];
    uint8_t attr, l, pair, g, ink, paper;

    reset();
    for (attr = 0; attr < 64; ++attr) {
        tile_glyph(attr % COLS, 24 - attr / COLS, attr & 3, attr);
        ink = hw[attr & 7];
        paper = hw[attr >> 3 & 7];
        for (l = 0; l < 8; ++l) {
            g = font[(attr & 3) * 8 + l];
            for (pair = 0; pair < 4; ++pair)
                tile[l * 4 + pair] = ((g >> (7 - 2 * pair) & 1 ? ink : paper) << 4) | (g >> (6 - 2 * pair) & 1 ? ink : paper);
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
    suite_setup("tile_smc777");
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
