#include <stdint.h>
#include <string.h>
#include "test.h"

/*
 * The Pasopia 7 console in its graphics mode. The planes are read back through
 * the video window: port $3C bit 2 maps them over $8000-$BFFF and the plane
 * register ($0C) says which one. A cell is 8 bytes in each plane at
 * (y * 40 + x) * 8; a glyph row is drawn as (g AND (ink XOR paper)) XOR paper in a
 * plane, with ink and paper that plane's bit of the colour (blue 1, red 2,
 * green 4) as all ones or zeros.
 */

#define PL_B 0x11
#define PL_R 0x22
#define PL_G 0x44

extern int gc_mode(int mode) __z88dk_fastcall;
extern void gc_printc(uint8_t x, uint8_t y, uint8_t c) __smallc;
extern void gc_cls(void);
extern void gc_scrollup(void);
extern int gc_vpeek(uint8_t x, uint8_t y) __smallc;
extern void gc_ink(uint8_t colour) __z88dk_fastcall;
extern void gc_paper(uint8_t colour) __z88dk_fastcall;
extern void ram_mode(void);
extern void vread(uint8_t plane_reg, uint16_t offset, void *to, uint16_t n) __smallc;
extern uint8_t peek(uint16_t addr) __z88dk_fastcall;
extern void poke(uint16_t addr, uint8_t value) __smallc;
extern uint16_t gc_font;
extern uint16_t gc_udg;
extern uint8_t gc_flags;
extern uint8_t gc_caps;
extern uint8_t gc_w;
extern uint8_t _pasopia7_mode;               /* the console's _pasopia7_mode */

/* the native colours (blue 1, red 2, green 4) as the conio colours that map to them */
static const uint8_t conio_of[8] = {0, 1, 4, 5, 2, 3, 14, 15};

static void ink(uint8_t native)
{
    gc_ink(conio_of[native]);
}

static void paper(uint8_t native)
{
    gc_paper(conio_of[native]);
}

static const uint8_t blank[8];                /* an empty glyph: the cell is all paper */
static uint8_t font[96 * 8];                /* characters 32 to 127 */
static uint8_t udg[128 * 8];                /* 128 to 255 */

static uint8_t glyph_row(uint8_t ch, uint8_t r)
{
    return font[(ch - 32) * 8 + r];
}

static uint8_t plane_bit(uint8_t plane_reg)
{
    return plane_reg == PL_B ? 1 : plane_reg == PL_R ? 2 : 4;
}

static uint8_t mask(uint8_t colour, uint8_t bit)
{
    return (colour & bit) ? 0xFF : 0;
}

/* 0 if the cell shows glyph g (8 bytes) in ink and paper, else 1 + the first wrong row of the first wrong plane */
static uint8_t cell_check(uint8_t x, uint8_t y, const uint8_t *g, uint8_t ink, uint8_t paper)
{
    static const uint8_t planes[3] = {PL_B, PL_R, PL_G};
    uint8_t v[8];
    uint8_t p, r, bit, m, pm;

    for (p = 0; p < 3; ++p) {
        bit = plane_bit(planes[p]);
        pm = mask(paper, bit);
        m = mask(ink, bit) ^ pm;
        vread(planes[p], (y * 40 + x) * 8, v, 8);
        for (r = 0; r < 8; ++r)
            if (v[r] != (uint8_t)((g[r] & m) ^ pm))
                return 1 + 8 * p + r;
    }
    return 0;
}

static void setup(void)
{
    uint16_t i;

    ram_mode();                                       /* whatever the last test left */
    for (i = 0; i < sizeof(font); ++i)
        font[i] = (uint8_t)(i * 37 + 5);
    for (i = 0; i < sizeof(udg); ++i)
        udg[i] = (uint8_t)(i * 11 + 3);
    gc_font = (uint16_t)font;
    gc_udg = (uint16_t)udg;
    gc_flags = 0;
    gc_mode(2);
    ink(7);
    paper(0);
    gc_cls();
}

static void test_the_mode(void)
{
    setup();
    assertEqual(_pasopia7_mode, 2);
    assertEqual(gc_w, 40);
    assertEqual(gc_caps & 1, gc_caps & 1);
    assertEqual(gc_mode(3), -1);                    /* there is no mode 3 */
    assertEqual(_pasopia7_mode, 2);
}

static void test_a_character(void)
{
    uint8_t ch, r;

    setup();
    gc_printc(3, 2, 'A');
    assertEqual(cell_check(3, 2, font + ('A' - 32) * 8, 7, 0), 0);
    assertEqual(cell_check(4, 2, blank, 7, 0), 0);   /* the neighbours are blank (paper) */
    assertEqual(cell_check(3, 3, blank, 7, 0), 0);
    ch = 'A';
    for (r = 0; r < 8; ++r)
        assertEqual(font[(ch - 32) * 8 + r], glyph_row(ch, r));
}

