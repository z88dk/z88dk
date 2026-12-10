#include <stdint.h>
#include <string.h>
#include <tile.h>
#include "test.h"

/*
 * The Multi 8 planes backend, against the Lua model of the machine: port $2A
 * pages the blue, red and green planes over $8000-$BFFF, and a read there
 * returns what the selected planes hold. A cell is 2 bytes by 8 rows, 80 bytes
 * a row, at $8000 + y * 640 + x * 2, each art pixel drawn twice across.
 */

#define COLS 40
#define ROWS 25
#define SCREEN 0x8000
#define IDLE   0x2F
#define FIRST  128

extern uint8_t mock_mode;
extern void port2a(uint8_t value) __z88dk_fastcall;
extern uint8_t peek(uint16_t addr) __z88dk_fastcall;
extern void poke(uint16_t addr, uint8_t value) __smallc;
extern void plane_get(uint8_t port, uint16_t from, void *to, uint16_t n) __smallc;
extern void plane_set(uint8_t port, uint16_t addr, uint8_t value) __smallc;
extern void plane_clear(void);

static uint8_t shadow[COLS * ROWS];
static uint16_t shadow16[COLS * ROWS];
static uint8_t art[40 * 24];                /* ids FIRST..FIRST+31 are registered; the rest is bait */

/* the port that shows only plane p (colour bit p, active low) */
static uint8_t plane_port(uint8_t p)
{
    return 0x18 | (7 & ~(1 << p));
}

static uint8_t dbl(uint8_t nibble)
{
    uint8_t r = 0, i;

    for (i = 0; i < 4; ++i)
        if (nibble & (8 >> i))
            r |= 3 << (6 - 2 * i);
    return r;
}

/*
 * 0 if the cell shows tile (24 bytes of art, doubled across), or tile = 0 for
 * a blank one; else 1 + 16 * plane + row of the first byte that is wrong
 */
static uint8_t cell_check(uint8_t x, uint8_t y, const uint8_t *tile)
{
    uint8_t buf[2];
    uint8_t p, r, a;

    for (p = 0; p < 3; ++p)
        for (r = 0; r < 8; ++r) {
            plane_get(plane_port(p), SCREEN + y * 640 + x * 2 + r * 80, buf, 2);
            a = tile ? tile[p * 8 + r] : 0;
            if (buf[0] != dbl(a >> 4) || buf[1] != dbl(a & 15))
                return 1 + 16 * p + r;
        }
    return 0;
}

static void fill_art(void)
{
    uint16_t i;

    for (i = 0; i < sizeof(art); ++i)
        art[i] = (uint8_t)i | 0x81;          /* 960 bytes, never blank; the first 768 hold... */
    for (i = 0; i < 32 * 24; ++i)
        art[i] = (uint8_t)i;                /* ...every value, three times over */
}

static void reset(void)
{
    plane_clear();
    port2a(IDLE);
    mock_mode = 2;
    fill_art();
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
    assertEqual(c->flags, TILE_FLAG_X2);
}

