/*
 *  Tile engine demo
 *
 *  A landscape (water, sand, grass, trees, houses, roads) drawn with the
 *  portable <tile.h> engine. Works on any classic target built with
 *  --generic-console, through the generic console backend. The ZX Spectrum and
 *  the SAM have native backends, which write the screen directly.
 *
 *    w a s d   scroll the map
 *    p         scroll by itself, bouncing round the world (try it with t)
 *    t         switch between the tile engine and plain gotoxy + fputc_cons
 *    1 2 3 4   (SAM) change the screen mode; the engine picks that mode's backend
 *    1 2       (MSX, SVI, Adam, ...) TMS9918 mode 1 or 2: mode 2 is a tilemap and
 *              gets the name table backend, mode 1 the generic console one
 *    q         quit
 *
 *  The status line shows the drawing method, a frame counter and, on the SAM and
 *  ZX Spectrum, how many frames a second it is managing.
 *
 *  The landscape is made once, as a world bigger than the screen, and the screen
 *  is a window into it: tile_map is given the window's first cell and the
 *  world's width as the stride. Scrolling therefore costs the engine and nothing
 *  else, and the rate with p is the real rate of a scrolling map. Only the
 *  water, which ripples every fourth frame, is changed between frames, so with
 *  the engine and the map still only the water is redrawn: leave it alone and
 *  watch the rate. Press t for plain console output, which draws every cell
 *  every frame. Scrolling changes nearly every cell, so then the engine draws
 *  the whole screen as well.
 *
 *  The status line is printed every 16 frames with the engine, as text costs the
 *  console's glyph drawing for every character. All the water ripples; build
 *  with -DRIPPLE_MASK=7 to ripple one cell in eight.
 *
 *  The art has to be in the format the backend asks for (tile_getcaps()). The
 *  demo has one 1bpp picture and one colour for each tile, and builds the rest:
 *  a ZX attribute byte for the ZX and SAM mode 1, an attribute for each pixel
 *  row for SAM mode 2 (so trees get brown trunks and houses red roofs there
 *  and in mode 4), and 4 bit pixels for SAM mode 4. The colours are the ZX ones
 *  (a SAM's default palette follows them; I have not seen it on one).
 *
 *  The tiles are UDGs (ids 128..) on the generic console backend. A console that
 *  cannot take them shows the letters a..h instead; a console without colour
 *  shows the same in one colour.
 *
 *  The TMS9918 targets are built to start in graphics II (-DTMS_MODE=2). The
 *  demo uses the 8 bit engine, which there is a tilemap: a cell is one write to
 *  the name table, and the art is uploaded to VRAM (the engine keeps no copy of
 *  it, so it is defined again whenever the mode is set). tile_init also gives
 *  the console the mode 1 printer, so text goes through the name table too: the
 *  status line and plain console output share the screen with the tiles, and the
 *  console font is the tiles 32 to 127 (these tiles are 128 up). The text keeps
 *  the colour the console had when tile_init ran, as in mode 1. A game with over
 *  255 tiles uses tile16_*, which copies each tile into the cell's pattern as the
 *  console does in graphics II.
 *
 *  Memory: the screen is at most VIEW_W x VIEW_H cells (40 x 22), the world
 *  WORLD_W x WORLD_H (64 x 32); -D changes them. The engine needs a byte a cell
 *  of the screen for what is on it, the world a byte a cell: about 3K at the
 *  default, 0.9K for a 40 x 22 world with nothing to scroll. That does not fit a
 *  machine with 4K of RAM once the machine's own use and the stack are taken
 *  out, so the Makefile gives the PV-2000 and the Sord M5 (4K each) a 32 x 22
 *  screen and a 36 or 40 x 24 world: 2.1K of data, leaving the PV-2000 about
 *  475 bytes of stack. A ColecoVision cartridge has 1K of RAM in all, which
 *  cannot hold the demo (the engine's record of the screen alone is 0.5K or
 *  more), so Coleco is built for the Adam, which has 64K.
 *
 *  Build for several targets with: make -C examples/console tiledemo
 */

