;
; derror_einval_zc - the answer of strtod to text that is not a number
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  derror_einval_zc

    ; exit  : dehl' = 0
    ;         carry set
    ;
    ; uses  : f, de', hl'

.derror_einval_zc
    exx
    ld de,0
    ld h,d
    ld l,e
    exx
    scf
    ret
