; PK-8000 game devices
;
; unsigned int joystick(int game_device) __z88dk_fastcall;
;   1-2: hardware joystick ports ($8C, $8D)
;   3-6: QAOP-MN, 8246-05, hjkl-sd, cursor key alternatives
;
; Port bits: 0 up, 1 down, 2 left, 3 right, 4 fire, 5 fire 2 (bit 7 is
; cassette input).  The BASIC ROM (STICK at $01a6, STRIG at $2432) treats the
; directions as active low and the fire buttons as active high; MAME models
; all of them as active high.
; Returns bits in MOVE_* order: right, left, down, up, fire, fire2.

    SECTION code_clib

    PUBLIC  joystick
    PUBLIC  _joystick

    EXTERN  joystick_inkey

joystick:
_joystick:
    ld      a, l
    cp      1
    jp      z, joy_port1
    cp      2
    jp      z, joy_port2
    sub     2
    jp      joystick_inkey

joy_port1:
    in      a, ($8c)
    jp      joy_convert
joy_port2:
    in      a, ($8d)
joy_convert:
    ld      c, a
    and     $30                         ;fire bits are already in place
    ld      d, a
    ld      a, c
    cpl                                 ;directions are active low
    ld      c, a
    ld      e, 0
    ld      b, 4
joy_loop:
    ld      a, c                        ;shift up, down, left, right
    rrca                                ;into e so up ends in bit 3
    ld      c, a
    ld      a, e
    rla
    ld      e, a
    dec     b
    jp      nz, joy_loop
    ld      a, e
    or      d
    ld      l, a
    ld      h, 0
    ret
