; What the MC6847 console gives the tile backend: the mode, and for the machines
; that have them the mode value, the generic console, and (SPC-1000) a select.

    SECTION bss_user
    PUBLIC  _mock_mode
    PUBLIC  __mc6847_mode
    PUBLIC  __mc6847_modeval
    PUBLIC  _mock_modeval

_mock_mode:
__mc6847_mode:      defb    0
_mock_modeval:
__mc6847_modeval:   defb    0

    SECTION code_user
    PUBLIC  _peek
    PUBLIC  _poke
    PUBLIC  _io_peek
    PUBLIC  _io_in
    PUBLIC  _io_out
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

; uint8_t io_peek(uint16_t addr) __z88dk_fastcall: in a,(c) with bc = addr
_io_peek:
    ld      b,h
    ld      c,l
    in      a,(c)
    ld      l,a
    ld      h,0
    ret

; uint8_t io_in(uint8_t port) __z88dk_fastcall
_io_in:
    ld      c,l
    ld      b,$FF
    in      a,(c)
    ld      l,a
    ld      h,0
    ret

; void io_out(uint8_t port, uint8_t value) __smallc
_io_out:
    pop     hl
    pop     de
    pop     bc
    push    bc
    push    de
    push    hl
    ld      b,$FF               ; the models' controls are at $FFnn
    out     (c),e
    ret

generic_console_printc:
generic_console_set_ink:
generic_console_set_paper:
_console_ioctl:
    ret

IF FORspc1000
; the SPC-1000's own select is in the TMS9918 tile code, which needs a VDP
    SECTION code_clib
    PUBLIC  tile_backend_select
    EXTERN  asm_tile_backend_install
    EXTERN  __mc6847_tile_backend
    EXTERN  __tile_backend_generic

tile_backend_select:
    ld      a,(__mc6847_mode)
    ld      hl,__tile_backend_generic
    cp      1
    jr      nz,install
    ld      hl,__mc6847_tile_backend
install:
    jp      asm_tile_backend_install
ENDIF
