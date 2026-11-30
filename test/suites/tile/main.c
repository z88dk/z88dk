#include <stdint.h>
#include <string.h>
#include <tile.h>
#include "test.h"

#define COLS 32
#define ROWS 24
#define FIRST_ID 70

extern uint8_t  mock_screen[COLS * ROWS];
extern uint16_t mock_draws;
extern uint8_t  mock_raw;
extern uint8_t  mock_attr[COLS * ROWS];
extern uint8_t  mock_backend[];
extern uint8_t  bk_calls[5];
extern uint8_t  bk_run_count;
extern uint8_t *bk_run_ptr;
extern uint8_t  bk_run_log[16 * 19];     /* x, y, n, then up to 8 ids (words) a run */
extern uint8_t  mock_backend_rundraw[];
extern uint8_t  bk_draw_args[4];       /* the id (a word, low byte first), x, y */
extern uint16_t bk_art_args[3];        /* table, first, n */
extern uint16_t bk_def_args[3];        /* art, first, n */
extern uint8_t  mock_ink, mock_paper;
extern uint16_t mock_colour_calls;

static uint8_t shadow[COLS * ROWS];
static uint8_t art[TILE_ART_SIZE];

/* stands in for the console's ioctl: records what the engine asked for */
static uint8_t  ioctl_calls;
static uint16_t ioctl_cmd[4];
static void    *ioctl_ptr[4];
static int      ioctl_result;

int console_ioctl(uint16_t cmd, void *arg) __smallc
{
    if (ioctl_calls < 4) {
        ioctl_cmd[ioctl_calls] = cmd;
        ioctl_ptr[ioctl_calls] = *(void **)arg;
    }
    ++ioctl_calls;
    return ioctl_result;
}
static uint8_t map[8 * 4];

static uint8_t run_x(uint8_t i);
static uint8_t run_y(uint8_t i);
static uint8_t run_n(uint8_t i);
static uint16_t run_id(uint8_t i, uint8_t j);
static void runs_reset(void);

static void reset(void)
{
    memset(mock_screen, 0, sizeof(mock_screen));
    mock_draws = 0;
    mock_colour_calls = 0;
    tile_attr_table(0, 0, 0);
    tile_init(COLS, ROWS, shadow);
}

static void test_init_marks_unknown(void)
{
    reset();
    assertEqual(shadow[0], 255);
    assertEqual(shadow[COLS * ROWS - 1], 255);
}

static void test_put_draws_once(void)
{
    reset();
    tile_put(3, 2, 65);
    assertEqual(mock_screen[2 * COLS + 3], 65);
    assertEqual(mock_draws, 1);
    assertEqual(mock_raw, 0);
    tile_put(3, 2, 65);
    assertEqual(mock_draws, 1);        /* unchanged: not redrawn */
    tile_put(3, 2, 66);
    assertEqual(mock_draws, 2);
    assertEqual(mock_screen[2 * COLS + 3], 66);
}

static void test_put_edges(void)
{
    reset();
    tile_put(0, 0, 1);
    tile_put(COLS - 1, ROWS - 1, 2);
    assertEqual(mock_screen[0], 1);
    assertEqual(mock_screen[COLS * ROWS - 1], 2);
    assertEqual(mock_draws, 2);
}

static void test_put_255_never_drawn(void)
{
    reset();
    tile_put(5, 5, 255);
    assertEqual(mock_draws, 0);
}

static void test_map_draws_all_then_none(void)
{
    uint8_t i;

    reset();
    for (i = 0; i < 32; ++i)
        map[i] = i + 1;
    tile_map(4, 3, 8, 4, map, 8);
    assertEqual(mock_draws, 32);
    assertEqual(mock_screen[3 * COLS + 4], 1);
    assertEqual(mock_screen[3 * COLS + 11], 8);
    assertEqual(mock_screen[6 * COLS + 4], 25);
    assertEqual(mock_screen[6 * COLS + 11], 32);
    assertEqual(mock_screen[3 * COLS + 3], 0);     /* outside the rectangle */
    assertEqual(mock_screen[3 * COLS + 12], 0);
    assertEqual(mock_screen[7 * COLS + 4], 0);

    mock_draws = 0;
    tile_map(4, 3, 8, 4, map, 8);
    assertEqual(mock_draws, 0);
}

static void test_map_only_changes(void)
{
    uint8_t i;

    reset();
    for (i = 0; i < 32; ++i)
        map[i] = i + 1;
    tile_map(0, 0, 8, 4, map, 8);
    mock_draws = 0;
    map[0] = 100;
    map[9] = 101;
    map[31] = 102;
    tile_map(0, 0, 8, 4, map, 8);
    assertEqual(mock_draws, 3);
    assertEqual(mock_screen[0], 100);
    assertEqual(mock_screen[1 * COLS + 1], 101);
    assertEqual(mock_screen[3 * COLS + 7], 102);
}

static void test_map_stride_and_skip(void)
{
    static uint8_t big[16];
    uint8_t i;

    reset();
    for (i = 0; i < 16; ++i)
        big[i] = 10 + i;
    big[5] = 255;                      /* leave alone */
    tile_map(1, 1, 3, 2, big + 1, 4);  /* rows: 11 12 13 / 255 16 17 */
    assertEqual(mock_draws, 5);
    assertEqual(mock_screen[1 * COLS + 1], 11);
    assertEqual(mock_screen[1 * COLS + 3], 13);
    assertEqual(mock_screen[2 * COLS + 1], 0);     /* the 255 */
    assertEqual(mock_screen[2 * COLS + 2], 16);
    assertEqual(mock_screen[2 * COLS + 3], 17);
}

static void test_map_empty(void)
{
    reset();
    tile_map(0, 0, 0, 4, map, 8);
    tile_map(0, 0, 4, 0, map, 8);
    assertEqual(mock_draws, 0);
}

static void test_invalidate_repaints(void)
{
    uint8_t i;

    reset();
    for (i = 0; i < 8; ++i)
        map[i] = 20 + i;
    tile_map(0, 0, 8, 1, map, 8);
    mock_draws = 0;
    tile_invalidate();
    tile_map(0, 0, 8, 1, map, 8);
    assertEqual(mock_draws, 8);
    assertEqual(shadow[COLS * ROWS - 1], 255);
}

