;
; asm_nan_b - the quiet NaN that strtod returns for "nan"
;
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  asm_nan_b

    ; enter : hl = char * after "nan"
    ;
    ; exit  : hl = char * after the nan token
    ;         dehl' = quiet NaN (same bits as asm_mc68882_nan)
    ;         carry reset
    ;
    ;         A following "(...)" is part of the token when it has a ')'.
    ;         An unclosed '(' is not consumed.
    ;
    ; uses  : af, bc, hl, de', hl'

.asm_nan_b
    ld a,(hl)
    cp '('
    jr NZ,value
    push hl
.scan
    inc hl
    ld a,(hl)
    or a
    jr Z,unclosed
    cp ')'
    jr NZ,scan
    inc hl
    pop bc
    jr value
.unclosed
    pop hl
.value
    exx
    ld de,0x7FFF
    ld hl,0xFFFF
    exx
    or a
    ret
