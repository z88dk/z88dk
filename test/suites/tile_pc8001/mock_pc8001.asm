; What the PC-8001mkII tile backend needs from the rest of the library: the backend
; choice (the target's tile_backend_select, which the generic one is filtered out
; for), a stand-in for the generic console, helpers to see and change the plane, and
; a way to run the suite on a stack that is not under the plane window ($8000-$BFFF).

    SECTION bss_user
sp_save:        defw    0

    SECTION code_user
    PUBLIC  _main_low
    PUBLIC  _vget
    PUBLIC  _vput
    PUBLIC  _vclear
    PUBLIC  _peek
    PUBLIC  _poke
    PUBLIC  tile_backend_select
    PUBLIC  generic_console_printc
    PUBLIC  generic_console_set_ink
    PUBLIC  generic_console_set_paper
    PUBLIC  _console_ioctl
    EXTERN  _run_all
    EXTERN  asm_tile_backend_install
    EXTERN  __pc8001_tile_backend

tile_backend_select:
    ld      hl,__pc8001_tile_backend
    jp      asm_tile_backend_install

; int main_low(void): run_all() (the whole suite) with the stack at $7FF0
_main_low:
    ld      (sp_save),sp
    ld      sp,$7FF0
    call    _run_all
    ld      sp,(sp_save)
    ret

; uint8_t vget(uint16_t addr) __z88dk_fastcall: the byte of the plane at addr ($8000-$BFFF)
_vget:
    out     ($5C),a
    ld      l,(hl)
    out     ($5F),a
    ld      h,0
    ret

; void vput(uint16_t addr, uint8_t value) __smallc
_vput:
    ld      hl,2
    add     hl,sp
    ld      d,(hl)              ; value
    inc     hl
    inc     hl
    ld      e,(hl)
    inc     hl
    ld      h,(hl)
    ld      l,e                 ; hl = addr
    out     ($5C),a
    ld      (hl),d
    out     ($5F),a
    ret

; void vclear(void): the plane to 0
_vclear:
    out     ($5C),a
    ld      hl,$8000
    ld      de,$8001
    ld      bc,$3FFF
    ld      (hl),0
    ldir
    out     ($5F),a
    ret

; uint8_t peek(uint16_t addr) __z88dk_fastcall
_peek:
    ld      l,(hl)
    ld      h,0
    ret

; void poke(uint16_t addr, uint8_t value) __smallc
_poke:
    pop     bc
    pop     de
    pop     hl
    push    hl
    push    de
    push    bc
    ld      (hl),e
    ret

generic_console_printc:
generic_console_set_ink:
generic_console_set_paper:
_console_ioctl:
    ret
