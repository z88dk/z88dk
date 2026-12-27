#ifndef _TILE_H
#define _TILE_H

/*
 * Portable 8x8 tile engine for classic z88dk
 *
 * Draws tiles on a cell grid. A shadow map of what is on screen means a cell
 * that has not changed is never redrawn, so the program can say what every
 * cell shows each frame and need keep no copy of the screen of its own. The
 * default backend calls generic_console_printc directly, so any target with the
 * generic console works; other backends replace the cell draw at link time.
 *
 * There are two front ends to the one engine, and the same backends:
 *
 *   tile_*    ids are 8 bits (0..254, 255 is reserved), the shadow is a byte a
 *             cell. For the small machines and the games with few tiles.
 *   tile16_*  ids are 16 bits (0..0xFFFE, 0xFFFF is reserved), the shadow is a
 *             word a cell, as it has to be to tell ids apart. For a game with
 *             more tiles than 255 (SimCity has 345 or 471). Has tile16_put and
 *             tile16_map.
 *
 * Use one of the two in a program. Coordinates are (x, y) in character cells,
 * from the origin (see tile_set_origin). There is no clipping and the routines
 * are not reentrant.
 */

#include <sys/compiler.h>
#include <stdint.h>

/* What a backend can do and which art format it wants */

#define TILE_MONO     0     /* one global ink/paper */
#define TILE_ATTR1    1     /* 1bpp art, one attribute per cell */
#define TILE_COLOUR   2     /* per-pixel colour, format says how */
#define TILE_ATTR_ROWS 3    /* 1bpp art, an attribute for each pixel row of a tile */

#define TILE_FMT_CONSOLE  0 /* ids are console character codes; art is whatever the console already has */
#define TILE_FMT_1BPP     1 /* 8 bytes, one per pixel row, bit 7 on the left */
#define TILE_FMT_ZXCELL   2 /* 9 bytes: 8 pixel rows, then the ZX attribute byte (flash, bright, paper, ink) */
#define TILE_FMT_1BPP_ROWATTR 3 /* 16 bytes: 8 pixel rows, then a ZX attribute byte for each of them */
#define TILE_FMT_CHUNKY4  4 /* 32 bytes: 8 pixel rows of 4 bytes, two 4 bit pixels a byte, left pixel in the high nibble */
#define TILE_FMT_1BPP_ROWCOL 5 /* 16 bytes: 8 pixel rows, then a TMS9918 colour byte for each (ink in the high nibble, paper in the low) */

#define TILE_FMT_PLANAR3  6 /* 24 bytes: the 8 pixel rows of plane 0, then of plane 1, then of plane 2; plane k is bit k of the colour (blue, red, green) */

#define TILE_FMT_PLANAR2  7 /* 16 bytes: the 8 pixel rows of plane 0, then of plane 1; the pen is plane 0 + 2 * plane 1 (MZ-800) */

#define TILE_FMT_1BPP_ATTRS 8 /* 8 bytes a tile, one per pixel row, bit 7 on the left, as in tile_art_table's table: 8 * n bytes of art, then n attribute bytes (MZ-800) */

#define TILE_FMT_CHUNKY2  9 /* 16 bytes: 8 pixel rows of 2 bytes, four 2 bit pixels a byte (the pen 0 to 3), the left pixel in the top bits (PC-8001mkII) */

#define TILE_FLAG_X2      1 /* each art pixel is shown twice across: a tile is 16 hardware pixels wide (Multi 8) */
#define TILE_FLAG_LSB_LEFT 2 /* in the art bytes the leftmost pixel is bit 0, not bit 7 (MZ-800) */
#define TILE_FLAG_VRAM_ART 4 /* art can be kept in the video RAM: see "Art in the video RAM" below (Pasopia 7) */

struct tile_caps {
    uint8_t level;          /* TILE_MONO, TILE_ATTR1, TILE_COLOUR */
    uint8_t format;         /* TILE_FMT_... */
    uint8_t bytes;          /* bytes per tile for tile_define, 0 if art is not passed in */
    uint8_t flags;          /* TILE_FLAG_... */
};

