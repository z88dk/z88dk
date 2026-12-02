#include <stdint.h>
#include <string.h>
#include <tile.h>
#include "test.h"

/*
 * The PC-8001mkII 320 x 200 backend, against the Lua model of the machine
 * (lib/ticks/memory/pc8001.lua): port $5C pages the plane over $8000-$BFFF and $5F gives
 * the RAM back. A pixel is 2 bits (the pen, the left pixel in the top bits), a pixel row
 * is 80 bytes, a cell is 8 rows of 2 bytes at $8000 + y * 640 + x * 2, and a tile is
 * those 16 bytes as they are.
 */

#define COLS 40
#define ROWS 25
#define SCREEN 0x8000
#define NPIC 64
#define FIRST 300

extern int main_low(void);
extern uint8_t vget(uint16_t addr) __z88dk_fastcall;
extern void vput(uint16_t addr, uint8_t value) __smallc;
extern void vclear(void);
extern uint8_t peek(uint16_t addr) __z88dk_fastcall;
extern void poke(uint16_t addr, uint8_t value) __smallc;

static uint8_t shadow[COLS * ROWS];
static uint16_t shadow16[COLS * ROWS];
static uint8_t art[NPIC * 16];
static uint8_t font[8 * 4];                 /* characters 0 to 3 */
static uint8_t made[16];
static uint16_t seed = 1;

static uint8_t rnd(void)
{
    seed = seed * 25173u + 13849u;
    return seed >> 8;
}

static uint16_t addr(uint8_t x, uint8_t y, uint8_t line, uint8_t b)
{
    return SCREEN + y * 640 + line * 80 + x * 2 + b;
}

/* 0 if the cell shows the tile (16 bytes) or is blank (tile = 0); else 1 + 2 * line + byte of the first one that is wrong */
static uint8_t cell_check(uint8_t x, uint8_t y, const uint8_t *tile)
{
    uint8_t l, b;

    for (l = 0; l < 8; ++l)
        for (b = 0; b < 2; ++b)
            if (vget(addr(x, y, l, b)) != (tile ? tile[l * 2 + b] : 0))
                return 1 + 2 * l + b;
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
    assertEqual(c->format, TILE_FMT_CHUNKY2);
    assertEqual(c->bytes, 16);
}

static void test_one_cell(void)
{
    reset();
    tile16_init(COLS, ROWS, shadow16);
    tile16_put(5, 7, FIRST + 3);
    assertEqual(cell_check(5, 7, art + 3 * 16), 0);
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
    assertEqual(cell_check(COLS - 1, 0, art + 16), 0);
    assertEqual(cell_check(0, ROWS - 1, art + 32), 0);
    assertEqual(cell_check(COLS - 1, ROWS - 1, art + 63 * 16), 0);
}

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
            if (cell_check(x, y, art + ((x + y * 7) % NPIC) * 16))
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
            assertEqual(cell_check(10 + x, 20 + y, art + (m[y * 4 + x] - FIRST) * 16), 0);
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
    vput(addr(3, 0, 0, 0), 0x5A);               /* mark cell 3 */
    tile16_map(0, 0, 4, 1, m, 4);               /* nothing changed */
    assertEqual(vget(addr(3, 0, 0, 0)), 0x5A);
    m2[1] = FIRST + 9;
    tile16_map(0, 0, 4, 1, m2, 4);              /* cell 1 changes */
    assertEqual(cell_check(1, 0, art + 9 * 16), 0);
    assertEqual(vget(addr(3, 0, 0, 0)), 0x5A);  /* cell 3 was not redrawn */
}

static void test_unknown_ids_are_skipped(void)
{
    static const uint16_t m[5] = {FIRST, FIRST + 500, FIRST + 1, 3, FIRST + 2};

    reset();
    tile16_init(COLS, ROWS, shadow16);
    tile16_map(4, 2, 5, 1, m, 5);
    assertEqual(cell_check(4, 2, art), 0);
    assertEqual(cell_check(5, 2, 0), 0);        /* above the table */
    assertEqual(cell_check(6, 2, art + 16), 0);
    assertEqual(cell_check(7, 2, 0), 0);        /* below it */
    assertEqual(cell_check(8, 2, art + 32), 0);
}

