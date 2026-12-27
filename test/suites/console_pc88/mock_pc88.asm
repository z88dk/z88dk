; What the PC-8801 console's ioctl needs, with a ROM routine that uses ix as it likes,
; and a call of the ioctl that says what ix was after it

    SECTION code_user
    PUBLIC  _mode_ix
    PUBLIC  _bios_calls
    PUBLIC  generic_console_cls
    PUBLIC  pc88bios
    PUBLIC  __CLIB_PC8800_HAS_BASIC
    PUBLIC  __console_h
    PUBLIC  __console_w
    PUBLIC  __pc88_mode
    PUBLIC  __pc88_gfxmode
    PUBLIC  generic_console_font32
    PUBLIC  generic_console_udg32
    PUBLIC  generic_console_caps
    EXTERN  generic_console_ioctl

    INCLUDE "ioctl.def"

    defc    __CLIB_PC8800_HAS_BASIC = 1

; uint16_t mode_ix(int *mode) __z88dk_fastcall: set the mode with 0x1234 in ix, and return ix
_mode_ix:
    push    ix
    ex      de,hl
    ld      ix,0x1234
    ld      a,IOCTL_GENCON_SET_MODE
    call    generic_console_ioctl
    push    ix
    pop     hl
    pop     ix
    ret

pc88bios:
    ld      a,(_bios_calls)
    inc     a
    ld      (_bios_calls),a
    ld      ix,0
generic_console_cls:
    ret

    SECTION bss_user
_bios_calls:            defb    0
__console_w:            defb    0
__console_h:            defb    0
__pc88_mode:            defb    0
__pc88_gfxmode:         defb    0
generic_console_font32: defw    0
generic_console_udg32:  defw    0
generic_console_caps:   defb    0
