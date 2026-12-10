; Tile backend for the Pasopia 7: define (upload tiles to the art in the video RAM).  A file of its own, so a program that registers its art
; (tile_art_table) and never defines it can redirect __pasopia7_tile_define to l_ret and not link it:
;   #pragma redirect __pasopia7_tile_define = l_ret

    MODULE  pasopia7_tile_define
    SECTION code_tile
    PUBLIC  __pasopia7_tile_define

    EXTERN  __tile_nat_art
    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  __tile_nat_stride
    EXTERN  __tile_nat_define
    EXTERN  __pasopia_page
    EXTERN  l_push_di
    EXTERN  l_pop_ei

    INCLUDE "target/pasopia7/def/pasopia7.h"

    defc    PL_B = $11
    defc    PL_R = $22
    defc    PL_G = $44
    defc    DOT_MODE = $08

; Define tiles. Art in the RAM: the generic copy into the table. Art in the video RAM: each tile's three planes are uploaded to the
; atlas.
__pasopia7_tile_define:
    ld      a,(__tile_nat_stride)
    cp      24
    jp      z,__tile_nat_define
    ld      a,b
    or      c
    ret     z
    ld      (d_id),de
    ld      (d_n),bc
    ld      a,(__pasopia_page)
    ld      (d_page),a
    ld      de,(__tile_nat_first)
    ld      (d_first),de
    ld      de,(__tile_nat_n)
    ld      (d_count),de
    ld      de,(__tile_nat_art)
    ld      (d_art),de
    call    l_push_di
d_loop:
    push    hl                  ; the tile's art
    ld      hl,(d_id)
    ld      de,(d_first)
    or      a
    sbc     hl,de               ; the index
    jr      c,d_skip
    push    hl
    ld      de,(d_count)
    sbc     hl,de
    pop     hl
    jr      nc,d_skip
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; * 8
    ld      de,(d_art)
    add     hl,de
    ld      (d_dest),hl
    pop     hl
    ld      a,(d_page)
    or      4
    out     (MEM_MODE),a
    ld      a,DOT_MODE
    out     (DISP_CTRL),a
    ld      de,(d_dest)
    ld      a,PL_B
    out     (VRAM_PLANE),a
    ld      bc,8
    ldir
    ld      de,(d_dest)
    ld      a,PL_R
    out     (VRAM_PLANE),a
    ld      bc,8
    ldir
    ld      de,(d_dest)
    ld      a,PL_G
    out     (VRAM_PLANE),a
    ld      bc,8
    ldir
    ld      a,(d_page)
    out     (MEM_MODE),a
    jr      d_next
d_skip:
    pop     hl
    ld      de,24
    add     hl,de
d_next:
    ld      de,(d_id)
    inc     de
    ld      (d_id),de
    ld      de,(d_n)
    dec     de
    ld      (d_n),de
    ld      a,d
    or      e
    jr      nz,d_loop
    call    l_pop_ei
    ret


    ; the variables are in the code (low RAM), as the window hides $8000-$BFFF
d_page:     defb    0
d_first:    defw    0
d_count:    defw    0
d_art:      defw    0
d_id:       defw    0
d_n:        defw    0
d_dest:     defw    0
