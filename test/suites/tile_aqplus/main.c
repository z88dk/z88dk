#include <stdint.h>
#include <string.h>
#include <tile.h>
#include "test.h"

/*
 * The Aquarius+ tilemap backend. A cell is a word at video RAM y * 128 + x * 2:
 * the tile number's low byte, then bit 0 = bit 8 (the rest of that byte is the
 * flips, palette and priority: 0 here). A tile is 32 bytes at tile * 32, and the
 * first 4K of the video RAM is the tile map, so the tiles are 128 to 511.
 */

#define FIRST 128
#define MODE_TILE 2                     /* VCTRL: mode 1 << 1 */

extern uint8_t mock_mode;
extern uint8_t vram_get(uint16_t offset) __z88dk_fastcall;
extern void vram_fill(uint8_t value) __z88dk_fastcall;
extern uint8_t port_get(void);

static uint8_t shadow[40 * 25];
static uint16_t shadow16[40 * 25];
static uint8_t tile[40 * 32];

static void start(void)
{
    uint16_t i;

    vram_fill(0xEE);                    /* a mark: what is not drawn stays */
    mock_mode = MODE_TILE | 1 | 8;      /* tilemap, text and sprites on */
    for (i = 0; i < sizeof(tile); ++i)
        tile[i] = (uint8_t)(i * 3 + 1);
    tile_init(40, 25, shadow);
    tile_art_table(0, FIRST, 32);
}

static uint8_t cell_byte(uint8_t x, uint8_t y, uint8_t k)
{
    return vram_get(y * 128 + x * 2 + k);
}

static void test_caps(void)
{
    struct tile_caps *c;

    start();
    c = tile_getcaps();
    assertEqual(c->level, TILE_COLOUR);
    assertEqual(c->format, TILE_FMT_CHUNKY4);
    assertEqual(c->bytes, 32);
}

static void test_the_mode_picks_the_backend(void)
{
    start();
    mock_mode = 1;                                  /* text only: the generic console */
    tile_init(40, 25, shadow);
    assertEqual(tile_getcaps()->format, TILE_FMT_1BPP);
    mock_mode = 4 | 1;                              /* the bitmap mode */
    tile_init(40, 25, shadow);
    assertEqual(tile_getcaps()->format, TILE_FMT_1BPP);
    mock_mode = MODE_TILE;                          /* the tilemap, text off */
    tile_init(40, 25, shadow);
    assertEqual(tile_getcaps()->format, TILE_FMT_CHUNKY4);
}

static void test_a_cell(void)
{
    start();
    tile_put(5, 3, FIRST + 2);
    assertEqual(cell_byte(5, 3, 0), FIRST + 2);
    assertEqual(cell_byte(5, 3, 1), 0);
    assertEqual(cell_byte(4, 3, 0), 0xEE);          /* the neighbours are untouched */
    assertEqual(cell_byte(6, 3, 0), 0xEE);
    assertEqual(cell_byte(5, 2, 0), 0xEE);
    assertEqual(cell_byte(5, 4, 0), 0xEE);
    tile_put(39, 24, FIRST + 31);
    assertEqual(cell_byte(39, 24, 0), FIRST + 31);
    tile_put(63, 31, FIRST + 1);                    /* the map is 64 x 32 */
    assertEqual(cell_byte(63, 31, 0), FIRST + 1);
}

static void test_the_page_goes_back(void)
{
    start();
    assertEqual(port_get(), 0);
    tile_put(1, 1, FIRST);
    assertEqual(port_get(), 0);                     /* the window shows the RAM again */
    tile_define(FIRST, tile);
    assertEqual(port_get(), 0);
}

static void test_a_run(void)
{
    static const uint8_t m[8] = {FIRST, FIRST + 1, 200, FIRST + 2, 3, FIRST + 3, FIRST + 4, FIRST + 5};
    uint8_t i;

    start();
    tile_map(10, 2, 8, 1, m, 8);
    assertEqual(cell_byte(10, 2, 0), FIRST);
    assertEqual(cell_byte(11, 2, 0), FIRST + 1);
    assertEqual(cell_byte(12, 2, 0), 0xEE);         /* not registered: left alone... */
    assertEqual(cell_byte(13, 2, 0), FIRST + 2);    /* ...and the run carried on */
    assertEqual(cell_byte(14, 2, 0), 0xEE);
    for (i = 0; i < 3; ++i)
        assertEqual(cell_byte(15 + i, 2, 0), FIRST + 3 + i);
    assertEqual(cell_byte(18, 2, 0), 0xEE);
    assertEqual(cell_byte(9, 2, 0), 0xEE);
}

static void test_a_map_of_rows(void)
{
    static const uint8_t m[6] = {FIRST, FIRST + 1, FIRST + 2, FIRST + 3, FIRST + 4, FIRST + 5};

    start();
    tile_map(3, 6, 3, 2, m, 3);
    assertEqual(cell_byte(3, 6, 0), FIRST);
    assertEqual(cell_byte(5, 6, 0), FIRST + 2);
    assertEqual(cell_byte(3, 7, 0), FIRST + 3);
    assertEqual(cell_byte(5, 7, 0), FIRST + 5);
    assertEqual(cell_byte(6, 7, 0), 0xEE);
}

