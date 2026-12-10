; What the SMC-777 tile backend needs from the rest of the library: the backend
; choice (the target's tile_backend_select, which the generic one is filtered out
; for), and helpers to see and change the graphics RAM behind the I/O ports
; (OUT (C),A with C = $80 + the address's bits 8-14 and B its low byte).

    SECTION code_user
    PUBLIC  _vget
    PUBLIC  _vput
    PUBLIC  _vclear
    PUBLIC  tile_backend_select
    PUBLIC  generic_console_printc
    PUBLIC  generic_console_set_ink
    PUBLIC  generic_console_set_paper
    PUBLIC  _console_ioctl

    EXTERN  asm_tile_backend_install
    EXTERN  __smc777_tile_backend

tile_backend_select:
    ld      hl,__smc777_tile_backend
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

; void vclear(void): the graphics RAM to 0
_vclear:
    xor     a
    ld      c,$80
clear1:
    ld      b,0
clear2:
    out     (c),a
    djnz    clear2
    inc     c
    jr      nz,clear1
    ret

; the generic console, which the engine's generic backend refers to
generic_console_printc:
generic_console_set_ink:
generic_console_set_paper:
_console_ioctl:
    ret
