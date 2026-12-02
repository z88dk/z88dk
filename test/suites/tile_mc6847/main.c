#include <stdint.h>
#include <string.h>
#include <tile.h>
#include "test.h"

/*
 * The MC6847 hires backend (256 x 192, 1bpp, 32 bytes a pixel row): a cell is
 * 8 bytes, one a pixel row, at DISPLAY + y * 256 + r * 32 + x. Built for each
 * machine with -DFOR<machine>; the Lua model gives them their hardware.
 */

#define COLS 32
#define FIRST 128

#if defined(FORphc25)
#define ROWS 24
#define DISPLAY 0x6000
#elif defined(FORmc1000)
#define ROWS 24
#define DISPLAY 0x8000
#elif defined(FORsv8000)
#define ROWS 12
#define DISPLAY 0xC000
#elif defined(FORpc6001)
#define ROWS 24
#define SYSVAR_SCREEN_HI 0xFD91
#define DISPLAY 0x8200                  /* the page is set to $80 and the screen is 2 pages up */
#elif defined(FORspc1000)
#define ROWS 24
#define IOSPACE 1
#define DISPLAY 0
#endif

extern uint8_t mock_mode;
extern uint8_t mock_modeval;
extern uint8_t peek(uint16_t addr) __z88dk_fastcall;
extern void poke(uint16_t addr, uint8_t value) __smallc;
extern uint8_t io_peek(uint16_t addr) __z88dk_fastcall;
extern uint8_t io_in(uint8_t port) __z88dk_fastcall;
extern void io_out(uint8_t port, uint8_t value) __smallc;

static uint8_t modeval_start = 0x25;        /* MC-1000: bit 0 of the mode value is either way */
static uint8_t shadow[COLS * ROWS];
static uint16_t shadow16[COLS * ROWS];
static uint8_t art[40 * 8];                 /* ids FIRST..FIRST+31 are registered; the rest is bait */

static uint8_t vram_get(uint8_t x, uint8_t y, uint8_t r)
{
    uint16_t off = y * 256 + r * 32 + x;

#ifdef IOSPACE
    return io_peek(off);
#else
    return peek(DISPLAY + off);
#endif
}

/* 0 if the cell shows the tile (8 bytes) or is blank (tile = 0); else 1 + the first wrong row */
static uint8_t cell_check(uint8_t x, uint8_t y, const uint8_t *tile)
{
    uint8_t r;

    for (r = 0; r < 8; ++r)
        if (vram_get(x, y, r) != (tile ? tile[r] : 0))
            return 1 + r;
    return 0;
}

static void clear_screen(void)
{
#ifdef IOSPACE
    io_out(0x83, 0);                        /* the model forgets its video memory ($FF83) */
#else
    memset((void *)DISPLAY, 0, ROWS * 256);
#endif
}

static void reset(void)
{
    uint16_t i;

#ifdef FORpc6001
    poke(SYSVAR_SCREEN_HI, 0x80);
#endif
#ifdef FORmc1000
    io_out(0x81, 0);                        /* the model forgets what it counted */
    mock_modeval = modeval_start;
    io_out(0x80, 0x25);                     /* bit 0: the video RAM belongs to the chip */
#endif
    mock_mode = 1;
    for (i = 0; i < sizeof(art); ++i)
        art[i] = (uint8_t)(i * 5 + 1) | 0x81;       /* never blank */
    for (i = 0; i < 32 * 8; ++i)
        art[i] = (uint8_t)i;
    tile_init(COLS, ROWS, shadow);
    tile_art_table(art, FIRST, 32);
    clear_screen();
}

static void test_caps(void)
{
    struct tile_caps *c;

    reset();
    c = tile_getcaps();
    assertEqual(c->level, TILE_MONO);
    assertEqual(c->format, TILE_FMT_1BPP);
    assertEqual(c->bytes, 8);
    assertEqual(c->flags, 0);
}

static void test_other_modes_keep_the_console(void)
{
    mock_mode = 0;
    tile_init(COLS, ROWS, shadow);
    assertEqual(tile_getcaps()->level, TILE_ATTR1);     /* the generic console backend */
    mock_mode = 1;
    tile_init(COLS, ROWS, shadow);
    assertEqual(tile_getcaps()->level, TILE_MONO);
}

