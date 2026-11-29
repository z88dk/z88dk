; A TMS9918 for the tile backend tests: VRAM is an array in RAM, and the two
; library routines the backend writes it through are replaced by versions that
; write the array. Like the real ones they destroy the registers.

    SECTION code_user
    PUBLIC  asm_vdp_vpoke
    PUBLIC  LDIRVM
    PUBLIC  __tms9918_screen_mode
    PUBLIC  __tms9918_pattern_name
    PUBLIC  __tms9918_pattern_generator
    PUBLIC  __tms9918_colour_table
    PUBLIC  _vram
    PUBLIC  _vpoke_calls
    PUBLIC  _ldirvm_calls
    PUBLIC  generic_console_printc
    PUBLIC  generic_console_set_ink
    PUBLIC  generic_console_set_paper
    PUBLIC  _console_ioctl

; hl = VRAM address, e = value
asm_vdp_vpoke:
    ld      a,(_vpoke_calls)
    inc     a
    ld      (_vpoke_calls),a
    ld      bc,_vram
    add     hl,bc
    ld      (hl),e
    ld      hl,0x1234
    ld      de,0xbeef
    ld      bc,0xdead
    ret

; hl = source, de = VRAM address, bc = count
LDIRVM:
    ld      a,(_ldirvm_calls)
    inc     a
    ld      (_ldirvm_calls),a
    push    bc
    ex      de,hl
    ld      bc,_vram
    add     hl,bc
    ex      de,hl                       ; de = the array, hl = the source
    pop     bc
    ldir
    ld      hl,0x1234
    ld      de,0xbeef
    ld      bc,0xdead
    ret

; the console, for the modes that have no tile backend of their own
generic_console_printc:
generic_console_set_ink:
generic_console_set_paper:
    ret

_console_ioctl:
    ld      hl,0
    ret

    SECTION bss_user
__tms9918_screen_mode:          defb    0
__tms9918_pattern_name:         defw    0       ; set by the test: bss starts zeroed
__tms9918_pattern_generator:    defw    0
__tms9918_colour_table:         defw    0
_vpoke_calls:                   defb    0
_ldirvm_calls:                  defb    0
_vram:                          defs    0x3800