extern struct tile_caps __LIB__ *tile_getcaps(void);

/*
 * Where the tiles are on the screen. Coordinates in every call here are relative
 * to the engine's top left cell, which is the screen's top left unless
 * tile_set_origin says otherwise: a game that scrolls a 32 x 16 map below a status
 * area has tile_init(32, 16, ...) and tile_set_origin(0, 8). It works with every
 * backend, as the engine adds the origin to each cell it asks the backend to draw.
 * The shadow is relative, so setting the origin forgets what is on the screen (the
 * next draws repaint at the new place; nothing is erased at the old one). The
 * origin is in cells and is not clipped. tile_init and tile16_init reset it to
 * (0, 0). Either front end.
 */
extern void __LIB__ tile_set_origin(uint8_t x, uint8_t y) __smallc;
extern void __LIB__ tile_set_origin_callee(uint8_t x, uint8_t y) __smallc __z88dk_callee;
#define tile_set_origin(a,b) tile_set_origin_callee(a,b)

/*
 * Forget the screen and fill the engine's whole rectangle with the tile id, for
 * whichever front end was started last. A hardware tilemap is not cleared by the
 * console or the engine, so the program says what the cells it does not draw
 * show: tile_init(...), then tile_clear(blank). The id is drawn like any other, so
 * it must be a tile the backend has (and for tile_init an 8 bit one).
 */
extern void __LIB__ tile_clear(uint16_t id) __smallc;
extern void __LIB__ tile_clear_callee(uint16_t id) __smallc __z88dk_callee;
#define tile_clear(a) tile_clear_callee(a)

/*
 * Draw a tile from its art, wherever the art is, now: no id, no diff against the
 * shadow, and nothing registered with tile_art_table. For the cells a program
 * makes up as it goes (a cursor, an icon in a colour that depends on the state,
 * a character in a colour) so they go through the same drawing as the rest. The
 * art is in the format tile_getcaps() names (caps.bytes of it), as tile_define
 * takes. The cell is drawn every time; if it is inside the rectangle given to
 * tile_init or tile16_init its shadow is forgotten, so that a later tile_put of
 * the same id draws it again, and a cell outside the rectangle is just drawn
 * (x and y are from the origin as for the other calls and wrap, so a row above
 * the origin is a large y). tile_draw_art goes with tile_init's 8 bit shadow, and
 * tile16_draw_art (below) with tile16_init's; a program has one of them, and links
 * only that one. A backend that cannot do it draws nothing (the draw_art slot, below).
 */
extern void __LIB__ tile_draw_art(uint8_t x, uint8_t y, const void *art) __smallc;
extern void __LIB__ tile_draw_art_callee(uint8_t x, uint8_t y, const void *art) __smallc __z88dk_callee;
#define tile_draw_art(a,b,c) tile_draw_art_callee(a,b,c)

/*
 * tile_draw_art for a backend whose cells have an attribute that is not part of the art
 * (caps level TILE_ATTR1 with format TILE_FMT_1BPP_ATTRS: the MZ-800's): attr is what
 * the backend takes for the cell's colours, and the backend reads it in a. Any other
 * backend ignores it, and tile_draw_art does the same without it.
 */
extern void __LIB__ tile_draw_art_attr(uint8_t x, uint8_t y, const void *art, uint8_t attr) __smallc;
extern void __LIB__ tile_draw_art_attr_callee(uint8_t x, uint8_t y, const void *art, uint8_t attr) __smallc __z88dk_callee;
#define tile_draw_art_attr(a,b,c,d) tile_draw_art_attr_callee(a,b,c,d)

/*
 * Draw a character now: the backend's glyph slot, which writes the 8x8 pixels of a font character in the backend's own format. x and y are
 * the screen's cells: the origin is not added and the shadow is not touched (a character is not a tile of the map; a program that draws one
 * over the map forgets those cells itself). attr is tile_draw_art_attr's (ink in bits 0-2, paper in bits 3-5 for
 * a backend with colour cells; the others draw the glyph their own way). A backend with no glyph slot draws nothing.
 * tile_glyph_font gives the font: 8 bytes a character, character n at font + n * 8 (a table from character 32 is passed as its address
 * minus 256), bit 7 the left pixel.
 */
