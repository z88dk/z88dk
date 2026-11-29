; Choose the tile backend for the TMS9918 mode the console is in
; (__tms9918_screen_mode).
;
; Graphics II has two:
;   tile_init   (a = 0) the tilemap: a name table write a cell. Ids of 8 bits,
;               the cheap one, and what a game with 255 tiles or fewer wants. The
;               console is given the mode 1 functions and the font as tiles 32 to
;               127, so text goes through the name table (tms_tile_map_console).
;   tile16_init (a = 1) the pattern copy: the tile is copied into the cell's own
;               pattern, as the console does, so any number of tiles, at a much
;               greater cost a cell.
; Any other mode gets the generic console backend.
;
; tile_init and tile16_init call this, and so does start-up (as tile_init), so
; the tile calls work before the init. A mode set after the init needs the init
; (or this) called again.
;
; enter: a = 0 for tile_init, 1 for tile16_init

    MODULE  tms_tile_backend_select

    SECTION code_video_vdp
    PUBLIC  tile_backend_select

    EXTERN  asm_tile_backend_install
    EXTERN  __tms9918_screen_mode
    EXTERN  __tms9918_tile_map_backend
    EXTERN  __tms9918_tile_copy_backend
    EXTERN  __tms9918_tile_map_console
    EXTERN  __tile_backend_generic
  IF FORspc1000
    EXTERN  __mc6847_mode
    EXTERN  __mc6847_tile_backend
  ENDIF

tile_backend_select:
    ld      b,a
  IF FORspc1000
    ; the SPC-1000 has an MC6847 as well: its hires mode (1) has its own backend
    ld      a,(__mc6847_mode)
    cp      1
    jr      nz,tms
    ld      hl,__mc6847_tile_backend
    jp      asm_tile_backend_install
tms:
  ENDIF
    ld      a,(__tms9918_screen_mode)
    cp      2
    jr      nz,generic
    bit     0,b
    jr      nz,copy
    ld      hl,__tms9918_tile_map_backend
    call    asm_tile_backend_install
    jp      __tms9918_tile_map_console  ; and text goes through the name table too
copy:
    ld      hl,__tms9918_tile_copy_backend
    jp      asm_tile_backend_install
generic:
    ld      hl,__tile_backend_generic
    jp      asm_tile_backend_install

    SECTION code_crt_init

    xor     a                   ; as tile_init
    call    tile_backend_select