static void test_put_then_map_agree(void)
{
    reset();
    tile_put(2, 1, 42);
    map[0] = 42;
    mock_draws = 0;
    tile_map(2, 1, 1, 1, map, 1);
    assertEqual(mock_draws, 0);        /* shadow shared between the two */
}

static void test_caps(void)
{
    struct tile_caps *c = tile_getcaps();

    assertEqual(c->level, TILE_ATTR1);
    assertEqual(c->format, TILE_FMT_1BPP);
    assertEqual(c->bytes, 8);
}

static const uint8_t glyph_a[8] = {1, 2, 3, 4, 5, 6, 7, 8};
static const uint8_t glyph_b[16] = {11, 12, 13, 14, 15, 16, 17, 18,
                                    21, 22, 23, 24, 25, 26, 27, 28};

static void art_reset(void)
{
    memset(art, 0, sizeof(art));
    ioctl_calls = 0;
    ioctl_result = 0;
    tile_art_table(art, 32, 223);
}

static void test_define_places_art(void)
{
    art_reset();
    tile_define(32, glyph_a);          /* first id: start of the font */
    assertEqual(art[0], 1);
    assertEqual(art[7], 8);
    tile_define(65, glyph_a);
    assertEqual(art[(65 - 32) * 8], 1);
    assertEqual(art[(65 - 32) * 8 + 7], 8);
    tile_define(128, glyph_a);         /* first UDG: 96 tiles in */
    assertEqual(art[96 * 8], 1);
    tile_define(254, glyph_a);         /* last drawable id */
    assertEqual(art[222 * 8 + 7], 8);
    assertEqual(art[223 * 8], 0);      /* 255 has no art */
}

static void test_define_ignores_bad_ids(void)
{
    uint16_t i;
    uint8_t sum = 0;

    art_reset();
    tile_define(31, glyph_a);
    tile_define(255, glyph_a);
    tile_define(0, glyph_a);
    for (i = 0; i < TILE_ART_SIZE; ++i)
        sum |= art[i];
    assertEqual(sum, 0);
}

static void test_defineset(void)
{
    uint16_t i;
    uint8_t sum = 0;

    art_reset();
    tile_defineset(100, 2, glyph_b);
    assertEqual(art[68 * 8], 11);
    assertEqual(art[68 * 8 + 7], 18);
    assertEqual(art[69 * 8], 21);
    assertEqual(art[69 * 8 + 7], 28);
    assertEqual(art[67 * 8 + 7], 0);   /* neighbours untouched */
    assertEqual(art[70 * 8], 0);

    art_reset();
    tile_defineset(254, 2, glyph_b);   /* runs past 254: refused whole */
    tile_defineset(200, 0, glyph_b);   /* nothing to do */
    for (i = 0; i < TILE_ART_SIZE; ++i)
        sum |= art[i];
    assertEqual(sum, 0);
}

static uint8_t pbuf[8 + 3 * 8 + 8];            /* a short table with guard bytes */

static int guards_clean(void)
{
    uint8_t i;

    for (i = 0; i < 8; ++i)
        if (pbuf[i] || pbuf[8 + 24 + i])
            return 0;
    return 1;
}

static void test_short_table_udgs_only(void)
{
    uint8_t *tbl = pbuf + 8;

    memset(pbuf, 0, sizeof(pbuf));
    ioctl_calls = 0;
    ioctl_result = 0;
    tile_art_table(tbl, 130, 3);
    tile_define(129, glyph_a);                 /* outside the range */
    tile_define(133, glyph_a);
    tile_defineset(132, 2, glyph_b);           /* runs past the end */
    assertEqual(tbl[0], 0);
    assertEqual(tbl[23], 0);
    tile_define(130, glyph_a);
    tile_defineset(131, 2, glyph_b);
    assertEqual(tbl[0], 1);
    assertEqual(tbl[7], 8);
    assertEqual(tbl[8], 11);
    assertEqual(tbl[16], 21);
    assertEqual(tbl[23], 28);
    assertEqual(guards_clean(), 1);

    assertEqual(tile_flush(), 0);
    assertEqual(ioctl_calls, 1);               /* the UDGs only: the font is left alone */
    assertEqual(ioctl_cmd[0], 5);
    assertEqual(ioctl_ptr[0], (void *)(tbl - 16));   /* as if id 128 were first */
}

static void test_short_table_font_only(void)
{
    uint8_t *tbl = pbuf + 8;

    memset(pbuf, 0, sizeof(pbuf));
    ioctl_calls = 0;
    tile_art_table(tbl, 40, 2);
    tile_define(40, glyph_a);
    assertEqual(tbl[0], 1);
    assertEqual(tile_flush(), 0);
    assertEqual(ioctl_calls, 1);               /* no UDG ids, so no UDG block */
    assertEqual(ioctl_cmd[0], 3);
    assertEqual(ioctl_ptr[0], (void *)(tbl - 64));   /* as if id 32 were first */
}

static void test_table_across_both(void)
{
    ioctl_calls = 0;
    tile_art_table(art, 120, 16);              /* 120..135 */
    tile_define(120, glyph_a);
    assertEqual(tile_flush(), 0);
    assertEqual(ioctl_calls, 2);
    assertEqual(ioctl_ptr[0], (void *)(art - 88 * 8));
    assertEqual(ioctl_ptr[1], (void *)(art - 88 * 8 + 96 * 8));
}

static void test_bad_table_ranges(void)
{
    uint8_t *tbl = pbuf + 8;

    memset(pbuf, 0, sizeof(pbuf));
    ioctl_calls = 0;
    tile_art_table(tbl, 31, 2);                /* below 32 */
    tile_define(32, glyph_a);
    tile_art_table(tbl, 250, 10);              /* past 254 */
    tile_define(250, glyph_a);
    tile_art_table(tbl, 100, 0);               /* empty */
    tile_define(100, glyph_a);
    assertEqual(guards_clean(), 1);
    assertEqual(tbl[0], 0);
    assertEqual(tile_flush(), 0);              /* nothing registered, nothing to do */
    assertEqual(ioctl_calls, 0);
}