extern void __LIB__ tile_glyph(uint8_t x, uint8_t y, uint8_t ch, uint8_t attr) __smallc;
extern void __LIB__ tile_glyph_callee(uint8_t x, uint8_t y, uint8_t ch, uint8_t attr) __smallc __z88dk_callee;
#define tile_glyph(a,b,c,d) tile_glyph_callee(a,b,c,d)
extern void __LIB__ tile_glyph_font(const void *font) __z88dk_fastcall;

/* ---- the 8 bit front end */

/* Screen size in cells. shadow is cols*rows bytes owned by the caller. */
extern void __LIB__ tile_init(uint8_t cols, uint8_t rows, uint8_t *shadow) __smallc;
extern void __LIB__ tile_init_callee(uint8_t cols, uint8_t rows, uint8_t *shadow) __smallc __z88dk_callee;
#define tile_init(a,b,c) tile_init_callee(a,b,c)

/* Draw one cell unless the shadow says it is already there */
extern void __LIB__ tile_put(uint8_t x, uint8_t y, uint8_t id) __smallc;
extern void __LIB__ tile_put_callee(uint8_t x, uint8_t y, uint8_t id) __smallc __z88dk_callee;
#define tile_put(a,b,c) tile_put_callee(a,b,c)

/* Draw a w x h rectangle of ids at (x,y); map is the first id, stride the bytes between rows */
extern void __LIB__ tile_map(uint8_t x, uint8_t y, uint8_t w, uint8_t h, const uint8_t *map, uint16_t stride) __smallc;
extern void __LIB__ tile_map_callee(uint8_t x, uint8_t y, uint8_t w, uint8_t h, const uint8_t *map, uint16_t stride) __smallc __z88dk_callee;
#define tile_map(a,b,c,d,e,f) tile_map_callee(a,b,c,d,e,f)

/* Forget the shadow: the next draw repaints everything */
extern void __LIB__ tile_invalidate(void);

/* ---- the 16 bit front end */

/* Screen size in cells. shadow is cols*rows words owned by the caller. */
extern void __LIB__ tile16_init(uint8_t cols, uint8_t rows, uint16_t *shadow) __smallc;
extern void __LIB__ tile16_init_callee(uint8_t cols, uint8_t rows, uint16_t *shadow) __smallc __z88dk_callee;
#define tile16_init(a,b,c) tile16_init_callee(a,b,c)

/* Draw one cell unless the shadow says that id is already there */
extern void __LIB__ tile16_put(uint8_t x, uint8_t y, uint16_t id) __smallc;
extern void __LIB__ tile16_put_callee(uint8_t x, uint8_t y, uint16_t id) __smallc __z88dk_callee;
#define tile16_put(a,b,c) tile16_put_callee(a,b,c)

/* tile_draw_art (above) for the 16 bit shadow: the cell is drawn now, and forgotten in the shadow */
extern void __LIB__ tile16_draw_art(uint8_t x, uint8_t y, const void *art) __smallc;
extern void __LIB__ tile16_draw_art_callee(uint8_t x, uint8_t y, const void *art) __smallc __z88dk_callee;
#define tile16_draw_art(a,b,c) tile16_draw_art_callee(a,b,c)

/* tile_draw_art_attr (above) for the 16 bit shadow */
extern void __LIB__ tile16_draw_art_attr(uint8_t x, uint8_t y, const void *art, uint8_t attr) __smallc;
extern void __LIB__ tile16_draw_art_attr_callee(uint8_t x, uint8_t y, const void *art, uint8_t attr) __smallc __z88dk_callee;
#define tile16_draw_art_attr(a,b,c,d) tile16_draw_art_attr_callee(a,b,c,d)

/*
 * Draw a w x h rectangle of ids at (x,y); map is the first id and stride the
 * ids (not bytes) between rows. Id 0xFFFF leaves a cell alone. A run of changed
 * cells in a row is one call to the backend, which can be cheaper than the same
 * cells one at a time (the SAM pages the screen once, the TMS9918 sets its
 * address once).
 */
