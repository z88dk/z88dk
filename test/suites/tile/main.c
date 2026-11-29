#include <stdint.h>
#include <string.h>
#include <tile.h>
#include "test.h"

#define COLS 32
#define ROWS 24

extern uint8_t  mock_screen[COLS * ROWS];
extern uint16_t mock_draws;
extern uint8_t  mock_raw;
extern uint8_t  mock_attr[COLS * ROWS];
extern uint8_t  mock_backend[];
extern uint8_t  bk_calls[5];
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
    tile_map(3, 2, 3, 1, row, 3);              /* the first is already there */
    assertEqual(bk_calls[0], 3);
    assertEqual(bk_draw_args[0], 71);
    assertEqual(bk_draw_args[2], 5);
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
    return suite_run();
}