static void test_flush_tells_console_once(void)
{
    art_reset();
    tile_define(65, glyph_a);
    assertEqual(tile_flush(), 0);
    assertEqual(ioctl_calls, 2);
    assertEqual(ioctl_cmd[0], 3);              /* IOCTL_GENCON_SET_FONT32 */
    assertEqual(ioctl_ptr[0], (void *)art);
    assertEqual(ioctl_cmd[1], 5);              /* IOCTL_GENCON_SET_UDGS */
    assertEqual(ioctl_ptr[1], (void *)(art + 96 * 8));

    assertEqual(tile_flush(), 0);              /* nothing changed since */
    assertEqual(ioctl_calls, 2);

    tile_define(66, glyph_a);
    assertEqual(tile_flush(), 0);
    assertEqual(ioctl_calls, 4);
}

static void test_flush_failure_stays_pending(void)
{
    art_reset();
    tile_define(65, glyph_a);
    ioctl_result = -1;
    assertEqual(tile_flush(), -1);
    assertEqual(ioctl_calls, 1);               /* gave up at the first */
    ioctl_result = 0;
    assertEqual(tile_flush(), 0);              /* retried because still pending */
    assertEqual(ioctl_calls, 3);
}

static uint8_t attrs[256];

static void attr_reset(void)
{
    memset(attrs, 0, sizeof(attrs));
    attrs[65] = 2 | (5 << 4);          /* ink 2, paper 5 */
    attrs[66] = 2 | (5 << 4);          /* same again */
    attrs[67] = 7 | (0 << 4);
    attrs[68] = 3 | (5 << 4);          /* same paper, different ink */
    attrs[69] = 2 | (6 << 4);          /* same ink, different paper */
    reset();
    tile_attr_table(attrs, 0, 255);
}

static void test_no_table_no_colour(void)
{
    reset();
    tile_put(0, 0, 65);
    tile_put(1, 0, 67);
    assertEqual(mock_colour_calls, 0);
}

static void test_attr_applied_at_draw(void)
{
    attr_reset();
    tile_put(1, 1, 65);
    assertEqual(mock_attr[1 * COLS + 1], 0x52);
    tile_put(2, 1, 67);
    assertEqual(mock_attr[1 * COLS + 2], 0x07);
    assertEqual(mock_screen[1 * COLS + 2], 67);   /* still drawn */
}

static void test_attr_set_only_on_change(void)
{
    attr_reset();
    tile_put(0, 0, 65);                /* ink + paper */
    assertEqual(mock_colour_calls, 2);
    tile_put(1, 0, 66);                /* same attribute */
    tile_put(2, 0, 65);
    assertEqual(mock_colour_calls, 2);
    tile_put(3, 0, 67);                /* different */
    assertEqual(mock_colour_calls, 4);
    assertEqual(mock_attr[3], 0x07);
    assertEqual(mock_attr[1], 0x52);
}

static void test_attr_sets_only_changed_half(void)
{
    attr_reset();
    tile_put(0, 0, 65);                /* ink 2 paper 5: both */
    assertEqual(mock_colour_calls, 2);
    tile_put(1, 0, 68);                /* ink 3 paper 5: ink only */
    assertEqual(mock_colour_calls, 3);
    assertEqual(mock_attr[1], 0x53);
    tile_put(2, 0, 69);                /* ink 2 paper 6: ink and paper */
    assertEqual(mock_colour_calls, 5);
    assertEqual(mock_attr[2], 0x62);
    tile_put(3, 0, 65);                /* ink 2 paper 5: paper only */
    assertEqual(mock_colour_calls, 6);
    assertEqual(mock_attr[3], 0x52);
}

static void test_attr_range(void)
{
    static const uint8_t three[3] = { 0x12, 0x34, 0x56 };

    reset();
    tile_attr_table(three, 100, 3);
    tile_put(0, 0, 99);                        /* below the table */
    assertEqual(mock_colour_calls, 0);
    tile_put(1, 0, 100);
    assertEqual(mock_attr[1], 0x12);
    assertEqual(mock_colour_calls, 2);
    tile_put(2, 0, 102);                       /* last entry */
    assertEqual(mock_attr[2], 0x56);
    assertEqual(mock_colour_calls, 4);
    tile_put(3, 0, 103);                       /* past it: colour left as it was */
    assertEqual(mock_attr[3], 0x56);
    assertEqual(mock_colour_calls, 4);
    assertEqual(mock_draws, 4);
}

static void test_attr_in_map(void)
{
    static const uint8_t row[6] = {65, 66, 66, 67, 67, 68};

    attr_reset();
    tile_map(0, 0, 6, 1, row, 6);
    assertEqual(mock_draws, 6);
    assertEqual(mock_colour_calls, 6);          /* 3 attribute changes */
    assertEqual(mock_attr[0], 0x52);
    assertEqual(mock_attr[2], 0x52);
    assertEqual(mock_attr[3], 0x07);
    assertEqual(mock_attr[4], 0x07);
    assertEqual(mock_attr[5], 0x53);
}

static void test_invalidate_forgets_colour(void)
{
    attr_reset();
    tile_put(0, 0, 65);
    assertEqual(mock_colour_calls, 2);
    tile_invalidate();                  /* conio may have changed it */
    tile_put(1, 0, 66);
    assertEqual(mock_colour_calls, 4);
}

static void test_forget_colour(void)
{
    attr_reset();
    tile_put(0, 0, 65);
    assertEqual(mock_colour_calls, 2);
    tile_forget_colour();
    tile_put(1, 0, 66);                 /* same attribute, but not trusted now */
    assertEqual(mock_colour_calls, 4);
    tile_put(2, 0, 66);
    assertEqual(mock_colour_calls, 4);
    assertEqual(mock_draws, 3);         /* nothing was lost from the shadow */
}

static void test_attr_table_replaced(void)
{
    attr_reset();
    tile_put(0, 0, 65);
    attrs[65] = 1 | (1 << 4);
    tile_attr_table(attrs, 0, 255);     /* re-register: colour forgotten */
    tile_put(1, 0, 66);
    assertEqual(mock_attr[1], 0x52);
    tile_put(2, 0, 65);
    assertEqual(mock_attr[2], 0x11);
}