extern void __LIB__ tile16_map(uint8_t x, uint8_t y, uint8_t w, uint8_t h, const uint16_t *map, uint16_t stride) __smallc;
extern void __LIB__ tile16_map_callee(uint8_t x, uint8_t y, uint8_t w, uint8_t h, const uint16_t *map, uint16_t stride) __smallc __z88dk_callee;
#define tile16_map(a,b,c,d,e,f) tile16_map_callee(a,b,c,d,e,f)

/* Forget the shadow: the next draw repaints everything */
extern void __LIB__ tile16_invalidate(void);

/*
 * Art, for either front end
 *
 * tile_art_table(table, first, n) registers the caller's memory for n tiles for
 * ids first..first+n-1, and tile_define / tile_defineset copy tiles into it.
 * What a tile is, and how many bytes, is the backend's: see tile_getcaps()
 * (format and bytes).
 *
 * Generic console backend: a tile is 8 bytes, one per pixel row. Ids 32..254 can
 * be defined; they are the console font (32..127) and UDGs (128..255). A program
 * with a few tiles registers only those: ids 128.. need n*8 bytes and leave the
 * console font alone. If the range reaches below 128 the console takes the whole
 * of the font (ids 32..127), so then define all of it; TILE_ART_SIZE is the table
 * for everything. tile_define / tile_defineset only fill the table; tile_flush
 * tells the console. Ids above 255 are not drawn.
 *
 * Native backends (the ZX and SAM screens, TMS9918 graphics II): the art is read
 * straight from the table, in the format caps names, and the colour is in it, so
 * tile_attr_table does nothing. An id outside the registered range is not drawn.
 * On the SAM the table has to be in low memory, as the screen is paged in over
 * the high window while a tile is drawn. On the TMS9918 the table can be in ROM,
 * if it is registered already filled in and tile_define is not used.
 *
 * PC-8801: two backends for the three plane graphics mode (planes are paged over
 * $C000-$FFFF one at a time, so the art table, the doubling table and the code's
 * variables are below $C000). The console's own mode 2 is 80 columns of one byte,
 * and tile_backend_select installs that one (__pc88_tile_backend). A program that
 * wants 40 columns with every pixel shown twice across (TILE_FMT_PLANAR3 with
 * TILE_FLAG_X2, as the Multi 8's) builds the doubling table with
 * __pc88_tile_dbl_init and installs __pc88_tile_backend_x2 with
 * tile_backend_install; -pragma-export:__tile_double_table=<address> puts the table
 * where the program wants it (256 byte aligned, 512 bytes, below $C000).
 *
 * PC-8001mkII (+pc8001): the 320 x 200 mode, 2 bits a pixel, in one plane that is
 * paged over $8000-$BFFF (port $5C in, $5F out): a cell is 8 rows of 2 bytes, 80
 * bytes apart (TILE_FMT_CHUNKY2, 16 bytes), 40 columns by 25 rows. __pc8001_tile_backend
 * is installed with tile_backend_install (the mode is the program's: it is not
 * chosen by tile_backend_select). The art can be anywhere: a tile is copied to
 * a buffer in code_driver (below $8000, with the routine that pages the plane)
 * before the plane goes in. The attribute of a glyph is the pens, ink in bits 0-1
 * and paper in bits 2-3, as the pixels hold them.
 *
 * Art in the video RAM (the Pasopia 7; caps.flags has TILE_FLAG_VRAM_ART): a
 * backend whose screen is memory the CPU reaches through a window can keep the art
 * in the part of that memory the screen does not show, and draw a cell by copying
 * inside it, with no copy of the art in the RAM. The Pasopia 7's table is
 * registered as an address in its window ($8000-$BFFF; a table outside it is in the
 * RAM, 24 bytes a tile): tile_art_table(table, first, n) names the video RAM
 * address of the art, 8 bytes a plane a tile, the same address in each plane. A
 * program that loads the art there itself registers it and does not define it;
 * tile_define uploads a tile's 24 bytes (from RAM outside the window) to it.
 *
 * ZX Next hardware tilemap (a tilemap console mode, 64 to 67): the art is the
 * hardware's own 4bpp tile, 32 bytes (TILE_FMT_CHUNKY4), copied into the tile
 * definitions by tile_define (tile_art_table's table is not used), with the colours
 * in the tilemap palette and palette offset 0. Tiles are 0 to 255: the 512 tile mode
 * is not supported, its definitions would fill the whole 16K bank that the ULA
 * screen and the map share. The layout (40 or 80 columns, a byte or a word a cell,
 * where the map and definitions are) is read from $6B, $6E and $6F when the engine
 * starts and by tile_invalidate; only bank 5 is understood, not bank 7. The console's
 * text is the tiles 32 to 127, so use 128 and up. tile_set_origin places the map by
 * cell; the clip window and scroll registers are the program's.
 *
 * With the console's layout the definitions start at $4C00, so those of the tiles 128
 * to 133 are where the ROM keeps its system variables ($5C00 to $5CB5). While the ROM's
 * interrupt runs it changes those tiles, and defining them changes its variables: keep
 * interrupts off (a .nex starts so, and then clock() stands still), or do not use those
 * ids, or put the definitions elsewhere with $6F, or have RAM at 0 (-zorg=0) and an
 * interrupt handler of the program's own.
 *
 * TMS9918 graphics II has two backends, chosen by the front end:
 *
 *   tile_init    a tilemap: a cell is one write to the name table, and the art
 *                is uploaded to VRAM by tile_define (the backend keeps no copy,
 *                so tile_art_table(0, first, n) only names the ids, 0 to 254, and
 *                a mode change loses the art). A third of the screen holds 256
 *                patterns and a name is 8 bits, so this is for games with 255
 *                tiles or fewer, which is most of them. tile_init also gives the
 *                console the mode 1 printer, so text goes through the name table
 *                too and shares the screen with the tiles: the console font is the
 *                tiles 32 to 127, uploaded with the colour the console has at that
 *                moment (so text colour is fixed, as in mode 1), and your tiles
 *                should be 128 up or below 32. Setting the screen mode again gives
 *                the console that mode's printer back.
 *   tile16_init  a pattern copy: a tile's pattern and colours are copied into the
 *                cell's own pattern slot, as the console does, leaving the name
 *                table one to one, so the console can print text on the same
 *                screen and there is no limit to the number of tiles. The art is
 *                the caller's table (in ROM if it is registered filled in).
 *                Each changed cell is two uploads to VRAM, about two and a half
 *                times what the tilemap costs, and what the VDP allows the CPU
 *                to do while the screen is drawn is the limit on how many a frame.
 */
