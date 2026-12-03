; What the generic console framework and the Pasopia 7 crt give its console: the
; character, font and colour variables, the page, and C entry points to drive it.

    SECTION data_user
    PUBLIC  __pasopia_page
    PUBLIC  _gc_font
    PUBLIC  generic_console_font32
    PUBLIC  generic_console_udg32
    PUBLIC  generic_console_flags
    PUBLIC  __console_w
    PUBLIC  __console_h
    PUBLIC  CONSOLE_COLUMNS
    PUBLIC  CONSOLE_ROWS
    PUBLIC  generic_console_caps
    PUBLIC  _gc_caps
    PUBLIC  _gc_flags
    PUBLIC  _gc_udg
    PUBLIC  _gc_w

    defc    CONSOLE_COLUMNS = 40
    defc    CONSOLE_ROWS = 25

__pasopia_page:         defb    2               ; all RAM
_gc_font:
generic_console_font32: defw    0
_gc_udg:
generic_console_udg32:  defw    0
_gc_flags:
generic_console_flags:  defb    0
_gc_w:
__console_w:            defb    40
__console_h:            defb    25
_gc_caps:
generic_console_caps:   defb    0

    SECTION code_user
    PUBLIC  _gc_mode
    PUBLIC  _gc_printc
    PUBLIC  _gc_cls
    PUBLIC  _gc_scrollup
    PUBLIC  _gc_vpeek
    PUBLIC  _gc_ink
    PUBLIC  _gc_paper
    PUBLIC  _vread
    PUBLIC  _ram_mode
    PUBLIC  _peek
    PUBLIC  _poke
    PUBLIC  asm_set_cursor_state
    EXTERN  generic_console_ioctl
    EXTERN  generic_console_printc
    EXTERN  generic_console_cls
    EXTERN  generic_console_scrollup
    EXTERN  generic_console_vpeek
    EXTERN  generic_console_set_ink
    EXTERN  generic_console_set_paper
    EXTERN  __pasopia7_mode

    INCLUDE "ioctl.def"
    defc    IOCTL_SET_MODE = IOCTL_GENCON_SET_MODE

asm_set_cursor_state:
    ret

; int gc_mode(int mode) __z88dk_fastcall: 0 for success, -1 for failure
_gc_mode:
    ld      (mode_arg),hl
    ld      de,mode_arg
    ld      a,IOCTL_SET_MODE
    call    generic_console_ioctl
    ld      hl,0
    ret     nc
    dec     hl
    ret

; void gc_printc(uint8_t x, uint8_t y, uint8_t c) __smallc
_gc_printc:
    ld      hl,2
    add     hl,sp
    ld      a,(hl)                  ; c
    inc     hl
    inc     hl
    ld      b,(hl)                  ; y
    inc     hl
    inc     hl
    ld      c,(hl)                  ; x
    jp      generic_console_printc

_gc_cls:
    jp      generic_console_cls

_gc_scrollup:
    jp      generic_console_scrollup

; int gc_vpeek(uint8_t x, uint8_t y) __smallc: 0 if a character was found, -1 if not
_gc_vpeek:
    ld      hl,2
    add     hl,sp
    ld      b,(hl)
    inc     hl
    inc     hl
    ld      c,(hl)
    call    generic_console_vpeek
    ld      hl,0
    ret     nc
    dec     hl
    ret

; void gc_ink(uint8_t colour) __z88dk_fastcall
_gc_ink:
    ld      a,l
    jp      generic_console_set_ink

_gc_paper:
    ld      a,l
    jp      generic_console_set_paper

; void vread(uint8_t plane_reg, uint16_t offset, void *to, uint16_t n) __smallc
; n bytes of a video plane (the window at $8000 + offset) with port $3C and the plane register set
_vread:
    ld      hl,8
    add     hl,sp
    ld      a,(hl)
    ld      (v_plane),a
    ld      hl,2
    add     hl,sp
    ld      c,(hl)
    inc     hl
    ld      b,(hl)                  ; bc = n
    inc     hl
    ld      e,(hl)
    inc     hl
    ld      d,(hl)                  ; de = to
    inc     hl
    ld      a,(hl)
    inc     hl
    ld      h,(hl)
    ld      l,a
    push    de
    ld      de,$8000
    add     hl,de                   ; hl = the window address
    pop     de
    ld      a,(v_plane)
    out     ($0c),a
    ld      a,6
    out     ($3c),a                 ; all RAM, the video window in
    ldir
    ld      a,2
    out     ($3c),a
    ret

; void ram_mode(void): what the program has: all RAM, no video window
_ram_mode:
    ld      a,2
    out     ($3c),a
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

    SECTION bss_user
mode_arg:   defw    0
v_plane:    defb    0