static void test_backend_swap(void)
{
    uint8_t row[3];

    reset();
    memset(bk_calls, 0, sizeof(bk_calls));
    tile_backend_install(mock_backend);

    tile_put(3, 2, 65);
    assertEqual(bk_calls[0], 1);
    assertEqual(bk_draw_args[0], 65);
    assertEqual(bk_draw_args[1], 0);           /* the high byte of the id */
    assertEqual(bk_draw_args[2], 3);
    assertEqual(bk_draw_args[3], 2);
    assertEqual(mock_draws, 0);                /* the console was not touched */
    tile_put(3, 2, 65);
    assertEqual(bk_calls[0], 1);               /* the diff is the engine's */
    assertEqual(shadow[2 * COLS + 3], 65);

    row[0] = 65; row[1] = 70; row[2] = 71;
    runs_reset();
    tile_map(3, 2, 3, 1, row, 3);              /* the first is already there */
    assertEqual(bk_calls[0], 0);               /* a map goes through the run slot */
    assertEqual(bk_run_count, 1);
    assertEqual(run_x(0), 4);
    assertEqual(run_y(0), 2);
    assertEqual(run_n(0), 2);
    assertEqual(run_id(0, 0), 70);
    assertEqual(run_id(0, 1), 71);
}

static void test_backend_slots(void)
{
    struct tile_caps *c;

    reset();
    memset(bk_calls, 0, sizeof(bk_calls));
    tile_backend_install(mock_backend);

    tile_art_table(art, 130, 3);
    assertEqual(bk_calls[1], 1);
    assertEqual(bk_art_args[0], (uint16_t)art);
    assertEqual(bk_art_args[1], 130);
    assertEqual(bk_art_args[2], 3);

    tile_define(131, glyph_a);
    assertEqual(bk_calls[2], 1);
    assertEqual(bk_def_args[0], (uint16_t)glyph_a);
    assertEqual(bk_def_args[1], 131);
    assertEqual(bk_def_args[2], 1);
    tile_defineset(140, 5, glyph_b);
    assertEqual(bk_calls[2], 2);
    assertEqual(bk_def_args[0], (uint16_t)glyph_b);
    assertEqual(bk_def_args[1], 140);
    assertEqual(bk_def_args[2], 5);

    assertEqual(tile_flush(), 7);
    assertEqual(bk_calls[3], 1);

    c = tile_getcaps();
    assertEqual(c->level, TILE_COLOUR);
    assertEqual(c->format, 9);
    assertEqual(c->bytes, 16);

    assertEqual(bk_calls[4], 0);
    tile_forget_colour();
    tile_invalidate();
    tile_attr_table(attrs, 0, 255);
    assertEqual(bk_calls[4], 3);               /* all three tell the backend */
    assertEqual(ioctl_calls, 0);               /* none of it reached the console */
}

static void test_init_selects_generic(void)
{
    reset();
    tile_backend_install(mock_backend);
    tile_init(COLS, ROWS, shadow);             /* picks the default again */
    tile_put(1, 1, 66);
    assertEqual(mock_draws, 1);
    assertEqual(mock_screen[1 * COLS + 1], 66);
    assertEqual(tile_getcaps()->format, TILE_FMT_1BPP);
}

/* ---- the 16 bit front end */

static uint16_t shadow16[COLS * ROWS];

static void reset16(void)
{
    tile16_init(COLS, ROWS, shadow16);         /* back to the default backend */
    tile_attr_table(0, 0, 0);
    memset(mock_screen, 0, sizeof(mock_screen));
    mock_draws = 0;
    mock_colour_calls = 0;
    memset(bk_calls, 0, sizeof(bk_calls));
}

static void test16_init_marks_unknown(void)
{
    reset16();
    assertEqual(shadow16[0], 0xFFFF);
    assertEqual(shadow16[COLS * ROWS - 1], 0xFFFF);
}

static void test16_put_draws_once_and_says_the_id(void)
{
    reset16();
    tile_backend_install(mock_backend);
    tile16_put(3, 2, 65);
    assertEqual(bk_calls[0], 1);
    assertEqual(bk_draw_args[0], 65);
    assertEqual(bk_draw_args[1], 0);
    assertEqual(bk_draw_args[2], 3);
    assertEqual(bk_draw_args[3], 2);
    assertEqual(shadow16[2 * COLS + 3], 65);
    tile16_put(3, 2, 65);
    assertEqual(bk_calls[0], 1);               /* already there */
}

static void test16_the_diff_sees_the_top_byte(void)
{
    reset16();
    tile_backend_install(mock_backend);
    tile16_put(4, 1, 0x0141);
    assertEqual(bk_calls[0], 1);
    assertEqual(bk_draw_args[0], 0x41);
    assertEqual(bk_draw_args[1], 0x01);
    tile16_put(4, 1, 0x0241);                  /* the same low byte, another tile */
    assertEqual(bk_calls[0], 2);
    assertEqual(bk_draw_args[1], 0x02);
    tile16_put(4, 1, 0x0242);                  /* the same high byte */
    assertEqual(bk_calls[0], 3);
    tile16_put(4, 1, 0x0242);
    assertEqual(bk_calls[0], 3);
    assertEqual(shadow16[1 * COLS + 4], 0x0242);
}

static void test16_0xffff_is_never_drawn(void)
{
    reset16();
    tile_backend_install(mock_backend);
    tile16_put(1, 1, 0xFFFF);
    assertEqual(bk_calls[0], 0);
    tile16_put(1, 1, 0xFFFE);                  /* the top id that can be drawn */
    assertEqual(bk_calls[0], 1);
}

static void test16_invalidate(void)
{
    reset16();
    tile_backend_install(mock_backend);
    tile16_put(0, 0, 300);
    tile16_invalidate();
    assertEqual(shadow16[0], 0xFFFF);
    assertEqual(shadow16[COLS * ROWS - 1], 0xFFFF);
    assertEqual(bk_calls[4], 1);               /* the backend forgot its state */
    tile16_put(0, 0, 300);
    assertEqual(bk_calls[0], 2);
}

static void test16_corners(void)
{
    reset16();
    tile_backend_install(mock_backend);
    tile16_put(COLS - 1, ROWS - 1, 471);
    assertEqual(bk_draw_args[0], 471 & 255);
    assertEqual(bk_draw_args[1], 471 >> 8);
    assertEqual(bk_draw_args[2], COLS - 1);
    assertEqual(bk_draw_args[3], ROWS - 1);
    assertEqual(shadow16[COLS * ROWS - 1], 471);
}