#define TILE_ART_SIZE  (224 * 8)

extern void __LIB__ tile_art_table(void *table, uint16_t first, uint16_t n) __smallc;
extern void __LIB__ tile_art_table_callee(void *table, uint16_t first, uint16_t n) __smallc __z88dk_callee;
#define tile_art_table(a,b,c) tile_art_table_callee(a,b,c)

extern void __LIB__ tile_define(uint16_t id, const void *art) __smallc;
extern void __LIB__ tile_define_callee(uint16_t id, const void *art) __smallc __z88dk_callee;
#define tile_define(a,b) tile_define_callee(a,b)

extern void __LIB__ tile_defineset(uint16_t first, uint16_t n, const void *art) __smallc;
extern void __LIB__ tile_defineset_callee(uint16_t first, uint16_t n, const void *art) __smallc __z88dk_callee;
#define tile_defineset(a,b,c) tile_defineset_callee(a,b,c)

/*
 * Colour, on the generic console backend. table[id - first] = ink | paper << 4
 * (conio colour numbers) for ids first..first+n-1, owned by the caller; the
 * console's colour is set only when it differs from the last cell drawn. An id
 * outside the range, or no table (the default), leaves colour alone. The ids
 * are characters, so a range that does not fit in a byte registers nothing. If
 * a tile's colour depends on where it is drawn (a cursor, an overlay), define a
 * second id for it.
 */