#include <conio.h>
#include <stdint.h>
#include <stdio.h>
#include <ctype.h>
#include <string.h>
#include <sys/ioctl.h>
#include <tile.h>
#ifdef __AQUARIUSPLUS__
#include <arch/aqplus.h>
#endif

#if defined(__SAM__) || defined(__SPECTRUM) || defined(__ZXNEXT)
#include <time.h>
#define HAVE_CLOCK              /* clock() counts the 50Hz frame interrupt */
#define TICKS_PER_SECOND 50
#endif

#ifndef VIEW_W
#define VIEW_W 40
#endif
#ifndef VIEW_H
#define VIEW_H 22
#endif
#ifndef WORLD_W
#define WORLD_W 64
#endif
#ifndef WORLD_H
#define WORLD_H 32
#endif
#ifndef RIPPLE_MASK
#define RIPPLE_MASK 0   /* every water cell ripples; 7 = one in eight, 15 = one in sixteen */
#endif

#if WORLD_W < VIEW_W || WORLD_H < VIEW_H
#error the world must be at least as big as the screen
#endif

/* WATER does not move; a rippling cell is RIPPLE_A or RIPPLE_B and swaps */
enum { WATER, RIPPLE_A, RIPPLE_B, SAND, GRASS, TREE, HOUSE, ROAD, BLANK, NTILES };

/* 8x8 art, one byte a pixel row, bit 7 on the left */
static const uint8_t art[NTILES][8] = {
    { 0x00, 0x66, 0x99, 0x00, 0x00, 0x66, 0x99, 0x00 },   /* water */
    { 0x00, 0x66, 0x99, 0x00, 0x00, 0x66, 0x99, 0x00 },   /* rippling water */
    { 0x00, 0xCC, 0x33, 0x00, 0x00, 0xCC, 0x33, 0x00 },   /* rippling water, other phase */
    { 0x55, 0x00, 0xAA, 0x00, 0x55, 0x00, 0xAA, 0x00 },   /* sand */
    { 0x00, 0x10, 0x00, 0x44, 0x00, 0x08, 0x20, 0x00 },   /* grass */
    { 0x18, 0x3C, 0x7E, 0xFF, 0x7E, 0x18, 0x18, 0x18 },   /* tree */
    { 0x18, 0x3C, 0x7E, 0xFF, 0xFF, 0xC3, 0xDB, 0xFF },   /* house */
    { 0xFF, 0x00, 0x00, 0x18, 0x18, 0x00, 0x00, 0xFF },   /* road */
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 },   /* nothing: for the cells the landscape does not cover */
};

/* ink | paper << 4, conio colours */
static const uint8_t colour[NTILES] = {
    CYAN  | (BLUE << 4),
    CYAN  | (BLUE << 4),
    CYAN  | (BLUE << 4),
    BROWN | (BLACK << 4),
    GREEN | (BLACK << 4),
    GREEN | (BLACK << 4),
    RED   | (BLACK << 4),
    WHITE | (BLACK << 4),
    BLACK | (BLACK << 4),
};

#define UDG_FIRST    128                 /* the ids of the tiles as UDGs */
#define LETTER_FIRST 'a'                 /* and as letters, if the console has none */

#ifndef SHADOW_H
#define SHADOW_H VIEW_H
#endif
static uint8_t shadow[VIEW_W * SHADOW_H];  /* the engine's record of the screen */
static uint8_t world[WORLD_W * WORLD_H]; /* the ids to draw */
#ifdef TMS_MODE
#define ART_BYTES 16                     /* graphics II keeps the art in VRAM; the 8 byte generic tiles fit too */
#else
#define ART_BYTES 32                     /* the biggest format, SAM mode 4 */
#endif
static uint8_t art_table[NTILES * ART_BYTES];   /* the art, in the backend's format */
static uint8_t attrs[NTILES];            /* the colours, for the generic console, from id_first up */
static uint8_t id_first;                 /* the id of the first tile */

