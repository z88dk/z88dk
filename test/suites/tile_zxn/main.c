#include <stdint.h>
#include <string.h>
#include <tile.h>
#include "test.h"

/*
 * The ZX Next hardware tilemap backend. A cell is a byte (the tile number) or a
 * word (tile number, attribute) at map + (y * cols + x) * bytes; a tile is 32 bytes
 * (4bpp) at defs + id * 32. The registers $6B (control), $6E and $6F (the bases, in
 * 256 byte pages from $4000 less $40, as the console reads them) are read when the
 * engine starts or is invalidated. Tile numbers are 0 to 255 whatever $6B says.
 */

#define MAP  0xC000                     /* $6E = $80: the console adds $40 to the register */
#define DEFS 0x8000                     /* $6F = $40 */
#define FIRST 128

#define CTL_WORD   0x81                 /* enabled, 40 columns, a word a cell */
#define CTL_BYTE   0xA1                 /* the same, a byte a cell */
#define CTL_WIDE   0xC1                 /* 80 columns */
#define CTL_512    0x83                 /* 512 tile mode (a word a cell): not used by the backend */

extern uint8_t mock_screenmode;
extern uint8_t peek(uint16_t addr) __z88dk_fastcall;
extern void poke(uint16_t addr, uint8_t value) __smallc;
extern void nr_set(uint8_t reg, uint8_t value) __smallc;

static uint8_t shadow[80 * 32];
static uint16_t shadow16[40 * 32];
static uint8_t tile[40 * 32];

static void regs(uint8_t ctl, uint8_t map_reg, uint8_t defs_reg)
{
    nr_set(0x6B, ctl);
    nr_set(0x6E, map_reg);
    nr_set(0x6F, defs_reg);
}

static void clear(void)
{
    memset((void *)MAP, 0xEE, 80 * 32 * 2 + 16);     /* a mark: whatever is not drawn stays */
    memset((void *)DEFS, 0xDD, 512 * 32);
}

static void start(uint8_t ctl, uint8_t cols)
{
    uint16_t i;

    regs(ctl, 0xC0 - 0x40, 0x80 - 0x40);
    clear();
    mock_screenmode = 64;
    for (i = 0; i < sizeof(tile); ++i)
        tile[i] = (uint8_t)(i * 3 + 1);
    tile_init(cols, 32, shadow);
    tile_art_table(0, FIRST, 32);
}

static uint8_t cell_byte(uint8_t cols, uint8_t bytes, uint8_t x, uint8_t y, uint8_t k)
{
    return peek(MAP + (y * cols + x) * bytes + k);
}

static void test_caps(void)
{
    struct tile_caps *c;

    start(CTL_WORD, 40);
    c = tile_getcaps();
    assertEqual(c->level, TILE_COLOUR);
    assertEqual(c->format, TILE_FMT_CHUNKY4);
    assertEqual(c->bytes, 32);
}

static void test_the_mode_picks_the_backend(void)
{
    start(CTL_WORD, 40);
    mock_screenmode = 0;                            /* a ULA mode: the ZX cell layout */
    tile_init(40, 24, shadow);
    assertEqual(tile_getcaps()->format, TILE_FMT_ZXCELL);
    mock_screenmode = 128;                          /* Layer 2: the generic console */
    tile_init(32, 24, shadow);
    assertEqual(tile_getcaps()->format, TILE_FMT_1BPP);
    mock_screenmode = 67;                           /* the tilemap again */
    tile_init(40, 32, shadow);
    assertEqual(tile_getcaps()->format, TILE_FMT_CHUNKY4);
}

static void test_word_cells(void)
{
    start(CTL_WORD, 40);
    tile_put(5, 3, FIRST + 2);
    assertEqual(cell_byte(40, 2, 5, 3, 0), FIRST + 2);
    assertEqual(cell_byte(40, 2, 5, 3, 1), 0);      /* palette offset 0, no flags */
    assertEqual(cell_byte(40, 2, 4, 3, 0), 0xEE);   /* the neighbours are untouched */
    assertEqual(cell_byte(40, 2, 6, 3, 0), 0xEE);
    assertEqual(cell_byte(40, 2, 5, 2, 0), 0xEE);
    assertEqual(cell_byte(40, 2, 5, 4, 0), 0xEE);
    tile_put(39, 31, FIRST + 31);
    assertEqual(cell_byte(40, 2, 39, 31, 0), FIRST + 31);
}