static void test16_generic_backend_ignores_ids_above_255(void)
{
    reset16();                                 /* the generic console backend */
    tile16_put(1, 1, 300);
    assertEqual(mock_draws, 0);                /* not a console character */
    assertEqual(shadow16[1 * COLS + 1], 300);  /* but it is what the cell is said to show */
    tile16_put(2, 1, 65);
    assertEqual(mock_draws, 1);
    assertEqual(mock_screen[1 * COLS + 2], 65);
}

static void test_art_ranges_are_16_bit(void)
{
    reset();
    tile_backend_install(mock_backend);
    tile_art_table(art, 300, 200);
    assertEqual(bk_art_args[1], 300);
    assertEqual(bk_art_args[2], 200);
    tile_defineset(400, 3, glyph_b);
    assertEqual(bk_def_args[1], 400);
    assertEqual(bk_def_args[2], 3);
    tile_define(471, glyph_a);
    assertEqual(bk_def_args[1], 471);
    assertEqual(bk_def_args[2], 1);
}

static void test_generic_art_refuses_ids_above_255(void)
{
    uint16_t i;
    uint8_t sum = 0;

    reset();                                   /* the default backend again */
    art_reset();
    tile_art_table(art, 300, 4);               /* not characters: nothing registered */
    tile_defineset(300, 4, glyph_b);
    tile_art_table(art, 250, 300);             /* n does not fit a byte either */
    tile_define(250, glyph_a);
    for (i = 0; i < TILE_ART_SIZE; ++i)
        sum |= art[i];
    assertEqual(sum, 0);
    assertEqual(tile_flush(), 0);
    assertEqual(ioctl_calls, 0);
}

/* ---- the run slot */

static uint8_t run_x(uint8_t i) { return bk_run_log[i * 19]; }
static uint8_t run_y(uint8_t i) { return bk_run_log[i * 19 + 1]; }
static uint8_t run_n(uint8_t i) { return bk_run_log[i * 19 + 2]; }
static uint16_t run_id(uint8_t i, uint8_t j)
{
    return *(uint16_t *)(bk_run_log + i * 19 + 3 + j * 2);
}

static void runs_reset(void)
{
    memset(bk_run_log, 0xAA, sizeof(bk_run_log));
    bk_run_count = 0;
    bk_run_ptr = bk_run_log;
    memset(bk_calls, 0, sizeof(bk_calls));
}

static uint8_t wide_shadow[200 * 2];
static uint16_t wide_shadow16[200 * 2];
static uint8_t wide_map[200 * 2];
static uint16_t wide_map16[200 * 2];

static void test_run_one_per_row(void)
{
    static const uint8_t m[10] = {1, 2, 3, 4, 5,  6, 7, 8, 9, 10};

    reset();
    tile_backend_install(mock_backend);
    runs_reset();
    tile_map(2, 5, 5, 2, m, 5);
    assertEqual(bk_run_count, 2);
    assertEqual(run_x(0), 2);
    assertEqual(run_y(0), 5);
    assertEqual(run_n(0), 5);
    assertEqual(run_id(0, 0), 1);
    assertEqual(run_id(0, 4), 5);
    assertEqual(run_x(1), 2);
    assertEqual(run_y(1), 6);
    assertEqual(run_n(1), 5);
    assertEqual(run_id(1, 0), 6);
    assertEqual(run_id(1, 4), 10);
    assertEqual(shadow[5 * COLS + 2], 1);
    assertEqual(shadow[6 * COLS + 6], 10);
    assertEqual(bk_calls[0], 0);               /* draw was not used */
}

static void test_run_split_by_an_unchanged_cell(void)
{
    static const uint8_t m[5] = {10, 11, 12, 13, 14};

    reset();
    tile_backend_install(mock_backend);
    tile_put(7, 3, 12);                        /* the middle cell is on screen */
    runs_reset();
    tile_map(5, 3, 5, 1, m, 5);
    assertEqual(bk_run_count, 2);
    assertEqual(run_x(0), 5);
    assertEqual(run_n(0), 2);
    assertEqual(run_id(0, 1), 11);
    assertEqual(run_x(1), 8);
    assertEqual(run_n(1), 2);
    assertEqual(run_id(1, 0), 13);
    assertEqual(run_id(1, 1), 14);
}

static void test_run_split_by_255(void)
{
    static const uint8_t m[5] = {1, 255, 2, 3, 255};

    reset();
    tile_backend_install(mock_backend);
    runs_reset();
    tile_map(0, 0, 5, 1, m, 5);
    assertEqual(bk_run_count, 2);
    assertEqual(run_x(0), 0);
    assertEqual(run_n(0), 1);
    assertEqual(run_id(0, 0), 1);
    assertEqual(run_x(1), 2);
    assertEqual(run_n(1), 2);
    assertEqual(shadow[1], 255);               /* left alone */
    assertEqual(shadow[4], 255);
    assertEqual(shadow[3], 3);
}

static void test_run_ends_at_the_row_end_and_resumes(void)
{
    static const uint8_t m[8] = {1, 2, 3, 4,  5, 6, 7, 8};

    reset();
    tile_backend_install(mock_backend);
    tile_put(1, 0, 2);                         /* row 0: the second cell is on screen */
    tile_put(0, 1, 5);                         /* row 1: the first is */
    runs_reset();
    tile_map(0, 0, 4, 2, m, 4);
    assertEqual(bk_run_count, 3);
    assertEqual(run_x(0), 0);
    assertEqual(run_y(0), 0);
    assertEqual(run_n(0), 1);
    assertEqual(run_x(1), 2);
    assertEqual(run_y(1), 0);
    assertEqual(run_n(1), 2);                  /* to the end of the row */
    assertEqual(run_x(2), 1);
    assertEqual(run_y(2), 1);
    assertEqual(run_n(2), 3);
    assertEqual(run_id(2, 2), 8);
}

static void test_run_second_map_is_silent(void)
{
    static const uint8_t m[6] = {1, 2, 3, 4, 5, 6};

    reset();
    tile_backend_install(mock_backend);
    tile_map(0, 0, 3, 2, m, 3);
    runs_reset();
    tile_map(0, 0, 3, 2, m, 3);
    assertEqual(bk_run_count, 0);
    assertEqual(bk_calls[0], 0);
}