extern void __LIB__ tile_attr_table(const uint8_t *table, uint16_t first, uint16_t n) __smallc;
extern void __LIB__ tile_attr_table_callee(const uint8_t *table, uint16_t first, uint16_t n) __smallc __z88dk_callee;
#define tile_attr_table(a,b,c) tile_attr_table_callee(a,b,c)

/* Call after anything else changes the console colour (cprintf, textcolor) */
extern void __LIB__ tile_forget_colour(void);

/* 0 if the console took the art, -1 if it cannot (art stays pending) */
extern int __LIB__ tile_flush(void);

/*
 * Backends
 *
 * Everything that touches the screen is done by a backend, reached through a
 * table of eight jps in RAM that tile_init or tile16_init fills. The one
 * installed by default is the generic console one described above. A target
 * library with its own (the SAM's mode 4, TMS9918 graphics II) provides a
 * tile_backend_select, which the init calls with a = 0 (tile_init) or a = 1
 * (tile16_init), and which looks at the current screen mode and loads hl with
 * that mode's backend before jumping to asm_tile_backend_install. A backend
 * that suits one front end better than the other can use a. tile_backend_install
 * does the same from C.
 *
 * A backend is eight jp instructions, in this order, and then its four bytes of
 * caps (struct tile_caps: 28 bytes, copied over the table; nothing is relocated).
 * tile_getcaps returns a pointer to the caps in the table. Ids are 16 bits
 * whichever front end is used:
 *
 *   +0   draw      de = id, c = x, b = y. May destroy every register.
 *   +3   art       hl = table, de = first id, bc = n: register the caller's art
 *   +6   define    hl = art, de = first id, bc = n: define n tiles
 *   +9   flush     hand the art over; return hl = 0, or -1 if it cannot
 *   +12  forget    forget any state kept between draws (the colour last set).
 *                  Called by the invalidates, tile_attr_table and
 *                  tile_forget_colour
 *   +15  run       hl = n 16 bit ids, a = n (1..255), c = x of the first,
 *                  b = y: draw a run of cells along row y. May destroy every
 *                  register. tile_map and tile16_map call it once for each run
 *                  of changed cells in a row (tile_map splits runs at 80 and
 *                  keeps the ids in a buffer that the next run overwrites); the
 *                  put calls use draw. A backend with nothing to gain from a run
 *                  jumps to __tile_run_draw, which calls draw for each cell.
 *   +18  draw_art  hl = the art (caps.bytes of it, in the caps format), c = x,
 *                  b = y, a = the attribute for a backend whose cells have one
 *                  (TILE_ATTR1, tile_draw_art_attr; the others ignore it): draw it now, as draw does an id's tile, without the
 *                  registered art (tile_draw_art calls it, after forgetting the
 *                  cell's shadow). A backend that cannot jumps to
 *                  __tile_draw_art_none, which does nothing.
 *   +21  glyph     hl = the glyph (8 bytes, the font's, bit 7 the left pixel), c = x,
 *                  b = y (screen cells, with no origin), a = the attribute as for draw_art:
 *                  draw the character now, written the way the backend does it
 *                  best (tile_glyph calls it as it is). A backend that
 *                  has none jumps to __tile_glyph_none, which does nothing.
 *   +24  caps      level, format, bytes, flags (struct tile_caps), as data: not
 *                  a jp. A backend whose caps depend on an option can change
 *                  them in the table.
 *
 * The row multiply: tile_put, tile16_put and tile_draw_art find a cell's place in the
 * shadow with asm_tile_rowmul (b = y, a = the columns: hl = y * columns, in the same
 * time for any row for 32, 40, 64 and 80 columns; any other width adds the
 * columns y times). A backend whose width is fixed exports its own as a defc alias
 * to a shorter one, as the Multi 8's, the PC-8801's doubled and the Pasopia 7's
 * do for 40 columns, and the generic one is then not linked; that routine has to
 * be for the width the program gives tile_init, and two backends that export it
 * must not be linked into one program.
 *
 * The art bytes are whatever tile_getcaps() says. The shadow map, clipping and
 * the diff are the engine's and are the same for every backend.
 */
extern void __LIB__ tile_backend_install(const void *backend) __z88dk_fastcall;

#endif
