;
; derror_znc - zero, and no error
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  derror_znc

    ; exit  : dehl' = 0
    ;         carry clear
    ;
    ; uses  : af, de', hl'

.derror_znc
    exx
    ld de,0
    ld h,d
    ld l,e
    exx
    or a
    ret
