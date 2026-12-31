;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  mlib2d

    ; enter : dehl' = IEEE float
    ;
    ; exit  : dehl = IEEE float

.mlib2d
    exx
    ret
