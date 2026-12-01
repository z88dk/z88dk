; The backend for the PC-8801's graphics mode with every pixel doubled across (40 columns of two bytes), as a block of jps for
; tile_backend_install, see pc88_tile_draw_x2.asm. The doubling table has to be built first (__pc88_tile_dbl_init).

    MODULE  pc88_tile_backend_x2

    SECTION code_tile
    PUBLIC  __pc88_tile_backend_x2

    EXTERN  __pc88_tile_draw_x2
    EXTERN  __pc88_tile_glyph_x2
    EXTERN  __pc88_tile_run_x2
    EXTERN  __pc88_tile_draw_art_x2
    EXTERN  __tile_nat_art_table
    EXTERN  __tile_nat_define
    EXTERN  __tile_nat_flush
    EXTERN  __tile_nat_forget

pc88_art:
    ld      a,24
    jp      __tile_nat_art_table

pc88_caps:
    ld      hl,caps
    ret


; The tile engine's row multiply for this backend's width: hl = b * 40 (a = the columns, which the program gives as 40: a rectangle of another width
; must not use this backend). Exported as asm_tile_rowmul, which is what the engine calls, so the generic routine (tile_rowmul.asm) is not linked.
pc88_rowmul40:
    ld      l,b
    ld      h,0
    ld      d,h
    ld      e,l
    add     hl,hl
    add     hl,hl
    add     hl,de               ; y * 5
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; * 8
    ret

    PUBLIC  asm_tile_rowmul
    defc    asm_tile_rowmul = pc88_rowmul40

    SECTION rodata_tile

__pc88_tile_backend_x2:
    jp      __pc88_tile_draw_x2
    jp      pc88_art
    jp      __tile_nat_define
    jp      __tile_nat_flush
    jp      __tile_nat_forget
    jp      pc88_caps
    jp      __pc88_tile_run_x2
    jp      __pc88_tile_draw_art_x2         ; draw_art
    jp      __pc88_tile_glyph_x2            ; glyph

caps:
    defb    2                   ; level  = TILE_COLOUR
    defb    6                   ; format = TILE_FMT_PLANAR3
    defb    24                  ; three planes of 8 pixel rows
    defb    1                   ; flags  = TILE_FLAG_X2: each art pixel is shown twice across
