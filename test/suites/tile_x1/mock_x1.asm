; What the X1 and SPC-1500 tile backends need from the rest of the library: the
; backend choice (the target's tile_backend_select, which the generic one is
; filtered out for), and helpers to see and change the three planes behind the
; I/O ports (OUT (C),A with BC the address, $4000-$FFFF).

    SECTION code_user
    PUBLIC  _vget
    PUBLIC  _vput
    PUBLIC  _vclear
    PUBLIC  tile_backend_select

    EXTERN  asm_tile_backend_install
IFDEF SPC1500
    EXTERN  __spc1500_tile_backend
    defc    BACKEND = __spc1500_tile_backend
ELSE
    EXTERN  __x1_tile_backend
    defc    BACKEND = __x1_tile_backend
ENDIF

tile_backend_select:
    ld      hl,BACKEND
    jp      asm_tile_backend_install

; uint8_t vget(uint16_t port) __z88dk_fastcall
_vget:
    ld      b,h
    ld      c,l
    in      l,(c)
    ld      h,0
    ret

; void vput(uint16_t port, uint8_t value) __smallc
_vput:
    ld      hl,2
    add     hl,sp
    ld      a,(hl)              ; value
    inc     hl
    inc     hl
    ld      c,(hl)
    inc     hl
    ld      b,(hl)              ; port
    out     (c),a
    ret

; void vclear(void): the three planes to 0
_vclear:
    ld      bc,$4000
    xor     a
clear1:
    out     (c),a
    inc     bc
    ld      a,b
    or      c
    ld      a,0
    jr      nz,clear1
    ret

; the generic console, which the engine's generic backend refers to
    PUBLIC  generic_console_printc
    PUBLIC  generic_console_set_ink
    PUBLIC  generic_console_set_paper
    PUBLIC  _console_ioctl
generic_console_printc:
generic_console_set_ink:
generic_console_set_paper:
_console_ioctl:
    ret
