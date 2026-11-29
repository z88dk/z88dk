; Tile backend for TMS9918 graphics II (mode 2): the screen is a tilemap, so
; drawing a cell is one write to the pattern name table.
;
; enter: a = id, c = x, b = y

    MODULE  tms_tile_mode2_draw

    SECTION code_video_vdp
    PUBLIC  __tms9918_tile_mode2_draw

    EXTERN  __tms9918_pattern_name
    EXTERN  asm_vdp_vpoke

__tms9918_tile_mode2_draw:
    ld      e,a                 ; the value to write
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
