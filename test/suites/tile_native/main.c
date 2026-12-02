/*
 * The native tile backends (the ZX screen layout, SAM modes 2 and 4) against a
 * flat 64K with the screen at SCREEN_BASE. See mock_native.asm.
 */
#include <stdint.h>
#include <string.h>
#include <tile.h>
#include "test.h"

#ifdef FORsam
#define SCR 0x8000
#else
#define SCR 0x4000
#endif
#define SCREEN_BYTES 0x6000            /* a SAM mode 4 screen; more than the ZX one needs */

extern uint8_t _zx_screenmode;       /* __zx_screenmode in assembler */
extern uint8_t pagein_calls, pageout_calls;

static uint8_t shadow[32 * 24];
static uint16_t shadow16[32 * 24];
static uint8_t table[8 * 32];          /* room for 8 tiles of the biggest format */

static uint8_t *screen = (uint8_t *)SCR;

static void clear_screen(void)
{
    memset((void *)SCR, 0, SCREEN_BYTES);
    pagein_calls = pageout_calls = 0;
}

static void use_mode(uint8_t m)
{
    _zx_screenmode = m;
    tile_init(32, 24, shadow);         /* picks the backend for the mode */
    clear_screen();
}

/* ---- the ZX screen layout */

static const uint8_t zxtile[9] = { 0x81, 0x42, 0x24, 0x18, 0x18, 0x24, 0x42, 0x81, 0x47 };
static const uint8_t zxtile2[9] = { 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0x38 };

static uint8_t *zx_pixel(uint8_t x, uint8_t y, uint8_t row)
{
    return screen + ((uint16_t)(y & 0x18) << 8) + ((uint16_t)(y & 7) << 5) + x + (uint16_t)row * 256;
}

static uint8_t *zx_attr(uint8_t x, uint8_t y)
{
    return screen + 0x1800 + (uint16_t)y * 32 + x;
}

static int zx_cell_is(uint8_t x, uint8_t y, const uint8_t *t)
{
    uint8_t r;

    for (r = 0; r < 8; ++r)
        if (*zx_pixel(x, y, r) != t[r])
            return 0;
    return *zx_attr(x, y) == t[8];
}

static int zx_cell_blank(uint8_t x, uint8_t y)
{
    static const uint8_t blank[9] = { 0, 0, 0, 0, 0, 0, 0, 0, 0 };

    return zx_cell_is(x, y, blank);
}

static void test_zx_caps(void)
{
    struct tile_caps *c;

    use_mode(0);
    c = tile_getcaps();
    assertEqual(c->level, TILE_ATTR1);
    assertEqual(c->format, TILE_FMT_ZXCELL);
    assertEqual(c->bytes, 9);
}

static void test_zx_draw(void)
{
    use_mode(0);
    tile_art_table(table, 10, 3);
    tile_define(11, zxtile);
    tile_put(5, 10, 11);
    assertEqual(zx_cell_is(5, 10, zxtile), 1);
    assertEqual(zx_cell_blank(4, 10), 1);              /* the neighbours are untouched */
    assertEqual(zx_cell_blank(6, 10), 1);
    assertEqual(zx_cell_blank(5, 9), 1);
    assertEqual(zx_cell_blank(5, 11), 1);
#ifdef FORsam
    assertEqual(pagein_calls, 1);                      /* the screen is paged in once per tile */
    assertEqual(pageout_calls, 1);
#endif
}

static void test_zx_corners_and_thirds(void)
{
    uint8_t y;

    use_mode(0);
    tile_art_table(table, 10, 3);
    tile_define(11, zxtile);
    tile_define(12, zxtile2);
    tile_put(0, 0, 11);
    tile_put(31, 23, 12);
    assertEqual(zx_cell_is(0, 0, zxtile), 1);
    assertEqual(zx_cell_is(31, 23, zxtile2), 1);
    for (y = 0; y < 24; y += 7) {                      /* a row in each third, and not */
        tile_put(9, y, 11);
        assertEqual(zx_cell_is(9, y, zxtile), 1);
    }
}

static void test_zx_definesets_and_ranges(void)
{
    static uint8_t two[18];

    use_mode(0);
    memcpy(two, zxtile, 9);
    memcpy(two + 9, zxtile2, 9);
    tile_art_table(table, 100, 4);
    tile_defineset(101, 2, two);
    tile_put(1, 1, 101);
    tile_put(2, 1, 102);
    assertEqual(zx_cell_is(1, 1, zxtile), 1);
    assertEqual(zx_cell_is(2, 1, zxtile2), 1);

    tile_define(120, zxtile);                          /* not registered: ignored */
    tile_put(3, 1, 120);                               /* and not drawn */
    assertEqual(zx_cell_blank(3, 1), 1);
    tile_put(1, 1, 99);                                /* below the range: the cell is left as it was */
    assertEqual(zx_cell_is(1, 1, zxtile), 1);
    tile_put(2, 2, 104);                               /* first past the end */
    assertEqual(zx_cell_blank(2, 2), 1);
}