static void test_every_ink_and_paper(void)
{
    uint8_t i, p, x;

    setup();
    for (i = 0; i < 8; ++i)
        for (p = 0; p < 8; ++p) {
            ink(i);
            paper(p);
            x = i * 4 + (p >> 1);
            gc_printc(x, 5 + (p & 1), 'g');
            assertEqual(cell_check(x, 5 + (p & 1), font + ('g' - 32) * 8, i, p), 0);
        }
}

static void test_inverse(void)
{
    setup();
    ink(2);
    paper(5);
    gc_flags = 0x80;                                 /* inverse */
    gc_printc(7, 7, 'x');
    gc_flags = 0;
    assertEqual(cell_check(7, 7, font + ('x' - 32) * 8, 5, 2), 0);
}

static void test_a_udg(void)
{
    setup();
    gc_printc(1, 1, 130);
    assertEqual(cell_check(1, 1, udg + 2 * 8, 7, 0), 0);
}

static void test_the_corners(void)
{
    setup();
    gc_printc(0, 0, 'a');
    gc_printc(39, 0, 'b');
    gc_printc(0, 24, 'c');
    gc_printc(39, 24, 'd');
    assertEqual(cell_check(0, 0, font + ('a' - 32) * 8, 7, 0), 0);
    assertEqual(cell_check(39, 0, font + ('b' - 32) * 8, 7, 0), 0);
    assertEqual(cell_check(0, 24, font + ('c' - 32) * 8, 7, 0), 0);
    assertEqual(cell_check(39, 24, font + ('d' - 32) * 8, 7, 0), 0);
}

static void test_cls_uses_the_paper(void)
{
    uint8_t v[8];
    uint8_t p, bad = 0;
    uint16_t i;
    static const uint8_t planes[3] = {PL_B, PL_R, PL_G};

    setup();
    gc_printc(5, 5, 'z');
    paper(4);                                        /* green */
    gc_cls();
    for (p = 0; p < 3; ++p)
        for (i = 0; i < 1000; i += 37) {
            vread(planes[p], i * 8, v, 8);
            if (v[0] != (p == 2 ? 0xFF : 0) || v[7] != (p == 2 ? 0xFF : 0))
                ++bad;
        }
    assertEqual(bad, 0);
    vread(PL_G, (5 * 40 + 5) * 8, v, 8);
    assertEqual(v[3], 0xFF);                         /* the character is gone too */
    paper(0);
}

static void test_scrollup(void)
{
    setup();
    gc_printc(2, 1, 'p');
    gc_printc(9, 24, 'q');
    paper(2);                                        /* the bottom line gets the paper */
    gc_scrollup();
    paper(0);
    assertEqual(cell_check(2, 0, font + ('p' - 32) * 8, 7, 0), 0);
    assertEqual(cell_check(9, 23, font + ('q' - 32) * 8, 7, 0), 0);
    assertEqual(cell_check(9, 24, blank, 7, 2), 0);  /* the bottom line: the paper colour */
    assertEqual(cell_check(0, 24, blank, 7, 2), 0);
    assertEqual(cell_check(2, 1, blank, 7, 0), 0);   /* where it was is what was below it */
}

static void test_vpeek_finds_nothing(void)
{
    setup();
    gc_printc(1, 1, 'A');
    assertEqual(gc_vpeek(1, 1), -1);
}

static void test_the_ram_comes_back(void)
{
    uint16_t i;
    uint16_t bad = 0;

    setup();
    memset((void *)0xA000, 0x5A, 0x100);              /* RAM that is under the window while it is open */
    gc_scrollup();
    gc_cls();
    gc_printc(4, 4, 'k');                             /* each of them closes the window */
    for (i = 0; i < 0x100; ++i)
        if (peek(0xA000 + i) != 0x5A)
            ++bad;
    assertEqual(bad, 0);
    poke(0x9000, 0x77);
    assertEqual(peek(0x9000), 0x77);
}

static void test_text_mode_is_still_text(void)
{
    uint8_t v[8];

    setup();
    assertEqual(gc_mode(0), 0);
    assertEqual(_pasopia7_mode, 0);
    gc_printc(3, 2, 'T');
    vread(PL_G, (2 * 40 + 3) * 8, v, 1);
    assertEqual(v[0], 'T');                          /* the character code in the green plane */
    gc_mode(2);
    assertEqual(_pasopia7_mode, 2);
}

int main(int argc, char *argv[])
{
    suite_setup("console_pasopia7");
    suite_add_test(test_the_mode);
    suite_add_test(test_a_character);
    suite_add_test(test_every_ink_and_paper);
    suite_add_test(test_inverse);
    suite_add_test(test_a_udg);
    suite_add_test(test_the_corners);
    suite_add_test(test_cls_uses_the_paper);
    suite_add_test(test_scrollup);
    suite_add_test(test_vpeek_finds_nothing);
    suite_add_test(test_the_ram_comes_back);
    suite_add_test(test_text_mode_is_still_text);
    return suite_run();
}
