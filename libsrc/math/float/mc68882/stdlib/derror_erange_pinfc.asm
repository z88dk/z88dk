;
; derror_erange_pinfc - the answer of strtod to a number that is too large
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  derror_erange_pinfc

    ; exit  : dehl' = infinity
    ;         carry set
    ;
    ; uses  : f, de', hl'

.derror_erange_pinfc
    exx
    ld de,0x7F80
    ld hl,0
    exx
    scf
    ret