static void test_byte_cells(void)
{
    start(CTL_BYTE, 40);
    tile_put(5, 3, FIRST + 2);
    assertEqual(cell_byte(40, 1, 5, 3, 0), FIRST + 2);
    assertEqual(cell_byte(40, 1, 6, 3, 0), 0xEE);   /* no attribute byte after it */
    assertEqual(cell_byte(40, 1, 4, 3, 0), 0xEE);
}

static void test_80_columns(void)
{
    start(CTL_WIDE, 80);
    tile_put(70, 4, FIRST + 1);
    assertEqual(cell_byte(80, 2, 70, 4, 0), FIRST + 1);
    assertEqual(cell_byte(80, 2, 70, 4, 1), 0);
    assertEqual(cell_byte(80, 2, 71, 4, 0), 0xEE);
}

static void test_a_run(void)
{
    static const uint8_t m[8] = {FIRST, FIRST + 1, 200, FIRST + 2, 3, FIRST + 3, FIRST + 4, FIRST + 5};
    uint8_t i;

    start(CTL_WORD, 40);
    tile_map(10, 2, 8, 1, m, 8);
    assertEqual(cell_byte(40, 2, 10, 2, 0), FIRST);
    assertEqual(cell_byte(40, 2, 11, 2, 0), FIRST + 1);
    assertEqual(cell_byte(40, 2, 12, 2, 0), 0xEE);   /* not registered: left alone... */
    assertEqual(cell_byte(40, 2, 13, 2, 0), FIRST + 2);   /* ...and the run carried on */
    assertEqual(cell_byte(40, 2, 14, 2, 0), 0xEE);
    for (i = 0; i < 3; ++i)
        assertEqual(cell_byte(40, 2, 15 + i, 2, 0), FIRST + 3 + i);
    assertEqual(cell_byte(40, 2, 18, 2, 0), 0xEE);
    assertEqual(cell_byte(40, 2, 9, 2, 0), 0xEE);
}

static void test_a_map_of_rows(void)
{
    static const uint8_t m[6] = {FIRST, FIRST + 1, FIRST + 2, FIRST + 3, FIRST + 4, FIRST + 5};

    start(CTL_BYTE, 40);
    tile_map(3, 6, 3, 2, m, 3);
    assertEqual(cell_byte(40, 1, 3, 6, 0), FIRST);
    assertEqual(cell_byte(40, 1, 5, 6, 0), FIRST + 2);
    assertEqual(cell_byte(40, 1, 3, 7, 0), FIRST + 3);
    assertEqual(cell_byte(40, 1, 5, 7, 0), FIRST + 5);
    assertEqual(cell_byte(40, 1, 6, 7, 0), 0xEE);
}

static void test_512_tile_mode_is_not_used(void)
{
    static const uint16_t ids[2] = {255, 256};

    start(CTL_512, 40);                              /* the program set the 512 tile mode */
    tile16_init(40, 32, shadow16);
    tile_art_table(0, 250, 100);                     /* 250..349 reaches past 255: nothing registered */
    tile16_map(0, 0, 2, 1, ids, 2);
    assertEqual(cell_byte(40, 2, 0, 0, 0), 0xEE);
    assertEqual(cell_byte(40, 2, 1, 0, 0), 0xEE);
    tile_art_table(0, 250, 6);                       /* 250..255: the top tile */
    tile16_invalidate();                             /* (the shadow holds ids that were not drawn) */
    tile16_map(0, 0, 2, 1, ids, 2);
    assertEqual(cell_byte(40, 2, 0, 0, 0), 255);
    assertEqual(cell_byte(40, 2, 0, 0, 1), 0);
    assertEqual(cell_byte(40, 2, 1, 0, 0), 0xEE);    /* 256 is out of range */
    memset((void *)MAP, 0xEE, 16);
    tile_art_table(0, 251, 6);                       /* 251..256: one past the top */
    tile16_invalidate();
    tile16_map(0, 0, 2, 1, ids, 2);
    assertEqual(cell_byte(40, 2, 0, 0, 0), 0xEE);    /* nothing was registered */
    assertEqual(cell_byte(40, 2, 1, 0, 0), 0xEE);
}

