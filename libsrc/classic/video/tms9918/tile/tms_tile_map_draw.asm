; Tile backend for TMS9918 graphics II used as a tilemap: drawing a cell is one
; write to the pattern name table, so it is much the cheaper of the two backends.
; A name is 8 bits, so the ids are 0 to 255 (a third of the screen has 256
; patterns, and defining a tile puts it in all three thirds).
;
; enter: de = id, c = x, b = y

    MODULE  tms_tile_map_draw

    SECTION code_video_vdp
    PUBLIC  __tms9918_tile_map_draw

    EXTERN  __tms9918_pattern_name
    EXTERN  asm_vdp_vpoke

__tms9918_tile_map_draw:
    ld      a,d
    and     a
    ret     nz                  ; a name is 8 bits: not drawn
    ld      l,b
    ld      h,0
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; y * 32
    ld      a,l
    or      c
    ld      l,a                 ; + x (x < 32)
    ld      bc,(__tms9918_pattern_name)
    add     hl,bc               ; the cell's entry in the name table
    jp      asm_vdp_vpoke       ; hl = VRAM address, e = value
