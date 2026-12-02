; void tile_glyph_font(const void *font) __z88dk_fastcall
;
; The font tile_glyph draws from: 8 bytes a character, character n's glyph at font + n * 8, so a table that starts at character 32 is passed as
; its address minus 256. Bit 7 is the left pixel. The table may be anywhere the backend can read it (a backend that pages the screen over
; $8000-$BFFF reads the glyph with the screen out).

    SECTION code_tile
    PUBLIC  tile_glyph_font
    PUBLIC  _tile_glyph_font
    PUBLIC  asm_tile_glyph_font

    EXTERN  __tile_glyphs

tile_glyph_font:
_tile_glyph_font:
asm_tile_glyph_font:
    ld      (__tile_glyphs),hl
    ret