static unsigned int vw, vh;              /* the tiles' size in cells */
static unsigned int status_row;          /* where the status line is */
static unsigned int engine_rows;         /* the rows the engine owns: the tiles' and any rows below them */
static unsigned int wx, wy;              /* where the screen is in the world */
static unsigned int max_x, max_y;        /* how far it can go */
static unsigned int frame;

/* The first cell of the window the screen shows */
#define WINDOW (world + wy * WORLD_W + wx)

/* A cheap hash of a world position */
static uint8_t hash(unsigned int x, unsigned int y)
{
    uint16_t h = (uint16_t)(x * 251u) ^ (uint16_t)(y * 113u);

    h ^= h >> 5;
    h *= 37;
    h ^= h >> 7;
    return (uint8_t)h;
}

/* The landscape: blocks of terrain with roads and some buildings */
static uint8_t terrain(unsigned int x, unsigned int y)
{
    uint8_t land = hash(x >> 2, y >> 2) & 15;
    uint8_t h = hash(x, y);

    if (land < 4)
        return (h & RIPPLE_MASK) ? WATER : ((h & 8) ? RIPPLE_B : RIPPLE_A);
    if (land < 5)
        return SAND;
    if ((x & 15) == 0 || (y & 11) == 0)
        return ROAD;
    if (h < 40)
        return TREE;
    if (h < 60 && land > 9)
        return HOUSE;
    return GRASS;
}

/* Make the world, once (and again if the ids change) */
static void make_world(void)
{
    unsigned int x, y;
    uint8_t *p = world;

    for (y = 0; y < WORLD_H; ++y)
        for (x = 0; x < WORLD_W; ++x)
            *p++ = id_first + terrain(x, y);
}

/* The water on the screen ripples: swap the two phases. Nothing else is touched. */
static void ripple(void)
{
    uint8_t a = id_first + RIPPLE_A;
    unsigned int sum = 2u * a + 1;       /* the two ids are a and a + 1 */
    unsigned int x, y;
    uint8_t *p;
    uint8_t v;

    for (y = 0; y < vh; ++y) {
        p = WINDOW + y * WORLD_W;
        for (x = vw; x; --x) {
            v = *p;
            if ((uint8_t)(v - a) < 2)
                *p = sum - v;
            ++p;
        }
    }
}

/* The old way: position the cursor and print every cell */
static void draw_plain(unsigned int y)
{
    unsigned int x;
    uint8_t id, a;
    const uint8_t *p = WINDOW + y * WORLD_W;

    for (x = 0; x < vw; ++x) {
        id = *p++;
        a = attrs[id - id_first];
        textcolor(a & 15);
        textbackground(a >> 4);
        gotoxy(x, y);
        fputc_cons(id);
    }
}

/* conio colour (0..7) -> ZX / SAM colour */
static const uint8_t zxcol[8] = { 0, 1, 4, 5, 2, 3, 6, 7 };

/* ink | paper << 4 in conio colours -> a ZX attribute byte */
static uint8_t cell_attr(uint8_t a)
{
    return (zxcol[(a >> 4) & 7] << 3) | zxcol[a & 7];
}

/* conio colour -> TMS9918 colour (1 is black; 0 would be transparent) */
static const uint8_t tmscol[16] = { 1, 4, 12, 7, 6, 13, 10, 14, 14, 5, 3, 7, 9, 13, 11, 15 };

/* The colour of a pixel row of a tile, for the formats that have one for each */
static uint8_t row_colour(unsigned int tile, unsigned int r)
{
    if (tile == TREE && r >= 5)
        return BROWN | (BLACK << 4);            /* the trunk */
    if (tile == HOUSE && r >= 3)
        return LIGHTGRAY | (BLACK << 4);        /* the walls: the roof stays red */
    return colour[tile];
}