static void test_run_stride(void)
{
    static const uint8_t m[12] = {1, 2, 3, 99,  4, 5, 6, 99,  7, 8, 9, 99};

    reset();
    tile_backend_install(mock_backend);
    runs_reset();
    tile_map(4, 10, 3, 3, m, 4);
    assertEqual(bk_run_count, 3);
    assertEqual(run_y(2), 12);
    assertEqual(run_id(2, 0), 7);
    assertEqual(run_id(2, 2), 9);
}

static void test_run_long_row_is_split(void)
{
    uint16_t i;

    memset(wide_shadow, 0, sizeof(wide_shadow));
    tile_init(200, 2, wide_shadow);
    tile_backend_install(mock_backend);
    for (i = 0; i < 200; ++i)
        wide_map[i] = (uint8_t)(i % 250 + 1);
    runs_reset();
    tile_map(0, 1, 200, 1, wide_map, 200);
    assertEqual(bk_run_count, 3);
    assertEqual(run_x(0), 0);
    assertEqual(run_n(0), 80);
    assertEqual(run_id(0, 0), 1);
    assertEqual(run_x(1), 80);
    assertEqual(run_n(1), 80);
    assertEqual(run_id(1, 0), 81);
    assertEqual(run_x(2), 160);
    assertEqual(run_n(2), 40);
    assertEqual(run_id(2, 0), 161);
    assertEqual(wide_shadow[200 + 199], wide_map[199]);
    assertEqual(wide_shadow[199], 255);        /* row 0 untouched */
}

static void test_run_draw_fallback(void)
{
    static const uint8_t m[6] = {20, 21, 22, 23, 24, 25};

    reset();
    tile_backend_install(mock_backend_rundraw);
    runs_reset();
    tile_map(3, 4, 6, 1, m, 6);
    assertEqual(bk_calls[0], 6);               /* one draw each */
    assertEqual(bk_draw_args[0], 25);
    assertEqual(bk_draw_args[2], 8);
    assertEqual(bk_draw_args[3], 4);
    assertEqual(bk_run_count, 0);
}

static void test_run_fallback_on_the_generic_backend(void)
{
    static const uint8_t m[4] = {65, 66, 67, 68};

    reset();
    tile_map(10, 3, 4, 1, m, 4);
    assertEqual(mock_draws, 4);
    assertEqual(mock_screen[3 * COLS + 10], 65);
    assertEqual(mock_screen[3 * COLS + 13], 68);
}

static void test_run_255_leaves_a_drawn_cell(void)
{
    static const uint8_t m[4] = {1, 255, 255, 4};

    reset();
    tile_backend_install(mock_backend);
    tile_put(1, 0, 9);
    tile_put(2, 0, 8);
    runs_reset();
    tile_map(0, 0, 4, 1, m, 4);
    assertEqual(bk_run_count, 2);              /* the cells that show something stay */
    assertEqual(run_n(0), 1);
    assertEqual(run_n(1), 1);
    assertEqual(run_x(1), 3);
    assertEqual(shadow[1], 9);
    assertEqual(shadow[2], 8);
}

/* ---- the 16 bit map */

static void test16_map_runs(void)
{
    static const uint16_t m[6] = {0x101, 0x102, 0x203,  300, 301, 302};

    reset16();
    tile_backend_install(mock_backend);
    runs_reset();
    tile16_map(5, 8, 3, 2, m, 3);
    assertEqual(bk_run_count, 2);
    assertEqual(run_x(0), 5);
    assertEqual(run_y(0), 8);
    assertEqual(run_n(0), 3);
    assertEqual(run_id(0, 0), 0x101);
    assertEqual(run_id(0, 2), 0x203);
    assertEqual(run_y(1), 9);
    assertEqual(run_id(1, 2), 302);
    assertEqual(shadow16[8 * COLS + 7], 0x203);
    assertEqual(shadow16[9 * COLS + 5], 300);
    tile16_map(5, 8, 3, 2, m, 3);              /* again: nothing to do */
    assertEqual(bk_run_count, 2);
}

static void test16_map_diff_sees_each_byte(void)
{
    static const uint16_t a[4] = {0x0141, 0x0241, 0x0142, 0x0142};
    static const uint16_t b[4] = {0x0141, 0x0141, 0x0142, 0x0143};

    reset16();
    tile_backend_install(mock_backend);
    tile16_map(0, 0, 4, 1, a, 4);
    runs_reset();
    tile16_map(0, 0, 4, 1, b, 4);              /* only cells 1 and 3 differ */
    assertEqual(bk_run_count, 2);
    assertEqual(run_x(0), 1);
    assertEqual(run_n(0), 1);
    assertEqual(run_id(0, 0), 0x0141);         /* the top byte alone changed */
    assertEqual(run_x(1), 3);
    assertEqual(run_n(1), 1);
    assertEqual(run_id(1, 0), 0x0143);         /* the low byte alone changed */
}

static void test16_map_ffff_leaves_a_cell(void)
{
    static const uint16_t m[6] = {1, 0xFFFF, 2, 0xFFFF, 0xFFFF, 0xFFFE};

    reset16();
    tile_backend_install(mock_backend);
    runs_reset();
    tile16_map(0, 0, 6, 1, m, 6);
    assertEqual(bk_run_count, 3);
    assertEqual(run_x(0), 0);
    assertEqual(run_n(0), 1);
    assertEqual(run_x(1), 2);
    assertEqual(run_n(1), 1);
    assertEqual(run_x(2), 5);
    assertEqual(run_id(2, 0), 0xFFFE);
    assertEqual(shadow16[1], 0xFFFF);
}

static void test16_map_ffff_leaves_a_drawn_cell(void)
{
    static const uint16_t m[4] = {1, 0xFFFF, 0xFFFF, 4};

    reset16();
    tile_backend_install(mock_backend);
    tile16_put(1, 0, 9);
    tile16_put(2, 0, 0x108);
    runs_reset();
    tile16_map(0, 0, 4, 1, m, 4);
    assertEqual(bk_run_count, 2);
    assertEqual(run_n(0), 1);
    assertEqual(run_n(1), 1);
    assertEqual(run_x(1), 3);
    assertEqual(shadow16[1], 9);
    assertEqual(shadow16[2], 0x108);
}