static void test_ids_over_255(void)
{
    static const uint16_t ids[3] = {255, 256, 511};

    start();
    tile16_init(40, 25, shadow16);
    tile_art_table(0, 250, 262);                    /* 250..511 */
    tile16_map(0, 0, 3, 1, ids, 3);
    assertEqual(cell_byte(0, 0, 0), 255);
    assertEqual(cell_byte(0, 0, 1), 0);
    assertEqual(cell_byte(1, 0, 0), 0);             /* 256: the low byte... */
    assertEqual(cell_byte(1, 0, 1), 1);             /* ...and bit 8 */
    assertEqual(cell_byte(2, 0, 0), 255);
    assertEqual(cell_byte(2, 0, 1), 1);
}

static void test_the_first_4k_is_the_map(void)
{
    start();
    tile16_init(40, 25, shadow16);
    tile_art_table(0, 100, 10);                     /* 100..109 are in the map */
    tile16_put(2, 2, 105);
    assertEqual(cell_byte(2, 2, 0), 0xEE);
    tile_art_table(0, 120, 20);                     /* 120..139 reaches into it */
    tile16_put(2, 2, 125);
    tile16_put(3, 2, 130);
    assertEqual(cell_byte(2, 2, 0), 0xEE);
    assertEqual(cell_byte(3, 2, 0), 0xEE);          /* nothing was registered */
    tile_art_table(0, 127, 3);                      /* 127..129: starts one below */
    tile16_put(5, 2, 128);
    assertEqual(cell_byte(5, 2, 0), 0xEE);
    tile_art_table(0, 128, 3);                      /* 128..130: the first tiles */
    tile16_invalidate();                            /* (the shadow holds ids that were not drawn) */
    tile16_put(5, 2, 128);
    assertEqual(cell_byte(5, 2, 0), 128);
    tile_art_table(0, 500, 13);                     /* 500..512 is past the end */
    tile16_put(4, 2, 505);
    assertEqual(cell_byte(4, 2, 0), 0xEE);
    tile_art_table(0, 500, 12);                     /* 500..511 */
    tile16_invalidate();
    tile16_put(4, 2, 505);
    assertEqual(cell_byte(4, 2, 0), 505 & 255);
    assertEqual(cell_byte(4, 2, 1), 1);
}

static void test_define_copies_to_the_tile_data(void)
{
    uint8_t i, bad = 0;

    start();
    tile_define(FIRST + 3, tile);
    for (i = 0; i < 32; ++i)
        if (vram_get((FIRST + 3) * 32 + i) != tile[i])
            ++bad;
    assertEqual(bad, 0);
    assertEqual(vram_get((FIRST + 3) * 32 - 1), 0xEE);     /* the neighbours are untouched */
    assertEqual(vram_get((FIRST + 4) * 32), 0xEE);
    tile_defineset(FIRST + 10, 3, tile);
    for (i = 0; i < 96; ++i)
        if (vram_get((FIRST + 10) * 32 + i) != tile[i])
            ++bad;
    assertEqual(bad, 0);
    assertEqual(vram_get((FIRST + 13) * 32), 0xEE);
}

static void test_define_outside_the_range_is_ignored(void)
{
    start();
    tile_define(FIRST - 1, tile);
    tile_define(FIRST + 32, tile);
    tile_defineset(FIRST + 30, 4, tile);            /* runs past the end */
    assertEqual(vram_get((FIRST - 1) * 32), 0xEE);
    assertEqual(vram_get((FIRST + 32) * 32), 0xEE);
    assertEqual(vram_get((FIRST + 30) * 32), 0xEE);
}

static void test_clear_then_draw(void)
{
    static const uint8_t m[6] = {FIRST, FIRST + 1, FIRST + 2, FIRST + 2, FIRST, FIRST + 3};

    start();
    tile_init(6, 5, shadow);
    tile_art_table(0, FIRST, 32);
    tile_clear(FIRST);                              /* everything is tile 128 */
    assertEqual(cell_byte(0, 4, 0), FIRST);         /* including the rows below the picture */
    assertEqual(cell_byte(5, 4, 0), FIRST);
    tile_map(0, 0, 3, 2, m, 3);                     /* a picture of other tiles over the top */
    assertEqual(cell_byte(1, 0, 0), FIRST + 1);
    assertEqual(cell_byte(2, 0, 0), FIRST + 2);
    assertEqual(cell_byte(0, 1, 0), FIRST + 2);     /* (the same tile as the clear is not redrawn) */
    assertEqual(cell_byte(2, 1, 0), FIRST + 3);
    assertEqual(cell_byte(0, 2, 0), FIRST);         /* below the picture: still the clear tile */
}

static void test_origin_works(void)
{
    start();
    tile_set_origin(4, 6);
    tile_put(1, 1, FIRST);
    assertEqual(cell_byte(5, 7, 0), FIRST);
}

int main(int argc, char *argv[])
{
    suite_setup("tile_aqplus");
    suite_add_test(test_caps);
    suite_add_test(test_the_mode_picks_the_backend);
    suite_add_test(test_a_cell);
    suite_add_test(test_the_page_goes_back);
    suite_add_test(test_a_run);
    suite_add_test(test_a_map_of_rows);
    suite_add_test(test_ids_over_255);
    suite_add_test(test_the_first_4k_is_the_map);
    suite_add_test(test_define_copies_to_the_tile_data);
    suite_add_test(test_define_outside_the_range_is_ignored);
    suite_add_test(test_clear_then_draw);
    suite_add_test(test_origin_works);
    return suite_run();
}
