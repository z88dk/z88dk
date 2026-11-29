;
; A stand-in for the library's vdp.inc, for testing the TMS9918 tile backend
; against a VRAM that is an array in RAM. The real one says which port the VDP
; is on; here VDPOUT stores the byte at the VRAM address SETWRT set, and
; advances it, as the VDP does. It preserves every register but a.
;

    EXTERN  __vptr

    defc VDP_DATA = 0x98

MACRO VDPOUT PORT
    push    hl
    ld      hl,(__vptr)
    ld      (hl),a
    inc     hl
    ld      (__vptr),hl
    pop     hl
ENDM
