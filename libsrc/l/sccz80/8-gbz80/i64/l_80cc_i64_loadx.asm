; 80cc entry, sccz80 crt0 library - gbz80 version
; Load __i64_extra from the 8 bytes at hl (the left operand of an _x entry)
;
; enter : hl = source
; uses  : af, de, hl

SECTION code_clib
SECTION code_l_sccz80

PUBLIC  l_80cc_i64_loadx

EXTERN  __i64_extra
EXTERN  l_i64_cp8

l_80cc_i64_loadx:
    ld      de,__i64_extra
    jp      l_i64_cp8