/* conio colour -> the MZ-800 console's pen (0 black, 1 red, 2 green, 3 white: its own table) */
static const uint8_t mzpen[16] = { 0, 1, 2, 2, 1, 1, 2, 3, 0, 1, 2, 3, 1, 1, 3, 3 };

static uint8_t reverse_bits(uint8_t b)
{
    uint8_t r = 0, i;

    for (i = 0; i < 8; ++i) {
        r = (r << 1) | (b & 1);
        b >>= 1;
    }
    return r;
}

static uint8_t lsb_left;                 /* the backend's art has the left pixel in bit 0 */

/* One tile in the format a native backend wants */
static void native_tile(uint8_t format, unsigned int t, uint8_t *buf)
{
    unsigned int r, k;
    uint8_t a, ink, paper, bits;

    switch (format) {
    case TILE_FMT_ZXCELL:                       /* 8 pixel rows, an attribute */
        memcpy(buf, art[t], 8);
        buf[8] = cell_attr(colour[t]);
        break;
    case TILE_FMT_1BPP_ROWATTR:                 /* 8 pixel rows, an attribute for each */
        memcpy(buf, art[t], 8);
        for (r = 0; r < 8; ++r)
            buf[8 + r] = cell_attr(row_colour(t, r));
        break;
    case TILE_FMT_1BPP_ROWCOL:                  /* 8 pixel rows, a TMS9918 colour byte for each */
        memcpy(buf, art[t], 8);
        for (r = 0; r < 8; ++r) {
            a = row_colour(t, r);
            buf[8 + r] = (tmscol[a & 15] << 4) | tmscol[(a >> 4) & 15];
        }
        break;
    case TILE_FMT_PLANAR2:                      /* 2 planes of 8 rows: plane k is bit k of the pen */
        for (k = 0; k < 2; ++k)
            for (r = 0; r < 8; ++r) {
                a = row_colour(t, r);
                ink = mzpen[a & 15];
                paper = mzpen[(a >> 4) & 15];
                bits = art[t][r];
                bits = ((ink >> k) & 1 ? bits : 0) | ((paper >> k) & 1 ? ~bits : 0);
                buf[k * 8 + r] = lsb_left ? reverse_bits(bits) : bits;
            }
        break;
    case TILE_FMT_PLANAR3:                      /* 3 planes of 8 rows: plane k is bit k of the colour */
        for (k = 0; k < 3; ++k)
            for (r = 0; r < 8; ++r) {
                a = row_colour(t, r);
                ink = zxcol[a & 7];
                paper = zxcol[(a >> 4) & 7];
                bits = art[t][r];
                buf[k * 8 + r] = ((ink >> k) & 1 ? bits : 0) | ((paper >> k) & 1 ? ~bits : 0);
            }
        break;
    case TILE_FMT_CHUNKY4:                      /* 8 rows of 4 bytes, 2 pixels a byte */
        for (r = 0; r < 8; ++r) {
            a = row_colour(t, r);
            ink = zxcol[a & 7];
            paper = zxcol[(a >> 4) & 7];
#ifdef __ZXNEXT
            ink = (a & 7) + 1;                  /* the console's tilemap palette: conio colour + 1 */
            paper = ((a >> 4) & 7) + 1;
#endif
#ifdef __AQUARIUSPLUS__
            ink = a & 7;                        /* the tile palette set in setup(): conio colours */
            paper = (a >> 4) & 7;
#endif
            bits = art[t][r];
            for (k = 0; k < 4; ++k) {
                buf[r * 4 + k] = (((bits & 0x80) ? ink : paper) << 4) | ((bits & 0x40) ? ink : paper);
                bits <<= 2;
            }
        }
        break;
    }
}

