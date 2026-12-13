; 80cc entry, sccz80 crt0 library - gbz80 version
; Copy __i64_acc into __i64_extra (the left operand of an _x entry)
;
; uses  : af, de, hl

SECTION code_clib
SECTION code_l_sccz80

PUBLIC  l_80cc_i64_savex

EXTERN  __i64_acc
EXTERN  __i64_extra
EXTERN  l_i64_cp8

l_80cc_i64_savex:
    ld      hl,__i64_acc
    ld      de,__i64_extra
    jp      l_i64_cp8
