#include <stdint.h>
#include <string.h>
#include <tile.h>
#include "test.h"

/*
 * The Pasopia 7 planes backend, against the Lua model of the machine: port $3C bit 2
 * maps the video planes over $8000-$BFFF and the plane register ($0C: $11 blue, $22
 * red, $44 green) chooses the one that is read or written. A cell is 8 contiguous
 * bytes in each plane at (y * 40 + x) * 8; a tile is 24 bytes, a plane after another,
 * copied as it is.
 */

#define COLS 40
#define ROWS 25
#define FIRST  128

static const uint8_t PLREG[3] = {0x11, 0x22, 0x44};

extern uint8_t mock_mode;
extern uint8_t peek(uint16_t addr) __z88dk_fastcall;
extern void poke(uint16_t addr, uint8_t value) __smallc;
extern void vread(uint8_t plane_reg, uint16_t offset, void *to, uint16_t n) __smallc;
extern void vset(uint8_t plane_reg, uint16_t offset, uint8_t value) __smallc;
extern void vclear(void);
extern uint8_t vattr(uint16_t offset) __z88dk_fastcall;
extern void ram_mode(void);

static void plane_get(uint8_t plane, uint16_t from, void *to, uint16_t n)
{
    vread(PLREG[plane], from, to, n);
}

static void plane_set(uint8_t plane, uint16_t addr, uint8_t value)
{
    vset(PLREG[plane], addr, value);
}

static uint8_t shadow[COLS * ROWS];
static uint16_t shadow16[COLS * ROWS];
static uint8_t art[80 * 24];                /* ids FIRST..FIRST+31 are registered; the rest is bait, never blank */

/* 0 if the cell shows the tile (24 bytes) or is blank (tile = 0); else 1 + 16 * plane + row */
static uint8_t cell_check(uint8_t x, uint8_t y, const uint8_t *tile)
{
    uint8_t p, r, v;

    for (p = 0; p < 3; ++p)
        for (r = 0; r < 8; ++r) {
            plane_get(p, (y * 40 + x) * 8 + r, &v, 1);
            if (v != (tile ? tile[p * 8 + r] : 0))
                return 1 + 16 * p + r;
        }
    return 0;
}

static void reset(void)
{
    uint16_t i;

    ram_mode();
    vclear();
    mock_mode = 2;
    for (i = 0; i < sizeof(art); ++i)
        art[i] = (uint8_t)i | 0x81;
    for (i = 0; i < 32 * 24; ++i)
        art[i] = (uint8_t)i;                /* every value, three times over */
    tile_init(COLS, ROWS, shadow);
    tile_art_table(art, FIRST, 32);
}

static void test_caps(void)
{
    struct tile_caps *c;

    reset();
    c = tile_getcaps();
    assertEqual(c->level, TILE_COLOUR);
    assertEqual(c->format, TILE_FMT_PLANAR3);
    assertEqual(c->bytes, 24);
    assertEqual(c->flags, TILE_FLAG_VRAM_ART);      /* the art can be kept in the video RAM */
}

static void test_other_modes_keep_the_console(void)
{
    mock_mode = 0;
    tile_init(COLS, ROWS, shadow);
    assertEqual(tile_getcaps()->format, TILE_FMT_1BPP);
    mock_mode = 2;
    tile_init(COLS, ROWS, shadow);
    assertEqual(tile_getcaps()->format, TILE_FMT_PLANAR3);
}

static void test_one_cell(void)
{
    reset();
    tile_put(5, 7, FIRST + 3);
    assertEqual(cell_check(5, 7, art + 3 * 24), 0);
    assertEqual(cell_check(4, 7, 0), 0);
    assertEqual(cell_check(6, 7, 0), 0);
    assertEqual(cell_check(5, 6, 0), 0);
    assertEqual(cell_check(5, 8, 0), 0);
}

static void test_corners(void)
{
    reset();
    tile_put(0, 0, FIRST);
    tile_put(COLS - 1, 0, FIRST + 1);
    tile_put(0, ROWS - 1, FIRST + 2);
    tile_put(COLS - 1, ROWS - 1, FIRST + 31);
    assertEqual(cell_check(0, 0, art), 0);
    assertEqual(cell_check(COLS - 1, 0, art + 24), 0);
    assertEqual(cell_check(0, ROWS - 1, art + 48), 0);
    assertEqual(cell_check(COLS - 1, ROWS - 1, art + 31 * 24), 0);
}

static void test_every_art_byte(void)
{
    uint8_t ids[32];
    uint8_t i;

    reset();
    for (i = 0; i < 32; ++i)
        ids[i] = FIRST + i;
    tile_map(0, 3, 32, 1, ids, 32);
    for (i = 0; i < 32; ++i)
        assertEqual(cell_check(i, 3, art + i * 24), 0);
}

static void test_planes_are_colour_bits(void)
{
    uint8_t tile[24];
    uint8_t v, expect;
    uint8_t p, q;

    reset();
    for (p = 0; p < 3; ++p) {
        memset(tile, 0, sizeof(tile));
        memset(tile + p * 8, 0xA5, 8);       /* only plane p has anything */
        tile_define(FIRST, tile);
        tile_invalidate();
        tile_put(1, 1, FIRST);
        for (q = 0; q < 3; ++q) {
            plane_get(q, (1 * 40 + 1) * 8, &v, 1);
            expect = (q == p) ? 0xA5 : 0;
            assertEqual(v, expect);
        }
    }
}

