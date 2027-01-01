;
; asm_double16u - unsigned int to float for strtod
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  asm_double16u

    EXTERN  asm_mc68882_float16u

    ; enter : hl = unsigned int
    ;
    ; exit  : dehl = what dehl' was
    ;         dehl' = IEEE float
    ;
    ; uses  : af, bc, de, hl

.asm_double16u
    call asm_mc68882_float16u
    exx
    ret
