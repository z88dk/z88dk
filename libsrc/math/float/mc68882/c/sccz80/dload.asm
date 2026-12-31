;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  dload

    ; enter : hl = float *
    ;
    ; exit  : dehl' = float
    ;         the other registers are swapped with exx

.dload
    ld c,(hl)
    inc hl
    ld b,(hl)
    inc hl
    ld e,(hl)
    inc hl
    ld d,(hl)
    ld h,b
    ld l,c
    exx
    ret
