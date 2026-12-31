;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  l_mc68882_bool

    ; enter : nz = true, carry clear
    ;
    ; exit  : hl = 1 and carry set for true, hl = 0 and carry clear for false

.l_mc68882_bool
    ld hl,0
    ret Z
    inc l
    scf
    ret