static void test_one_cell(void)
{
    reset();
    tile_put(5, 7, FIRST + 3);
    assertEqual(cell_check(5, 7, art + 3 * 8), 0);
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
    assertEqual(cell_check(COLS - 1, 0, art + 8), 0);
    assertEqual(cell_check(0, ROWS - 1, art + 16), 0);
    assertEqual(cell_check(COLS - 1, ROWS - 1, art + 31 * 8), 0);
}

static void test_a_row_of_every_art_byte(void)
{
    uint8_t ids[32];
    uint8_t i;

    reset();
    for (i = 0; i < 32; ++i)
        ids[i] = FIRST + i;
    tile_map(0, 3, 32, 1, ids, 32);
    for (i = 0; i < 32; ++i)
        assertEqual(cell_check(i, 3, art + i * 8), 0);
}

static void test_a_map_of_runs(void)
{
    static const uint8_t m[12] = {
        FIRST + 1, FIRST + 2, FIRST + 3, FIRST + 4,
        FIRST + 5, FIRST + 5, FIRST + 6, FIRST + 7,
        FIRST + 8, FIRST + 9, FIRST + 10, FIRST + 11};
    uint8_t x, y;

    reset();
    tile_map(10, 5, 4, 3, m, 4);
    for (y = 0; y < 3; ++y)
        for (x = 0; x < 4; ++x)
            assertEqual(cell_check(10 + x, 5 + y, art + (m[y * 4 + x] - FIRST) * 8), 0);
    assertEqual(cell_check(9, 5, 0), 0);
    assertEqual(cell_check(14, 7, 0), 0);
    assertEqual(cell_check(10, 8, 0), 0);
}

static void test_unknown_ids_are_skipped(void)
{
    static const uint8_t m[5] = {FIRST, 200, FIRST + 1, 3, FIRST + 2};

    reset();
    tile_map(4, 2, 5, 1, m, 5);
    assertEqual(cell_check(4, 2, art), 0);
    assertEqual(cell_check(5, 2, 0), 0);
    assertEqual(cell_check(6, 2, art + 8), 0);
    assertEqual(cell_check(7, 2, 0), 0);
    assertEqual(cell_check(8, 2, art + 16), 0);
}

static void test_art_defined_later(void)
{
    static const uint8_t t[8] = {1, 2, 3, 4, 5, 6, 7, 8};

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
        assertEqual(cell_check(7 + i, 9, art + i * 8), 0);
    tile16_put(1, 1, 410);
    assertEqual(cell_check(1, 1, art + 10 * 8), 0);
}

#ifdef FORmc1000
static void video_ram_round_trip(void)
{
    uint8_t ids[8];
    uint8_t i;

    reset();
    for (i = 0; i < 8; ++i)
        ids[i] = FIRST + i;
    tile_map(0, 0, 8, 1, ids, 8);
    tile_put(9, 0, FIRST);
    assertEqual(io_in(0x80), 0);                    /* no write was lost: it was switched to the Z80 */
    assertEqual(io_in(0x81) & 1, 1);                /* and is the chip's again */
    assertEqual(io_in(0x82), 5);                    /* the setup, then two for the run and two for the put */
}

static void test_video_ram_goes_back_to_the_chip(void)
{
    modeval_start = 0x25;                           /* the stored value has bit 0 set... */
    video_ram_round_trip();
    modeval_start = 0x24;                           /* ...or clear: either way the draw sets it, and clears it */
    video_ram_round_trip();
    modeval_start = 0x25;
}
#endif

int main(int argc, char *argv[])
{
    suite_setup("tile_mc6847");
    suite_add_test(test_caps);
    suite_add_test(test_other_modes_keep_the_console);
    suite_add_test(test_one_cell);
    suite_add_test(test_corners);
    suite_add_test(test_a_row_of_every_art_byte);
    suite_add_test(test_a_map_of_runs);
    suite_add_test(test_unknown_ids_are_skipped);
    suite_add_test(test_art_defined_later);
    suite_add_test(test16_runs);
#ifdef FORmc1000
    suite_add_test(test_video_ram_goes_back_to_the_chip);
#endif
    return suite_run();
}