static void test_a_map_of_runs(void)
{
    static const uint8_t m[12] = {
        FIRST + 1, FIRST + 2, FIRST + 3, FIRST + 4,
        FIRST + 5, FIRST + 5, FIRST + 6, FIRST + 7,
        FIRST + 8, FIRST + 9, FIRST + 10, FIRST + 11};
    uint8_t x, y;

    reset();
    tile_map(10, 20, 4, 3, m, 4);
    for (y = 0; y < 3; ++y)
        for (x = 0; x < 4; ++x)
            assertEqual(cell_check(10 + x, 20 + y, art + (m[y * 4 + x] - FIRST) * 24), 0);
    assertEqual(cell_check(9, 20, 0), 0);
    assertEqual(cell_check(14, 22, 0), 0);
    assertEqual(cell_check(10, 23, 0), 0);
}

static void test_only_changed_cells_are_drawn(void)
{
    static const uint8_t m[4] = {FIRST, FIRST + 1, FIRST + 2, FIRST + 3};
    uint8_t m2[4];

    reset();
    tile_map(0, 0, 4, 1, m, 4);
    plane_set(1, 1 * 8, 0x5A);                       /* mark cell 1, row 0, red */
    plane_set(1, 3 * 8, 0x5A);                       /* and cell 3 */
    tile_map(0, 0, 4, 1, m, 4);                      /* nothing changed */
    plane_get(1, 1 * 8, m2, 1);
    assertEqual(m2[0], 0x5A);
    m2[0] = m[0]; m2[1] = FIRST + 9; m2[2] = m[2]; m2[3] = m[3];
    tile_map(0, 0, 4, 1, m2, 4);                     /* cell 1 changes */
    assertEqual(cell_check(1, 0, art + 9 * 24), 0);
    plane_get(1, 3 * 8, m2, 1);
    assertEqual(m2[0], 0x5A);                        /* cell 3 was not redrawn */
}

static void test_unknown_ids_are_skipped(void)
{
    static const uint8_t m[5] = {FIRST, 200, FIRST + 1, 3, FIRST + 2};

    reset();
    tile_map(4, 2, 5, 1, m, 5);
    assertEqual(cell_check(4, 2, art), 0);
    assertEqual(cell_check(5, 2, 0), 0);
    assertEqual(cell_check(6, 2, art + 24), 0);
    assertEqual(cell_check(7, 2, 0), 0);
    assertEqual(cell_check(8, 2, art + 48), 0);
}

static void test_ram_is_left_alone_and_paged_back(void)
{
    uint8_t ids[32];
    uint16_t i;
    uint16_t bad = 0;

    reset();
    memset((void *)0x8000, 0xA5, 0x4000);            /* the RAM under the window */
    for (i = 0; i < 32; ++i)
        ids[i] = FIRST + i;
    tile_map(0, 0, 32, 1, ids, 32);
    tile_put(33, 4, FIRST + 3);
    for (i = 0; i < 0x4000; ++i)
        if (peek(0x8000 + i) != 0xA5)
            ++bad;
    assertEqual(bad, 0);
    poke(0x9000, 0x77);                              /* the window is closed */
    assertEqual(peek(0x9000), 0x77);
}

static void test_art_defined_later(void)
{
    static const uint8_t t[24] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16,
                                  17, 18, 19, 20, 21, 22, 23, 24};

    reset();
    tile_define(FIRST + 4, t);
    tile_put(2, 2, FIRST + 4);
    assertEqual(cell_check(2, 2, t), 0);
}

static void test16_runs(void)
{
    static uint16_t ids[3] = {400, 401, 402};
    uint8_t i;

    reset();
    tile16_init(COLS, ROWS, shadow16);
    tile_art_table(art, 400, 32);
    tile16_map(7, 9, 3, 1, ids, 3);
    for (i = 0; i < 3; ++i)
        assertEqual(cell_check(7 + i, 9, art + i * 24), 0);
    tile16_put(1, 1, 410);
    assertEqual(cell_check(1, 1, art + 10 * 24), 0);
}

static void test_the_scan_lines_are_dot_mode(void)
{
    uint8_t r, bad = 0, other = 0;

    reset();
    tile_put(6, 3, FIRST + 1);
    for (r = 0; r < 8; ++r) {
        if ((vattr((3 * 40 + 6) * 8 + r) & 8) == 0)  /* the attribute that says the planes are pixels */
            ++bad;
        if ((vattr((3 * 40 + 7) * 8 + r) & 8) != 0)  /* the cell next to it was not drawn */
            ++other;
    }
    assertEqual(bad, 0);
    assertEqual(other, 0);
}

static void test_origin_works(void)
{
    reset();
    tile_set_origin(4, 6);
    tile_put(1, 1, FIRST);
    assertEqual(cell_check(5, 7, art), 0);
}

int main(int argc, char *argv[])
{
    suite_setup("tile_pasopia7");
    suite_add_test(test_caps);
    suite_add_test(test_other_modes_keep_the_console);
    suite_add_test(test_one_cell);
    suite_add_test(test_corners);
    suite_add_test(test_every_art_byte);
    suite_add_test(test_planes_are_colour_bits);
    suite_add_test(test_a_map_of_runs);
    suite_add_test(test_only_changed_cells_are_drawn);
    suite_add_test(test_unknown_ids_are_skipped);
    suite_add_test(test_ram_is_left_alone_and_paged_back);
    suite_add_test(test_art_defined_later);
    suite_add_test(test16_runs);
    suite_add_test(test_the_scan_lines_are_dot_mode);
    suite_add_test(test_origin_works);
    return suite_run();
}