static void test_8_bit_ids(void)
{
    uint8_t ids[3] = {200, 201, 202};

    reset();
    tile_art_table(art, 200, NPIC);
    tile_map(3, 3, 3, 1, ids, 3);
    assertEqual(cell_check(3, 3, art), 0);
    assertEqual(cell_check(5, 3, art + 32), 0);
    tile_put(9, 9, 207);
    assertEqual(cell_check(9, 9, art + 7 * 16), 0);
}

static void test_made_up_tiles(void)
{
    uint8_t i, n;

    reset();
    for (n = 0; n < 8; ++n) {
        for (i = 0; i < 16; ++i)
            made[i] = rnd();
        tile_draw_art(n * 5, n * 3, made);
        assertEqual(cell_check(n * 5, n * 3, made), 0);
    }
}

/* the art under the window ($8000 and up) is copied before the plane goes in */
static void test_art_above_the_window(void)
{
    uint8_t i;
    uint8_t bad = 0;

    reset();
    for (i = 0; i < 16; ++i)
        poke(0xC000 + i, rnd() | 1);
    tile_draw_art(7, 9, (void *)0xC000);
    for (i = 0; i < 8; ++i)
        if (vget(addr(7, 9, i, 0)) != peek(0xC000 + i * 2) || vget(addr(7, 9, i, 1)) != peek(0xC001 + i * 2))
            ++bad;
    assertEqual(bad, 0);
}

static void test_art_defined_later(void)
{
    uint8_t t[16];
    uint8_t i;

    reset();
    for (i = 0; i < 16; ++i)
        t[i] = i + 1;
    tile_define(FIRST + 4, t);
    tile16_init(COLS, ROWS, shadow16);
    tile16_put(2, 2, FIRST + 4);
    assertEqual(cell_check(2, 2, t), 0);
}

/* the ink pen in bits 0-1 of the attribute, the paper pen in bits 2-3: a pixel is the pen in its two bits */
static void test_glyphs_in_every_pen(void)
{
    uint8_t tile[16];
    uint8_t attr, l, b, p, g;

    reset();
    for (attr = 0; attr < 16; ++attr) {
        tile_glyph(attr, 24 - attr, attr & 3, attr);
        for (l = 0; l < 8; ++l) {
            g = font[(attr & 3) * 8 + l];
            for (b = 0; b < 2; ++b) {
                tile[l * 2 + b] = 0;
                for (p = 0; p < 4; ++p)
                    tile[l * 2 + b] |= ((g >> (7 - b * 4 - p) & 1) ? attr & 3 : attr >> 2) << (6 - 2 * p);
            }
        }
        assertEqual(cell_check(attr, 24 - attr, tile), 0);
    }
}

static void test_glyphs_do_not_touch_the_shadow(void)
{
    reset();
    tile16_init(COLS, ROWS, shadow16);
    tile16_put(6, 6, FIRST);
    tile_glyph(6, 6, 1, 7);
    tile16_put(6, 6, FIRST);                    /* the shadow still says the picture, so this draws nothing */
    assertEqual(cell_check(6, 6, art) != 0, 1);
}

static void test_ram_is_left_alone_and_paged_back(void)
{
    uint16_t i;
    uint16_t bad = 0;

    reset();
    memset((void *)0xA000, 0xA5, 0x2000);       /* the RAM under the screen */
    tile16_init(COLS, ROWS, shadow16);
    tile16_put(3, 3, FIRST + 1);
    tile_glyph(4, 4, 1, 7);
    for (i = 0; i < 0x2000; ++i)
        if (peek(0xA000 + i) != 0xA5)
            ++bad;
    assertEqual(bad, 0);
    poke(0x9000, 0x77);                         /* the plane is paged out */
    assertEqual(peek(0x9000), 0x77);
}

int run_all(void)
{
    suite_setup("tile_pc8001");
    suite_add_test(test_caps);
    suite_add_test(test_one_cell);
    suite_add_test(test_corners);
    suite_add_test(test_every_cell);
    suite_add_test(test_a_map_of_runs);
    suite_add_test(test_only_changed_cells_are_drawn);
    suite_add_test(test_unknown_ids_are_skipped);
    suite_add_test(test_8_bit_ids);
    suite_add_test(test_made_up_tiles);
    suite_add_test(test_art_above_the_window);
    suite_add_test(test_art_defined_later);
    suite_add_test(test_glyphs_in_every_pen);
    suite_add_test(test_glyphs_do_not_touch_the_shadow);
    suite_add_test(test_ram_is_left_alone_and_paged_back);
    return suite_run();
}

int main(int argc, char *argv[])
{
    return main_low();
}