/* Give the engine the art in the format its backend asks for (after tile_init) */
static void setup(void)
{
    struct tile_caps *c = tile_getcaps();
    void *udgs = (void *)art;
    uint8_t buf[32];
    unsigned int i;

    /* the console's own copy of the art, for the plain way of drawing */
    console_ioctl(IOCTL_GENCON_SET_UDGS, &udgs);

    id_first = UDG_FIRST;
    for (i = 0; i < NTILES; ++i)
        attrs[i] = colour[i];

#ifdef __AQUARIUSPLUS__
    {
        /* the tile palette: entry n is a 12 bit 0RGB word at 2n, 2n + 1; the first 8 are the conio colours */
        static const uint16_t rgb[8] = { 0x000, 0x00A, 0x0A0, 0x0AA, 0xA00, 0xA0A, 0xA50, 0xAAA };

        for (i = 0; i < 8; ++i) {
            IO_VPALSEL = 2 * i;
            IO_VPALDATA = rgb[i] & 255;
            IO_VPALSEL = 2 * i + 1;
            IO_VPALDATA = rgb[i] >> 8;
        }
    }
#endif
    lsb_left = (c->flags & TILE_FLAG_LSB_LEFT) != 0;
    tile_art_table(art_table, UDG_FIRST, NTILES);
    if (c->format == TILE_FMT_1BPP) {           /* the generic console backend */
        for (i = 0; i < NTILES; ++i)
            tile_define(UDG_FIRST + i, art[i]);
        if (tile_flush() != 0)
            id_first = LETTER_FIRST;            /* no UDGs: letters */
        tile_attr_table(attrs, id_first, NTILES);
    } else {                                    /* a native backend: the colour is in the art */
        for (i = 0; i < NTILES; ++i) {
            native_tile(c->format, i, buf);
            tile_define(UDG_FIRST + i, buf);
        }
    }
}

#ifdef TMS_MODE
static int tms_mode = TMS_MODE;

/* Put the console in the mode. Setting it clears the screen and gives the console the
   functions of that mode; tile_init then gives it the name table printer in graphics II. */
static void set_tms_mode(void)
{
    int m = tms_mode;

    console_ioctl(IOCTL_GENCON_SET_MODE, &m);
}
#endif

/* Size the screen, start the engine on it, and make the world in its ids */
static void init_view(void)
{
    unsigned int w, h;

#ifdef TMS_MODE
    set_tms_mode();
#endif
#if defined(__MULTI8__) || defined(__PC88__) || defined(__PASOPIA7__)
    {
        int m = 2;                      /* the colour planes: text mode has no tiles to draw */

        console_ioctl(IOCTL_GENCON_SET_MODE, &m);
    }
#endif
#if defined(__PHC25__) || defined(__MC1000__) || defined(__PC6001__) || defined(__SPC1000__) || defined(__SV8000__)
    {
        int m = 1;                      /* the MC6847's 256 pixel mode: text mode has no tiles to draw */

        console_ioctl(IOCTL_GENCON_SET_MODE, &m);
    }
#endif
#if defined(__AQUARIUSPLUS__)
    {
        int m = 3;                      /* tilemap, with the text layer over it */

        console_ioctl(IOCTL_GENCON_SET_MODE, &m);
    }
#elif defined(__ZXNEXT)
    {
        int m = 64;                     /* the hardware tilemap, 40 columns, a word a cell */

        console_ioctl(IOCTL_GENCON_SET_MODE, &m);
    }
#elif defined(__SPECTRUM)
    cputs("\x01 ");                     /* UDGs and 8x8 cells need the 32 column mode */
#endif
    clrscr();
    screensize(&w, &h);
    vw = w > VIEW_W ? VIEW_W : w;
    vh = (h > VIEW_H + 1 ? VIEW_H + 1 : h) - 1;   /* the last row is the status line */
    status_row = vh;
    engine_rows = vh;
#ifdef __AQUARIUSPLUS__
    engine_rows = h > SHADOW_H ? SHADOW_H : h;   /* the engine covers the whole screen: see clear_screen() */
#endif
    max_x = WORLD_W - vw;
    max_y = WORLD_H - vh;
    if (wx > max_x) wx = max_x;
    if (wy > max_y) wy = max_y;

    tile_init(vw, engine_rows, shadow); /* picks the backend for the screen as it is now */
    setup();
#ifdef __AQUARIUSPLUS__
    /* a hardware tile map is not cleared by anything, so what the rows below the
       landscape show is whatever the video RAM held: say what it is */
    tile_clear(id_first + BLANK);
#endif
    make_world();
}

