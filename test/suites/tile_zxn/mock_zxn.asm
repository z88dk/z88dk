; What the ZX Next console gives the tile backend: the screen mode, a stand-in
; for the generic console, and a few helpers for the test.

    SECTION bss_user
    PUBLIC  _mock_screenmode
    PUBLIC  __zx_screenmode

_mock_screenmode:
__zx_screenmode:    defb    0

    SECTION code_user
    PUBLIC  _peek
    PUBLIC  _poke
    PUBLIC  _nr_set
    PUBLIC  generic_console_printc
    PUBLIC  generic_console_set_ink
    PUBLIC  generic_console_set_paper
    PUBLIC  _console_ioctl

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

; void nr_set(uint8_t reg, uint8_t value) __smallc
_nr_set:
    pop     hl
    pop     de                  ; value
    pop     bc                  ; reg
    push    bc
    push    de
    push    hl
    ld      a,c
    ld      bc,$243B
    out     (c),a
    inc     b
    out     (c),e
    ret

generic_console_printc:
generic_console_set_ink:
generic_console_set_paper:
_console_ioctl:
    ret
