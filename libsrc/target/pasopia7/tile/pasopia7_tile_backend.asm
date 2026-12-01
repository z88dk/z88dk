; The backend for the Pasopia 7's colour planes, as a block of jps for
; tile_backend_install

    MODULE  pasopia7_tile_backend

    SECTION code_tile
    PUBLIC  __pasopia7_tile_backend

    EXTERN  __pasopia7_tile_draw
    EXTERN  __pasopia7_tile_glyph
    EXTERN  __pasopia7_tile_run
    EXTERN  __pasopia7_tile_draw_art
    EXTERN  __pasopia7_tile_define
    EXTERN  __tile_nat_art_table
    EXTERN  __tile_nat_flush
    EXTERN  __tile_nat_forget

; hl = table, de = first id, bc = n
; hl = table, de = first id, bc = n: a table inside the window is the video RAM's (8 bytes a plane a tile), else the RAM's (24 bytes a tile)
pasopia7_art:
    ld      a,h
    sub     $80
    cp      $40
    ld      a,24
    jr      nc,ram_art
    ld      a,8
ram_art:
    jp      __tile_nat_art_table

pasopia7_caps:
    ld      hl,caps
    ret


; The tile engine's row multiply for this backend's width: hl = b * 40 (a = the columns, which the program gives as 40: a rectangle of another width
; must not use this backend). Exported as asm_tile_rowmul, which is what the engine calls, so the generic routine (tile_rowmul.asm) is not linked.
pasopia7_rowmul40:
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
    defc    asm_tile_rowmul = pasopia7_rowmul40

    SECTION rodata_tile

__pasopia7_tile_backend:
    jp      __pasopia7_tile_draw
    jp      pasopia7_art
    jp      __pasopia7_tile_define
    jp      __tile_nat_flush
    jp      __tile_nat_forget
    jp      pasopia7_caps
    jp      __pasopia7_tile_run
    jp      __pasopia7_tile_draw_art        ; draw_art
    jp      __pasopia7_tile_glyph           ; glyph

caps:
    defb    2                   ; level  = TILE_COLOUR
    defb    6                   ; format = TILE_FMT_PLANAR3
    defb    24                  ; three planes of 8 pixel rows
    defb    4                   ; flags  = TILE_FLAG_VRAM_ART: a table in the window is in the video RAM