#ifdef HAVE_CLOCK
static unsigned int fps;                /* frames a second, over the last second or so */
static unsigned int fps_ticks, fps_frames;

/* Called once a frame: every second of clock() works out the rate */
static void measure(void)
{
    unsigned int now = (unsigned int)clock();
    unsigned int dt = now - fps_ticks;

    if (dt >= TICKS_PER_SECOND) {
        fps = (unsigned int)((frame - fps_frames) * (unsigned long)TICKS_PER_SECOND / dt);
        fps_ticks = now;
        fps_frames = frame;
    }
}
#endif

static void status(uint8_t engine, uint8_t autoscroll)
{
    textcolor(WHITE);
    textbackground(BLACK);
    gotoxy(0, status_row);
#ifdef HAVE_CLOCK
    cprintf("%s%s f%u %u fps %u,%u     ", engine ? "ENGINE" : "PLAIN ", autoscroll ? " >" : "  ",
            frame, fps, wx, wy);
#else
    cprintf("%s%s frame %u at %u,%u  ", engine ? "ENGINE" : "PLAIN ", autoscroll ? " >" : "  ",
            frame, wx, wy);
#endif
    tile_forget_colour();               /* cprintf changed the colour */
}

int main(void)
{
    unsigned int y;
    uint8_t engine = 1;
    uint8_t quit = 0;
    uint8_t autoscroll = 0;
    uint8_t changed = 1;                /* something besides the frame counter to show */
    int dx = 1, dy = 1;                 /* the way autoscroll is going */
    int key, mode;

    init_view();
#ifdef HAVE_CLOCK
    fps_ticks = (unsigned int)clock();
#endif

    while (!quit) {
        if (kbhit()) {
            key = tolower(getch());
            changed = 1;
            switch (key) {
            case 'w': if (wy) --wy; break;
            case 's': if (wy < max_y) ++wy; break;
            case 'a': if (wx) --wx; break;
            case 'd': if (wx < max_x) ++wx; break;
            case 'p': autoscroll = !autoscroll; break;
            case 't':
                engine = !engine;
                tile_invalidate();      /* repaint whichever way is next: the plain way
                                           draws over the tiles the shadow remembers */
                break;
#ifdef __SAM__
            case '1': case '2': case '3': case '4':
                mode = key - '0';
                console_ioctl(IOCTL_GENCON_SET_MODE, &mode);
                init_view();
                break;
#endif
#ifdef TMS_MODE
            case '1': case '2':
                tms_mode = key - '0';
                init_view();
                break;
#endif
            case 'q': quit = 1; break;
            }
        }

        if (autoscroll) {               /* a cell a frame, bouncing; down a cell every few */
            if ((wx == 0 && dx < 0) || (wx >= max_x && dx > 0))
                dx = -dx;
            wx += dx;
            if ((frame & 7) == 0) {
                if ((wy == 0 && dy < 0) || (wy >= max_y && dy > 0))
                    dy = -dy;
                wy += dy;
            }
        }

        if (frame && (frame & 3) == 0)
            ripple();

        if (engine) {
            tile_map(0, 0, vw, vh, WINDOW, WORLD_W);
        } else {
            for (y = 0; y < vh; ++y)
                draw_plain(y);
        }

#ifdef HAVE_CLOCK
        measure();
#endif
        if (changed || !engine || (frame & 15) == 0) {
            status(engine, autoscroll);
            changed = 0;
        }
        ++frame;
    }

    clrscr();
    return 0;
}
