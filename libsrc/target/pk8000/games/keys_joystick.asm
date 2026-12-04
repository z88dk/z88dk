; PK-8000 keyboard joystick scan codes
;
; in_KeyPressed scan codes are (key mask << 8) | matrix row, see
; input/in_keytranstbl.asm for the matrix layout.

    SECTION rodata_clib
    PUBLIC  keys_cursor
    PUBLIC  keys_qaop
    PUBLIC  keys_vi
    PUBLIC  keys_8246

; Entries are RIGHT, LEFT, DOWN, UP, FIRE1, FIRE2, FIRE3, FIRE4.
keys_cursor:
    defw    $8008, $1008, $4008, $2008, $0108, $0000, $0000, $0000 ; cursor, space

keys_qaop:
    defw    $2004, $1004, $4002, $4004, $0404, $0804, $0000, $0000 ; P, O, A, Q, M, N

keys_vi:
    defw    $0204, $2003, $8003, $0104, $0105, $0203, $0000, $0000 ; L, H, J, K, S, D

keys_8246:
    defw    $4000, $1000, $0400, $0101, $0100, $2000, $0000, $0000 ; 6, 4, 2, 8, 0, 5
