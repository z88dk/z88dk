
    SECTION code_l_sccz80
    PUBLIC  l_80cc_i64_loadx
    EXTERN  __i64_extra

; Load __i64_extra from the 8 bytes at hl (the left operand of an _x entry)
;
; uses: bc, de, hl
l_80cc_i64_loadx:
    ld      de,__i64_extra
    ld      bc,8
    ldir
    ret