static void test16_map_stride_is_in_ids(void)
{
    static const uint16_t m[8] = {1, 2, 0x777, 0x777,  3, 4, 0x777, 0x777};

    reset16();
    tile_backend_install(mock_backend);
    runs_reset();
    tile16_map(2, 2, 2, 2, m, 4);
    assertEqual(bk_run_count, 2);
    assertEqual(run_id(0, 1), 2);
    assertEqual(run_id(1, 0), 3);
    assertEqual(run_id(1, 1), 4);
    assertEqual(shadow16[3 * COLS + 3], 4);
    assertEqual(shadow16[2 * COLS + 4], 0xFFFF);
}

static void test16_map_split_and_resume(void)
{
    static const uint16_t m[8] = {1, 2, 3, 4,  5, 6, 7, 8};

    reset16();
    tile_backend_install(mock_backend);
    tile16_put(1, 0, 2);
    tile16_put(0, 1, 5);
    runs_reset();
    tile16_map(0, 0, 4, 2, m, 4);
    assertEqual(bk_run_count, 3);
    assertEqual(run_n(0), 1);
    assertEqual(run_x(1), 2);
    assertEqual(run_n(1), 2);
    assertEqual(run_x(2), 1);
    assertEqual(run_y(2), 1);
    assertEqual(run_n(2), 3);
    assertEqual(run_id(2, 2), 8);
}

static void test16_map_long_row(void)
{
    uint16_t i;

    for (i = 0; i < 200; ++i)
        wide_map16[i] = i + 300;
    tile16_init(200, 2, wide_shadow16);
    tile_backend_install(mock_backend);
    runs_reset();
    tile16_map(0, 0, 200, 1, wide_map16, 200);
    assertEqual(bk_run_count, 1);              /* no buffer: the run is the row */
    assertEqual(run_n(0), 200);
    assertEqual(run_id(0, 0), 300);
    assertEqual(wide_shadow16[199], 499);
    assertEqual(wide_shadow16[200], 0xFFFF);
}

static void test16_map_fallback_draws(void)
{
    static const uint16_t m[3] = {0x140, 0x141, 0x142};

    reset16();
    tile_backend_install(mock_backend_rundraw);
    runs_reset();
    tile16_map(1, 1, 3, 1, m, 3);
    assertEqual(bk_calls[0], 3);
    assertEqual(bk_draw_args[0], 0x42);
    assertEqual(bk_draw_args[1], 0x01);
    assertEqual(bk_draw_args[2], 3);
}

/* ---- the origin */

static void test_origin_moves_put(void)
{
    reset();
    tile_backend_install(mock_backend);
    tile_set_origin(5, 7);
    tile_put(3, 2, 65);
    assertEqual(bk_draw_args[2], 8);
    assertEqual(bk_draw_args[3], 9);
    assertEqual(shadow[2 * COLS + 3], 65);     /* the shadow is relative */
    tile_put(3, 2, 65);
    assertEqual(bk_calls[0], 1);               /* the diff is as before */
}

static void test_origin_moves_map(void)
{
    static const uint8_t m[6] = {FIRST_ID, FIRST_ID + 1, FIRST_ID + 2, FIRST_ID + 3, FIRST_ID + 4, FIRST_ID + 5};

    reset();
    tile_backend_install(mock_backend);
    tile_set_origin(10, 4);
    runs_reset();
    tile_map(2, 1, 3, 2, m, 3);
    assertEqual(bk_run_count, 2);
    assertEqual(run_x(0), 12);
    assertEqual(run_y(0), 5);
    assertEqual(run_x(1), 12);
    assertEqual(run_y(1), 6);
    assertEqual(shadow[1 * COLS + 2], FIRST_ID);
}

static void test_origin_set_forgets_the_screen(void)
{
    reset();
    tile_backend_install(mock_backend);
    tile_put(1, 1, 66);
    assertEqual(bk_calls[0], 1);
    tile_set_origin(0, 3);
    assertEqual(shadow[1 * COLS + 1], 255);
    tile_put(1, 1, 66);                        /* the same cell, a new place */
    assertEqual(bk_calls[0], 2);
    assertEqual(bk_draw_args[3], 4);
    assertEqual(bk_calls[4] > 0, 1);           /* and the backend forgot its state */
}

static void test_init_resets_the_origin(void)
{
    reset();
    tile_backend_install(mock_backend);
    tile_set_origin(9, 9);
    tile_init(COLS, ROWS, shadow);
    tile_backend_install(mock_backend);
    tile_put(1, 2, 66);
    assertEqual(bk_draw_args[2], 1);
    assertEqual(bk_draw_args[3], 2);
}

static void test_origin_on_the_generic_console(void)
{
    static const uint8_t m[2] = {65, 66};

    reset();
    tile_set_origin(4, 6);
    tile_put(1, 1, 67);
    assertEqual(mock_screen[7 * COLS + 5], 67);
    tile_map(0, 0, 2, 1, m, 2);
    assertEqual(mock_screen[6 * COLS + 4], 65);
    assertEqual(mock_screen[6 * COLS + 5], 66);
}

static void test16_origin(void)
{
    static const uint16_t m[2] = {0x140, 0x141};

    reset16();
    tile_backend_install(mock_backend);
    tile_set_origin(3, 5);
    tile16_put(2, 1, 0x150);
    assertEqual(bk_draw_args[2], 5);
    assertEqual(bk_draw_args[3], 6);
    assertEqual(shadow16[1 * COLS + 2], 0x150);
    runs_reset();
    tile16_map(0, 0, 2, 1, m, 2);
    assertEqual(run_x(0), 3);
    assertEqual(run_y(0), 5);
    assertEqual(run_n(0), 2);
    tile16_init(COLS, ROWS, shadow16);         /* back to the top left */
    tile_backend_install(mock_backend);
    tile16_put(2, 1, 0x150);
    assertEqual(bk_draw_args[2], 2);
    assertEqual(bk_draw_args[3], 1);
}

/* ---- tile_clear */