static void test_zx_bad_range_draws_nothing(void)
{
    use_mode(0);
    tile_art_table(table, 250, 10);                    /* past 254 */
    tile_put(1, 1, 250);
    assertEqual(zx_cell_blank(1, 1), 1);
    tile_art_table(table, 10, 0);                      /* empty */
    tile_put(1, 1, 10);
    assertEqual(zx_cell_blank(1, 1), 1);
}

static void test_zx_diff_is_the_engines(void)
{
    use_mode(0);
    tile_art_table(table, 10, 3);
    tile_define(11, zxtile);
    tile_put(5, 10, 11);
    clear_screen();
    tile_put(5, 10, 11);                               /* already there: nothing written */
    assertEqual(zx_cell_blank(5, 10), 1);
    assertEqual(pagein_calls, 0);
}

static void test_zx_map(void)
{
    static const uint8_t ids[6] = { 11, 12, 11, 12, 255, 11 };

    use_mode(0);
    tile_art_table(table, 10, 3);
    tile_define(11, zxtile);
    tile_define(12, zxtile2);
    tile_map(4, 6, 3, 2, ids, 3);
    assertEqual(zx_cell_is(4, 6, zxtile), 1);
    assertEqual(zx_cell_is(5, 6, zxtile2), 1);
    assertEqual(zx_cell_is(6, 6, zxtile), 1);
    assertEqual(zx_cell_is(4, 7, zxtile2), 1);
    assertEqual(zx_cell_blank(5, 7), 1);               /* the 255 */
    assertEqual(zx_cell_is(6, 7, zxtile), 1);
}

static void test_zx_16bit_ids(void)
{
    use_mode(0);
    tile16_init(32, 24, shadow16);
    clear_screen();
    tile_art_table(table, 300, 3);             /* 300, 301, 302 */
    tile_define(301, zxtile);
    tile_define(302, zxtile2);
    tile16_put(5, 10, 301);
    assertEqual(zx_cell_is(5, 10, zxtile), 1);
    tile16_put(6, 10, 302);
    assertEqual(zx_cell_is(6, 10, zxtile2), 1);
    tile16_put(7, 10, 301 - 256);              /* the same low byte as a registered id: not that tile */
    assertEqual(zx_cell_blank(7, 10), 1);
    tile16_put(8, 10, 303);                    /* one past the end */
    assertEqual(zx_cell_blank(8, 10), 1);
    tile16_put(9, 10, 299);                    /* one before the start */
    assertEqual(zx_cell_blank(9, 10), 1);
}

static void test_zx_16bit_range_is_checked(void)
{
    use_mode(0);
    tile16_init(32, 24, shadow16);
    clear_screen();
    tile_art_table(table, 0xFFFF, 1);          /* would need id 0xFFFF, which is never drawn */
    tile16_put(1, 1, 0xFFFF);
    assertEqual(zx_cell_blank(1, 1), 1);
    tile_art_table(table, 0xFFFE, 1);          /* the top id */
    tile_define(0xFFFE, zxtile);
    tile16_put(1, 1, 0xFFFE);
    assertEqual(zx_cell_is(1, 1, zxtile), 1);
    tile_art_table(table, 0xFFFE, 2);          /* runs past 0xFFFF: nothing registered */
    tile_define(0xFFFE, zxtile2);
    tile16_put(2, 1, 0xFFFE);
    assertEqual(zx_cell_blank(2, 1), 1);
}

#ifdef FORsam

/* ---- SAM mode 2: 32 bytes a pixel row, an attribute byte for each 8k up */

static const uint8_t m2tile[16] = {
    0xF0, 0xE1, 0xD2, 0xC3, 0xB4, 0xA5, 0x96, 0x87,
    0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x38
};

static uint8_t *m2_pixel(uint8_t x, uint8_t y, uint8_t row)
{
    return screen + (uint16_t)y * 256 + x + (uint16_t)row * 32;
}

static int m2_cell_is(uint8_t x, uint8_t y, const uint8_t *t)
{
    uint8_t r;

    for (r = 0; r < 8; ++r) {
        if (*m2_pixel(x, y, r) != t[r])
            return 0;
        if (*(m2_pixel(x, y, r) + 0x2000) != t[8 + r])
            return 0;
    }
    return 1;
}

static void test_mode2(void)
{
    struct tile_caps *c;
    static const uint8_t blank[16] = { 0 };

    use_mode(1);
    c = tile_getcaps();
    assertEqual(c->level, TILE_ATTR_ROWS);
    assertEqual(c->format, TILE_FMT_1BPP_ROWATTR);
    assertEqual(c->bytes, 16);

    tile_art_table(table, 50, 4);
    tile_define(51, m2tile);
    tile_put(3, 7, 51);
    assertEqual(m2_cell_is(3, 7, m2tile), 1);
    assertEqual(m2_cell_is(2, 7, blank), 1);
    assertEqual(m2_cell_is(4, 7, blank), 1);
    assertEqual(m2_cell_is(3, 6, blank), 1);
    assertEqual(m2_cell_is(3, 8, blank), 1);
    assertEqual(pagein_calls, 1);
    assertEqual(pageout_calls, 1);

    tile_put(31, 23, 51);
    assertEqual(m2_cell_is(31, 23, m2tile), 1);
    tile_put(0, 0, 51);
    assertEqual(m2_cell_is(0, 0, m2tile), 1);
}

