; What the MZ-800 console gives the tile backend: a stand-in for the generic
; console (the engine's own backend refers to it) and helpers to see and change the
; planes through the video RAM window.

    SECTION code_user
    PUBLIC  _vread
    PUBLIC  _vset
    PUBLIC  _vclear
    PUBLIC  _peek
    PUBLIC  _poke
    PUBLIC  generic_console_printc
    PUBLIC  generic_console_set_ink
    PUBLIC  generic_console_set_paper
    PUBLIC  _console_ioctl

; void vread(uint8_t plane, uint16_t offset, void *to, uint16_t n) __smallc
; n bytes of plane 1 (I) or 2 (II) at $8000 + offset: the read format register chooses the plane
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
    out     ($cd),a                 ; read format: the plane
    in      a,($e0)                 ; the video RAM in
    ldir
    in      a,($e1)
    ret

; void vset(uint8_t plane, uint16_t offset, uint8_t value) __smallc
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
    ld      a,(hl)                  ; plane
    out     ($cc),a                 ; write format: the plane
    ld      h,b
    ld      l,e
    ld      bc,$8000
    add     hl,bc
    in      a,($e0)
    ld      (hl),d
    in      a,($e1)
    ret

; void vclear(void): both planes to 0
_vclear:
    ld      a,3
    out     ($cc),a
    in      a,($e0)
    ld      hl,$8000
    ld      de,$8001
    ld      bc,8000-1
    ld      (hl),0
    ldir
    in      a,($e1)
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
