; What the Pasopia 7 console and crt give the tile backend: the mode, the page, a
; stand-in for the generic console, and helpers to see and change the planes.

    SECTION data_user
    PUBLIC  __pasopia_page
    PUBLIC  _mock_mode
    PUBLIC  __pasopia7_mode

__pasopia_page:     defb    2           ; all RAM
_mock_mode:
__pasopia7_mode:    defb    0

    SECTION code_user
    PUBLIC  _vread
    PUBLIC  _vset
    PUBLIC  _vclear
    PUBLIC  _vattr
    PUBLIC  _ram_mode
    PUBLIC  _peek
    PUBLIC  _poke
    PUBLIC  generic_console_printc
    PUBLIC  generic_console_set_ink
    PUBLIC  generic_console_set_paper
    PUBLIC  _console_ioctl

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

; void vset(uint8_t plane_reg, uint16_t offset, uint8_t value) __smallc
_vset:
    ld      hl,2
    add     hl,sp
    ld      d,(hl)                  ; value
    inc     hl
    inc     hl
    ld      e,(hl)
    inc     hl
    ld      b,(hl)                  ; offset high
    inc     hl
    ld      a,(hl)                  ; plane register
    out     ($0c),a
    ld      h,b
    ld      l,e
    ld      bc,$8000
    add     hl,bc
    ld      a,6
    out     ($3c),a
    ld      (hl),d
    ld      a,2
    out     ($3c),a
    ret

; void vclear(void): the three planes to 0
_vclear:
    xor     a
    out     ($0d),a                 ; the attribute the clear stores: not dot mode
    ld      a,$77
    out     ($0c),a
    ld      a,6
    out     ($3c),a
    ld      hl,$8000
    ld      de,$8001
    ld      bc,8000-1
    ld      (hl),0
    ldir
    ld      a,2
    out     ($3c),a
    ret

; uint8_t vattr(uint16_t offset) __z88dk_fastcall: the attribute byte (the test model's hook)
_vattr:
    ld      a,l
    out     ($f8),a
    ld      a,h
    out     ($f9),a
    in      a,($fa)
    ld      l,a
    ld      h,0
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

generic_console_printc:
generic_console_set_ink:
generic_console_set_paper:
_console_ioctl:
    ret

    SECTION bss_user
v_plane:    defb    0
