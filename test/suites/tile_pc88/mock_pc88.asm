; What the PC-8801 console gives the tile backend: the mode, a stand-in for the
; generic console, helpers to see the planes, and a way to run the suite on a
; stack that is not under the plane window.

    SECTION bss_user
    PUBLIC  _mock_mode
    PUBLIC  __pc88_mode

_mock_mode:
__pc88_mode:    defb    0
sp_save:        defw    0

    SECTION code_user
    PUBLIC  _main_low
    PUBLIC  _plane_get
    PUBLIC  _plane_set
    PUBLIC  _plane_clear
    PUBLIC  _peek
    PUBLIC  _poke
    PUBLIC  generic_console_printc
    PUBLIC  generic_console_set_ink
    PUBLIC  generic_console_set_paper
    PUBLIC  _console_ioctl
    EXTERN  _run_all

; int main_low(void): run_all() (the whole suite) with the stack at $BFF0
_main_low:
    ld      (sp_save),sp
    ld      sp,$BFF0
    call    _run_all
    ld      sp,(sp_save)
    ret

; void plane_get(uint8_t plane, uint16_t from, void *to, uint16_t n) __smallc
; Copy n bytes of the $C000-$FFFF window out with a plane paged in, then put the RAM back.
_plane_get:
    ld      hl,8
    add     hl,sp
    ld      a,(hl)
    add     a,$5C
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
    push    bc
    ld      a,(get_port)
    ld      c,a
    ld      b,0
    out     (c),a
    pop     bc
    ldir
    out     ($5F),a
    ret

; void plane_set(uint8_t plane, uint16_t addr, uint8_t value) __smallc
_plane_set:
    ld      hl,2
    add     hl,sp
    ld      d,(hl)              ; value
    inc     hl
    inc     hl
    ld      e,(hl)
    inc     hl
    ld      b,(hl)              ; addr high
    inc     hl
    ld      a,(hl)              ; plane
    add     a,$5C
    ld      c,a
    ld      h,b
    ld      l,e                 ; hl = addr
    ld      b,0
    out     (c),a
    ld      (hl),d
    out     ($5F),a
    ret

; void plane_clear(void): zero all three planes
_plane_clear:
    ld      c,$5C
clear_plane:
    ld      b,0
    out     (c),a
    ld      hl,$C000
    ld      de,$C001
    ld      (hl),0
    push    bc
    ld      bc,$3FFF
    ldir
    pop     bc
    inc     c
    ld      a,c
    cp      $5F
    jr      nz,clear_plane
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

    SECTION bss_user
get_port:   defb    0