static void test_ids_past_255_need_the_512_mode(void)
{
    start(CTL_WORD, 40);
    tile_art_table(0, 250, 20);                      /* reaches 269: not a tile number here */
    tile16_init(40, 32, shadow16);
    tile16_put(1, 1, 260);
    assertEqual(cell_byte(40, 2, 1, 1, 0), 0xEE);
    start(CTL_BYTE, 40);                             /* a byte a cell has no bit 8 either */
    tile_art_table(0, 250, 20);
    tile16_init(40, 32, shadow16);
    tile16_put(1, 1, 260);
    assertEqual(cell_byte(40, 1, 1, 1, 0), 0xEE);
}

static void test_define_copies_to_the_definitions(void)
{
    uint8_t i, bad = 0;

    start(CTL_WORD, 40);
    tile_define(FIRST + 3, tile);
    for (i = 0; i < 32; ++i)
        if (peek(DEFS + (FIRST + 3) * 32 + i) != tile[i])
            ++bad;
    assertEqual(bad, 0);
    assertEqual(peek(DEFS + (FIRST + 3) * 32 - 1), 0xDD);   /* the neighbours are untouched */
    assertEqual(peek(DEFS + (FIRST + 4) * 32), 0xDD);
    tile_defineset(FIRST + 10, 3, tile);
    for (i = 0; i < 96; ++i)
        if (peek(DEFS + (FIRST + 10) * 32 + i) != tile[i])
            ++bad;
    assertEqual(bad, 0);
    assertEqual(peek(DEFS + (FIRST + 13) * 32), 0xDD);
}

static void test_define_outside_the_range_is_ignored(void)
{
    start(CTL_WORD, 40);
    tile_define(FIRST - 1, tile);
    tile_define(FIRST + 32, tile);
    tile_defineset(FIRST + 30, 4, tile);            /* runs past the end */
    assertEqual(peek(DEFS + (FIRST - 1) * 32), 0xDD);
    assertEqual(peek(DEFS + (FIRST + 32) * 32), 0xDD);
    assertEqual(peek(DEFS + (FIRST + 30) * 32), 0xDD);
}

static void test_the_layout_is_read_again(void)
{
    start(CTL_WORD, 40);
    tile_put(1, 0, FIRST);
    assertEqual(cell_byte(40, 2, 1, 0, 0), FIRST);
    memset((void *)0xD000, 0xEE, 64);
    nr_set(0x6E, 0xD0 - 0x40);                      /* the tile map moves to $D000 */
    nr_set(0x6B, CTL_BYTE);                         /* and to a byte a cell */
    tile_invalidate();
    tile_put(1, 0, FIRST + 1);
    assertEqual(peek(0xD001), FIRST + 1);
    assertEqual(peek(0xD002), 0xEE);
}

static void test_origin_works(void)
{
    start(CTL_WORD, 40);
    tile_set_origin(4, 6);
    tile_put(1, 1, FIRST);
    assertEqual(cell_byte(40, 2, 5, 7, 0), FIRST);
}

int main(int argc, char *argv[])
{
    suite_setup("tile_zxn");
    suite_add_test(test_caps);
    suite_add_test(test_the_mode_picks_the_backend);
    suite_add_test(test_word_cells);
    suite_add_test(test_byte_cells);
    suite_add_test(test_80_columns);
    suite_add_test(test_a_run);
    suite_add_test(test_a_map_of_rows);
    suite_add_test(test_512_tile_mode_is_not_used);
    suite_add_test(test_ids_past_255_need_the_512_mode);
    suite_add_test(test_define_copies_to_the_definitions);
    suite_add_test(test_define_outside_the_range_is_ignored);
    suite_add_test(test_the_layout_is_read_again);
    suite_add_test(test_origin_works);
    return suite_run();
}
