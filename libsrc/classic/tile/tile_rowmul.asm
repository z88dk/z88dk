; hl = y * cols, for a shadow row
;
; enter: b = y, a = cols (neither is changed but a)
; exit:  hl = y * cols (cols and y are bytes, so it is under 65536); c and b are kept
; uses:  a, de
;
; The common widths (40, 32, 64 and 80 columns) are a few shifts and adds, the same time
; for any row; any other width is y additions, 27 T-states for each row.

    SECTION code_tile
    PUBLIC  asm_tile_rowmul

asm_tile_rowmul:
    ld      l,b
    ld      h,0                 ; hl = y
    cp      40
    jr      z,m40
    cp      32
    jr      z,m32
    cp      64
    jr      z,m64
    cp      80
    jr      z,m80
    ld      e,a                 ; any other width
    ld      d,0
    ld      a,b
    ld      hl,0
    and     a
    ret     z
rows:
    add     hl,de
    dec     a
    jr      nz,rows
    ret
m40:                            ; y * 5 * 8
    ld      d,h
    ld      e,l
    add     hl,hl
    add     hl,hl
    add     hl,de               ; y * 5
    add     hl,hl
    add     hl,hl
    add     hl,hl
    ret
m80:                            ; y * 5 * 16
    ld      d,h
    ld      e,l
    add     hl,hl
    add     hl,hl
    add     hl,de               ; y * 5
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl
    ret
m64:
    add     hl,hl
m32:
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl
    ret
