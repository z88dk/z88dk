
    SECTION code_l_sccz80
    PUBLIC  l_80cc_i64_savex
    EXTERN  __i64_acc
    EXTERN  __i64_extra

; Copy __i64_acc into __i64_extra (the left operand of an _x entry)
;
; uses: bc, de, hl
l_80cc_i64_savex:
    ld      hl,__i64_acc
    ld      de,__i64_extra
    ld      bc,8
    ldir
    ret
