; A stand-in for a target's generic_console_printc: records what was drawn
; and, like a real one, is free to destroy every register.

    SECTION code_user
    PUBLIC  generic_console_printc
    PUBLIC  _mock_screen
    PUBLIC  _mock_draws
    PUBLIC  _mock_raw
    PUBLIC  _mock_attr
    PUBLIC  _mock_ink
    PUBLIC  _mock_paper
    PUBLIC  _mock_colour_calls
    PUBLIC  _mock_backend
    PUBLIC  _bk_calls
    PUBLIC  _bk_draw_args
    PUBLIC  _bk_art_args
    PUBLIC  _bk_def_args
    PUBLIC  _bk_run_count
    PUBLIC  _bk_run_ptr
    PUBLIC  _bk_run_log
    PUBLIC  _mock_backend_rundraw
    EXTERN  __tile_run_draw
    PUBLIC  generic_console_set_ink
    PUBLIC  generic_console_set_paper

    defc    MOCK_COLS = 32

; a = character, c = x, b = y, e = raw
generic_console_printc:
    push    af
    ld      a,e
    ld      (_mock_raw),a
    ld      hl,(_mock_draws)
    inc     hl
    ld      (_mock_draws),hl
    ld      l,b
    ld      h,0
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; y * 32
    ld      e,c
    ld      d,0
    add     hl,de
    ld      de,_mock_screen
    add     hl,de
    pop     af
    ld      (hl),a
    ld      de,_mock_attr - _mock_screen
    add     hl,de
    ld      a,(_mock_paper)
    rlca
    rlca
    rlca
    rlca
    ld      e,a
    ld      a,(_mock_ink)
    or      e
    ld      (hl),a              ; colour in force when the cell was drawn
    ld      bc,0xdead           ; scribble
    ld      de,0xbeef
    ld      hl,0x1234
    ret

; a = conio colour. Both scribble on the registers as a real one may.
generic_console_set_ink:
    ld      (_mock_ink),a
    jr      colour_done
generic_console_set_paper:
    ld      (_mock_paper),a
colour_done:
    ld      hl,(_mock_colour_calls)
    inc     hl
    ld      (_mock_colour_calls),hl
    ld      bc,0xdead
    ld      de,0xbeef
    ld      hl,0x1234
    ret

; A backend that is not the console's: eight jps, each recording its call (the
; draw_art and glyph slots do nothing), and then its four bytes of caps
    EXTERN  __tile_draw_art_none
    EXTERN  __tile_glyph_none
_mock_backend:
    jp      bk_draw
    jp      bk_art
    jp      bk_define
    jp      bk_flush
    jp      bk_forget
    jp      bk_run
    jp      __tile_draw_art_none
    jp      __tile_glyph_none
    defb    2, 9, 16, 0

; The same, but the run slot is the engine's fallback, which calls draw
_mock_backend_rundraw:
    jp      bk_draw
    jp      bk_art
    jp      bk_define
    jp      bk_flush
    jp      bk_forget
    jp      __tile_run_draw
    jp      __tile_draw_art_none
    jp      __tile_glyph_none
    defb    2, 9, 16, 0

; hl = ids, a = n, c = x, b = y. Logs 19 bytes: x, y, n, then up to 8 ids
bk_run:
    push    hl
    ld      hl,_bk_run_count
    inc     (hl)
    ld      hl,(_bk_run_ptr)
    ld      (hl),c
    inc     hl
    ld      (hl),b
    inc     hl
    ld      (hl),a
    inc     hl
    ex      de,hl               ; de = where the ids go
    pop     hl                  ; hl = ids
    cp      9
    jr      c,run_n_ok
    ld      a,8
run_n_ok:
    add     a,a
    ld      c,a
    ld      b,0
    ldir
    ld      hl,(_bk_run_ptr)
    ld      de,19
    add     hl,de
    ld      (_bk_run_ptr),hl
    ld      bc,0xdead           ; scribble
    ld      de,0xbeef
    ld      hl,0x1234
    ret

bk_draw:                        ; de = id, c = x, b = y
    ld      (_bk_draw_args),de
    ld      a,c
    ld      (_bk_draw_args+2),a
    ld      a,b
    ld      (_bk_draw_args+3),a
    ld      hl,_bk_calls
    inc     (hl)
    ret

bk_art:                         ; hl = table, de = first, bc = n
    ld      (_bk_art_args),hl
    ld      (_bk_art_args+2),de
    ld      (_bk_art_args+4),bc
    ld      hl,_bk_calls+1
    inc     (hl)
    ret

bk_define:                      ; hl = art, de = first, bc = n
    ld      (_bk_def_args),hl
    ld      (_bk_def_args+2),de
    ld      (_bk_def_args+4),bc
    ld      hl,_bk_calls+2
    inc     (hl)
    ret

bk_flush:
    ld      hl,_bk_calls+3
    inc     (hl)
    ld      hl,7
    ret

bk_forget:
    ld      hl,_bk_calls+4
    inc     (hl)
    ret

    SECTION bss_user
_bk_calls:      defs    5       ; draw, art, define, flush, forget
_bk_draw_args:  defs    4       ; id (a word), x, y
_bk_art_args:   defs    6       ; table, first, n
_bk_def_args:   defs    6       ; art, first, n
_bk_run_count:  defb    0
_bk_run_ptr:    defw    0
_bk_run_log:    defs    16*19
_mock_screen:   defs    32*24
_mock_draws:    defw    0
_mock_raw:      defb    0
_mock_attr:     defs    32*24
_mock_ink:      defb    0
_mock_paper:    defb    0
_mock_colour_calls: defw 0
