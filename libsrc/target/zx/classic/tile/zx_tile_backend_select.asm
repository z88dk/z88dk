; Choose the tile backend for the screen the console is in.
;
; ZX Spectrum: always the ZX cell layout.
; SAM: from the console's screen mode (__zx_screenmode):
;      0 = mode 1  ZX cell layout
;      1 = mode 2  1bpp with an attribute for each pixel row
;      2 = mode 3  no tile backend, the generic console one
;      3 = mode 4  4bpp
;
; tile_init calls this, and so does start-up, so the tile calls work before
; tile_init. A mode set after tile_init needs tile_init (or this) called again.

    MODULE  zx_tile_backend_select

    SECTION code_clib
    PUBLIC  tile_backend_select

    EXTERN  asm_tile_backend_install
    EXTERN  __zx_tile_backend
  IF    FORsam
    EXTERN  __zx_screenmode
    EXTERN  __sam_tile_mode2_backend
    EXTERN  __sam_tile_mode4_backend
    EXTERN  __tile_backend_generic
  ENDIF

tile_backend_select:
  IF    FORsam
    ld      a,(__zx_screenmode)
    ld      hl,__zx_tile_backend
    and     a
    jr      z,install
    ld      hl,__sam_tile_mode2_backend
    dec     a
    jr      z,install
    ld      hl,__tile_backend_generic
    dec     a
    jr      z,install
    ld      hl,__sam_tile_mode4_backend
install:
    jp      asm_tile_backend_install
  ELSE
    ld      hl,__zx_tile_backend
    jp      asm_tile_backend_install
  ENDIF

    SECTION code_crt_init

    call    tile_backend_select