static void test_clear_fills_the_rectangle(void)
{
    uint8_t i, bad = 0;

    reset();
    tile_init(8, 5, shadow);
    tile_backend_install(mock_backend);
    memset(bk_calls, 0, sizeof(bk_calls));
    tile_clear(70);
    assertEqual(bk_calls[0], 40);
    for (i = 0; i < 40; ++i)
        if (shadow[i] != 70)
            ++bad;
    assertEqual(bad, 0);
    assertEqual(bk_draw_args[2], 7);               /* the last cell drawn */
    assertEqual(bk_draw_args[3], 4);
    tile_clear(70);                                /* it forgets the screen first */
    assertEqual(bk_calls[0], 80);
}

static void test_clear_follows_the_origin(void)
{
    reset();
    tile_init(3, 2, shadow);
    tile_backend_install(mock_backend);
    tile_set_origin(10, 20);
    memset(bk_calls, 0, sizeof(bk_calls));
    tile_clear(71);
    assertEqual(bk_calls[0], 6);
    assertEqual(bk_draw_args[2], 12);
    assertEqual(bk_draw_args[3], 21);
}

static void test_clear_refuses_what_it_cannot_draw(void)
{
    reset();
    tile_init(4, 4, shadow);
    tile_backend_install(mock_backend);
    memset(bk_calls, 0, sizeof(bk_calls));
    tile_clear(300);                               /* not an 8 bit id */
    assertEqual(bk_calls[0], 0);
    tile_clear(255);                               /* the reserved one */
    assertEqual(bk_calls[0], 0);
}

static void test_clear_on_the_generic_console(void)
{
    reset();
    tile_init(4, 3, shadow);
    tile_clear(66);
    assertEqual(mock_draws, 12);
    assertEqual(mock_screen[2 * COLS + 3], 66);
    assertEqual(mock_screen[3 * COLS], 0);         /* below the rectangle: untouched */
}

static void test16_clear(void)
{
    uint8_t i, bad = 0;

    reset16();
    tile16_init(6, 4, shadow16);
    tile_backend_install(mock_backend);
    memset(bk_calls, 0, sizeof(bk_calls));
    tile_clear(0x140);
    assertEqual(bk_calls[0], 24);
    for (i = 0; i < 24; ++i)
        if (shadow16[i] != 0x140)
            ++bad;
    assertEqual(bad, 0);
    assertEqual(bk_draw_args[0], 0x40);
    assertEqual(bk_draw_args[1], 0x01);
    assertEqual(bk_draw_args[2], 5);
    assertEqual(bk_draw_args[3], 3);
    tile_clear(0x140);                             /* the screen is forgotten first */
    assertEqual(bk_calls[0], 48);
    tile_clear(0xFFFF);                            /* the reserved id */
    assertEqual(bk_calls[0], 48);
}

int main(int argc, char *argv[])
{
    suite_setup("tile");
    suite_add_test(test_init_marks_unknown);
    suite_add_test(test_put_draws_once);
    suite_add_test(test_put_edges);
    suite_add_test(test_put_255_never_drawn);
    suite_add_test(test_map_draws_all_then_none);
    suite_add_test(test_map_only_changes);
    suite_add_test(test_map_stride_and_skip);
    suite_add_test(test_map_empty);
    suite_add_test(test_invalidate_repaints);
    suite_add_test(test_put_then_map_agree);
    suite_add_test(test_caps);
    suite_add_test(test_backend_swap);
    suite_add_test(test_backend_slots);
    suite_add_test(test_init_selects_generic);
    suite_add_test(test_art_ranges_are_16_bit);
    suite_add_test(test_generic_art_refuses_ids_above_255);
    suite_add_test(test16_init_marks_unknown);
    suite_add_test(test16_put_draws_once_and_says_the_id);
    suite_add_test(test16_the_diff_sees_the_top_byte);
    suite_add_test(test16_0xffff_is_never_drawn);
    suite_add_test(test16_invalidate);
    suite_add_test(test16_corners);
    suite_add_test(test16_generic_backend_ignores_ids_above_255);
    suite_add_test(test_define_places_art);
    suite_add_test(test_define_ignores_bad_ids);
    suite_add_test(test_defineset);
    suite_add_test(test_short_table_udgs_only);
    suite_add_test(test_short_table_font_only);
    suite_add_test(test_table_across_both);
    suite_add_test(test_bad_table_ranges);
    suite_add_test(test_flush_tells_console_once);
    suite_add_test(test_flush_failure_stays_pending);
    suite_add_test(test_no_table_no_colour);
    suite_add_test(test_attr_applied_at_draw);
    suite_add_test(test_attr_set_only_on_change);
    suite_add_test(test_attr_sets_only_changed_half);
    suite_add_test(test_attr_range);
    suite_add_test(test_attr_in_map);
    suite_add_test(test_invalidate_forgets_colour);
    suite_add_test(test_forget_colour);
    suite_add_test(test_attr_table_replaced);
    suite_add_test(test_run_one_per_row);
    suite_add_test(test_run_split_by_an_unchanged_cell);
    suite_add_test(test_run_split_by_255);
    suite_add_test(test_run_ends_at_the_row_end_and_resumes);
    suite_add_test(test_run_second_map_is_silent);
    suite_add_test(test_run_stride);
    suite_add_test(test_run_long_row_is_split);
    suite_add_test(test_run_draw_fallback);
    suite_add_test(test_run_fallback_on_the_generic_backend);
    suite_add_test(test16_map_runs);
    suite_add_test(test16_map_diff_sees_each_byte);
    suite_add_test(test16_map_ffff_leaves_a_cell);
    suite_add_test(test16_map_stride_is_in_ids);
    suite_add_test(test16_map_split_and_resume);
    suite_add_test(test16_map_long_row);
    suite_add_test(test16_map_fallback_draws);
    suite_add_test(test_run_255_leaves_a_drawn_cell);
    suite_add_test(test16_map_ffff_leaves_a_drawn_cell);
    suite_add_test(test_origin_moves_put);
    suite_add_test(test_origin_moves_map);
    suite_add_test(test_origin_set_forgets_the_screen);
    suite_add_test(test_init_resets_the_origin);
    suite_add_test(test_origin_on_the_generic_console);
    suite_add_test(test16_origin);
    suite_add_test(test_clear_fills_the_rectangle);
    suite_add_test(test_clear_follows_the_origin);
    suite_add_test(test_clear_refuses_what_it_cannot_draw);
    suite_add_test(test_clear_on_the_generic_console);
    suite_add_test(test16_clear);
    return suite_run();
}
