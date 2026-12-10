; What the Multi 8 console and crt give the tile backend: the mode, and the
; values to write to port $2A to see the planes and to see the RAM again.

    SECTION bss_user
    PUBLIC  _mock_mode
    PUBLIC  __multi8_mode
    PUBLIC  __vram_in
    PUBLIC  __vram_out

_mock_mode:
__multi8_mode:  defb    0
    SECTION data_user
__vram_in:      defb    $38             ; planes, no text page, the RAM page the console keeps
__vram_out:     defb    $2F             ; the RAM under the screen

    SECTION code_user
    PUBLIC  _port2a
    PUBLIC  _peek
    PUBLIC  _poke
    PUBLIC  _plane_get
    PUBLIC  _plane_set
    PUBLIC  _plane_clear
    PUBLIC  generic_console_printc
    PUBLIC  generic_console_set_ink
    PUBLIC  generic_console_set_paper
    PUBLIC  _console_ioctl

; void port2a(uint8_t value) __z88dk_fastcall
_port2a:
    ld      a,l
    out     ($2A),a
    ret

; uint8_t peek(uint16_t addr) __z88dk_fastcall
_peek:
    ld      l,(hl)
    ld      h,0
    ret

; void poke(uint16_t addr, uint8_t value) __smallc
_poke:
    pop     bc
    pop     de                  ; value
    pop     hl                  ; addr
    push    hl
    push    de
    push    bc
    ld      (hl),e
    ret

; void plane_get(uint8_t port, uint16_t from, void *to, uint16_t n) __smallc
; Copy n bytes of the $8000-$BFFF window out with port $2A set to port, then
; put the RAM back. The registers are as free as in any C function.
_plane_get:
    ld      hl,8
    add     hl,sp
    ld      a,(hl)
    ld      (get_port),a
    ld      hl,2
    add     hl,sp
    ld      c,(hl)
    inc     hl
    ld      b,(hl)              ; bc = n
    inc     hl
    ld      e,(hl)
    inc     hl
    ld      d,(hl)              ; de = to
    inc     hl
    ld      a,(hl)
    inc     hl
    ld      h,(hl)
    ld      l,a                 ; hl = from
    ld      a,(get_port)
    out     ($2A),a
    ldir
    ld      a,$2F
    out     ($2A),a
    ret

; void plane_set(uint8_t port, uint16_t addr, uint8_t value) __smallc
_plane_set:
    ld      hl,2
    add     hl,sp
    ld      c,(hl)              ; value
    inc     hl
    inc     hl
    ld      e,(hl)
    inc     hl
    ld      d,(hl)              ; addr
    inc     hl
    ld      a,(hl)              ; port
    out     ($2A),a
    ld      a,c
    ld      (de),a
    ld      a,$2F
    out     ($2A),a
    ret

; void plane_clear(void): zero all three planes
_plane_clear:
    ld      a,$18               ; all three planes at once
    out     ($2A),a
    ld      hl,$8000
    ld      de,$8001
    ld      bc,$3FFF
    ld      (hl),0
    ldir
    ld      a,$2F
    out     ($2A),a
    ret

; the generic console, for the modes that have no planes backend
generic_console_printc:
generic_console_set_ink:
generic_console_set_paper:
_console_ioctl:
    ret

    SECTION bss_user
get_port:   defb    0