/* ---- SAM mode 4: 4 bits a pixel, 128 bytes a pixel row, the left pixel in the high nibble */

static uint8_t m4tile[32];

static uint8_t *m4_pixel(uint8_t x, uint8_t y, uint8_t row)
{
    return screen + (uint16_t)y * 1024 + (uint16_t)x * 4 + (uint16_t)row * 128;
}

static int m4_cell_is(uint8_t x, uint8_t y, const uint8_t *t)
{
    uint8_t r, k;

    for (r = 0; r < 8; ++r)
        for (k = 0; k < 4; ++k)
            if (m4_pixel(x, y, r)[k] != t[r * 4 + k])
                return 0;
    return 1;
}

static void test_mode4(void)
{
    struct tile_caps *c;
    static const uint8_t blank[32] = { 0 };
    uint8_t i;

    for (i = 0; i < 32; ++i)
        m4tile[i] = (i << 3) | 1;

    use_mode(3);
    c = tile_getcaps();
    assertEqual(c->level, TILE_COLOUR);
    assertEqual(c->format, TILE_FMT_CHUNKY4);
    assertEqual(c->bytes, 32);

    tile_art_table(table, 200, 3);
    tile_define(201, m4tile);
    tile_put(5, 9, 201);
    assertEqual(m4_cell_is(5, 9, m4tile), 1);
    assertEqual(m4_cell_is(4, 9, blank), 1);
    assertEqual(m4_cell_is(6, 9, blank), 1);
    assertEqual(m4_cell_is(5, 8, blank), 1);
    assertEqual(m4_cell_is(5, 10, blank), 1);
    assertEqual(pagein_calls, 1);
    assertEqual(pageout_calls, 1);

    tile_put(31, 23, 201);
    assertEqual(m4_cell_is(31, 23, m4tile), 1);
    tile_put(0, 0, 201);
    assertEqual(m4_cell_is(0, 0, m4tile), 1);
}

static void test_mode2_and_mode4_16bit_ids(void)
{
    static const uint8_t blank16[16] = { 0 };
    static const uint8_t blank32[32] = { 0 };
    uint8_t i;

    use_mode(1);
    tile16_init(32, 24, shadow16);
    clear_screen();
    tile_art_table(table, 400, 3);
    tile_define(401, m2tile);
    tile16_put(3, 7, 401);
    assertEqual(m2_cell_is(3, 7, m2tile), 1);
    tile16_put(4, 7, 401 - 256);               /* the low byte alone is not the tile */
    assertEqual(m2_cell_is(4, 7, blank16), 1);

    for (i = 0; i < 32; ++i)
        m4tile[i] = (i << 3) | 1;
    use_mode(3);
    tile16_init(32, 24, shadow16);
    clear_screen();
    tile_art_table(table, 470, 2);
    tile_define(471, m4tile);
    tile16_put(5, 9, 471);
    assertEqual(m4_cell_is(5, 9, m4tile), 1);
    tile16_put(6, 9, 471 - 256);
    assertEqual(m4_cell_is(6, 9, blank32), 1);
}

static void test_mode3_is_generic(void)
{
    use_mode(2);                                       /* 512 wide: no native backend */
    assertEqual(tile_getcaps()->format, TILE_FMT_1BPP);
}

static void test_mode_follows_tile_init(void)
{
    use_mode(3);
    assertEqual(tile_getcaps()->format, TILE_FMT_CHUNKY4);
    use_mode(0);
    assertEqual(tile_getcaps()->format, TILE_FMT_ZXCELL);
    use_mode(1);
    assertEqual(tile_getcaps()->format, TILE_FMT_1BPP_ROWATTR);
}

#endif

int main(int argc, char *argv[])
{
    suite_setup("tile_native");
    suite_add_test(test_zx_caps);
    suite_add_test(test_zx_draw);
    suite_add_test(test_zx_corners_and_thirds);
    suite_add_test(test_zx_definesets_and_ranges);
    suite_add_test(test_zx_bad_range_draws_nothing);
    suite_add_test(test_zx_diff_is_the_engines);
    suite_add_test(test_zx_map);
    suite_add_test(test_zx_16bit_ids);
    suite_add_test(test_zx_16bit_range_is_checked);
#ifdef FORsam
    suite_add_test(test_mode2);
    suite_add_test(test_mode4);
    suite_add_test(test_mode2_and_mode4_16bit_ids);
    suite_add_test(test_mode3_is_generic);
    suite_add_test(test_mode_follows_tile_init);
#endif
    return suite_run();
}
