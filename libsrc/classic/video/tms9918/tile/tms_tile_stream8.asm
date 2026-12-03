; Write 8 bytes to the VDP data port, unrolled. The VRAM write address has been
; set (SETWRT) and advances by itself.
;
; Much faster than LDIRVM's loop: no counter, and no flags to test between
; bytes. A byte every 24 T-states (26 on a memory mapped VDP) is 6.7us at
; 3.58MHz, comfortably over what a TMS9918 needs between accesses.
;
; enter: hl = the 8 bytes
; exit:  hl = hl + 8
; uses:  af, bc (when the VDP data port is a 16 bit one)

    MODULE  tms_tile_stream8

    SECTION code_video_vdp
    PUBLIC  __tms9918_tile_stream8

    INCLUDE "classic/video/tms9918/vdp.inc"

__tms9918_tile_stream8:
IF  VDP_DATA>=256
    ld      bc,VDP_DATA
ENDIF
    ld      a,(hl)
    VDPOUT  (VDP_DATA)
    inc     hl
    ld      a,(hl)
    VDPOUT  (VDP_DATA)
    inc     hl
    ld      a,(hl)
    VDPOUT  (VDP_DATA)
    inc     hl
    ld      a,(hl)
    VDPOUT  (VDP_DATA)
    inc     hl
    ld      a,(hl)
    VDPOUT  (VDP_DATA)
    inc     hl
    ld      a,(hl)
    VDPOUT  (VDP_DATA)
    inc     hl
    ld      a,(hl)
    VDPOUT  (VDP_DATA)
    inc     hl
    ld      a,(hl)
    VDPOUT  (VDP_DATA)
    inc     hl
    ret
