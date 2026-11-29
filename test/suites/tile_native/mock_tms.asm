; A TMS9918 for the tile backend tests: VRAM is an array in RAM. SETWRT is
; replaced by a version that sets where the next write goes, and the VDPOUT
; macro in mock_vdp/.../vdp.inc stores there, so the backend's own unrolled
; writes are the ones tested. Like the real SETWRT it destroys the registers.

    SECTION code_user
    PUBLIC  asm_vdp_vpoke
    PUBLIC  SETWRT
    PUBLIC  __vptr
    PUBLIC  __tms9918_screen_mode
    PUBLIC  __tms9918_pattern_name
    PUBLIC  __tms9918_pattern_generator
    PUBLIC  __tms9918_colour_table
    PUBLIC  _vram
    PUBLIC  __vdp_mode1_term
    PUBLIC  __tms9918_spec_funcs
    PUBLIC  __tms9918_spec_funcs_end
    PUBLIC  _spec_funcs
    PUBLIC  __tms9918_attribute
    PUBLIC  _tms_attribute
    PUBLIC  generic_console_font32
    PUBLIC  _font32_ptr
    PUBLIC  _vpoke_calls
    PUBLIC  _setwrt_calls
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

; hl = VRAM address: the next VDPOUT writes there (see mock_vdp/.../vdp.inc)
SETWRT:
    ld      a,(_setwrt_calls)
    inc     a
    ld      (_setwrt_calls),a
    ld      de,_vram
    add     hl,de
    ld      (__vptr),hl
    ld      hl,0x1234
    ld      de,0xbeef
    ld      bc,0xdead
    ret

; the console's mode 1 functions (clear, print, scroll), which the tilemap borrows
__vdp_mode1_term:
    defw    0x1111, 0x2222, 0x3333

; the console, for the modes that have no tile backend of their own
generic_console_printc:
generic_console_set_ink:
generic_console_set_paper:
    ret

_console_ioctl:
    ld      hl,0
    ret

    SECTION bss_user
__tms9918_spec_funcs:
_spec_funcs:                    defs    6       ; the console's current clear, print and scroll
__tms9918_spec_funcs_end:
__tms9918_attribute:
_tms_attribute:                 defb    0
generic_console_font32:
_font32_ptr:                    defw    0       ; the glyph of character 32
__tms9918_screen_mode:          defb    0
__tms9918_pattern_name:         defw    0       ; set by the test: bss starts zeroed
__tms9918_pattern_generator:    defw    0
__tms9918_colour_table:         defw    0
_vpoke_calls:                   defb    0
_setwrt_calls:                  defb    0
__vptr:                         defw    0
_vram:                          defs    0x3800
