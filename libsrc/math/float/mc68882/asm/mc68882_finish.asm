;
; asm_mc68882_finish - run commands, then fetch FP0
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  asm_mc68882_finish

    EXTERN  asm_mc68882_commands
    EXTERN  asm_mc68882_fstore
    EXTERN  asm_mc68882_nan

    ; enter : hl = command words, 0 ends them
    ;
    ; exit  : dehl = FP0 as an IEEE float
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_finish
    call asm_mc68882_commands
    jp C,asm_mc68882_nan
    jp asm_mc68882_fstore