static void test_other_modes_keep_the_console(void)
{
    mock_mode = 0;                          /* a text mode */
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
    assertEqual(cell_check(4, 7, 0), 0);    /* the neighbours are untouched */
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

static void test_every_art_byte_doubles(void)
{
    uint8_t ids[32];
    uint8_t i;

    reset();
    for (i = 0; i < 32; ++i)
        ids[i] = FIRST + i;
    tile_map(0, 3, 32, 1, ids, 32);        /* art holds every byte value */
    for (i = 0; i < 32; ++i)
        assertEqual(cell_check(i, 3, art + i * 24), 0);
}

static void test_planes_are_colour_bits(void)
{
    uint8_t tile[24];
    uint8_t buf[2];
    uint8_t p;

    reset();
    for (p = 0; p < 3; ++p) {
        memset(tile, 0, sizeof(tile));
        memset(tile + p * 8, 0xA5, 8);       /* only plane p has anything */
        tile_define(FIRST, tile);
        tile_invalidate();
        tile_put(1, 1, FIRST);
        plane_get(plane_port(p), SCREEN + 640 + 2, buf, 2);
        assertEqual(buf[0], 0xCC);           /* 1010 doubled; 0101 doubled */
        assertEqual(buf[1], 0x33 << 0);
        plane_get(plane_port((p + 1) % 3), SCREEN + 640 + 2, buf, 2);
        assertEqual(buf[0], 0);
        plane_get(plane_port((p + 2) % 3), SCREEN + 640 + 2, buf, 2);
        assertEqual(buf[0], 0);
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
    plane_set(plane_port(1), SCREEN + 2, 0x5A);      /* mark cell 1, row 0, red */
    plane_set(plane_port(1), SCREEN + 6, 0x5A);      /* and cell 3 */
    tile_map(0, 0, 4, 1, m, 4);                      /* nothing changed */
    plane_get(plane_port(1), SCREEN + 2, m2, 1);
    assertEqual(m2[0], 0x5A);
    m2[0] = m[0]; m2[1] = FIRST + 9; m2[2] = m[2]; m2[3] = m[3];
    tile_map(0, 0, 4, 1, m2, 4);                     /* cell 1 changes */
    assertEqual(cell_check(1, 0, art + 9 * 24), 0);
    plane_get(plane_port(1), SCREEN + 6, m2, 1);
    assertEqual(m2[0], 0x5A);                        /* cell 3 was not redrawn */
}

static void test_unknown_ids_are_skipped(void)
{
    static const uint8_t m[5] = {FIRST, 200, FIRST + 1, 3, FIRST + 2};

    reset();
    tile_map(4, 2, 5, 1, m, 5);
    assertEqual(cell_check(4, 2, art), 0);
    assertEqual(cell_check(5, 2, 0), 0);             /* above the table */
    assertEqual(cell_check(6, 2, art + 24), 0);      /* the run carried on */
    assertEqual(cell_check(7, 2, 0), 0);             /* below it */
    assertEqual(cell_check(8, 2, art + 48), 0);
}

static void test_ram_is_left_alone_and_paged_back(void)
{
    uint8_t ids[32];
    uint16_t i;
    uint16_t bad = 0;

    reset();
    memset((void *)SCREEN, 0xA5, 0x4000);            /* the RAM under the screen */
    for (i = 0; i < 32; ++i)
        ids[i] = FIRST + i;
    tile_map(0, 0, 32, 1, ids, 32);
    tile_put(33, 4, FIRST + 3);
    for (i = 0; i < 0x4000; ++i)
        if (peek(SCREEN + i) != 0xA5)
            ++bad;
    assertEqual(bad, 0);
    poke(0xBFFF, 0x77);                              /* the planes are paged out */
    assertEqual(peek(0xBFFF), 0x77);
}

static void test_art_defined_later(void)
{
    static const uint8_t t[24] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16,
                                  17, 18, 19, 20, 21, 22, 23, 24};

    reset();
    tile_define(FIRST + 4, t);                       /* copied into the caller's table */
    tile_put(2, 2, FIRST + 4);
    assertEqual(cell_check(2, 2, t), 0);
    tile_defineset(FIRST + 6, 1, t);
    tile_put(3, 2, FIRST + 6);
    assertEqual(cell_check(3, 2, t), 0);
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

int main(int argc, char *argv[])
{
    suite_setup("tile_planar");
    suite_add_test(test_caps);
    suite_add_test(test_other_modes_keep_the_console);
    suite_add_test(test_one_cell);
    suite_add_test(test_corners);
    suite_add_test(test_every_art_byte_doubles);
    suite_add_test(test_planes_are_colour_bits);
    suite_add_test(test_a_map_of_runs);
    suite_add_test(test_only_changed_cells_are_drawn);
    suite_add_test(test_unknown_ids_are_skipped);
    suite_add_test(test_ram_is_left_alone_and_paged_back);
    suite_add_test(test_art_defined_later);
    suite_add_test(test16_runs);
    return suite_run();
}
