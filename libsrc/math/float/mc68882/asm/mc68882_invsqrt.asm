;
; asm_mc68882_invsqrt - 1 / square root
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_invsqrt

    EXTERN  asm_mc68882_fload
    EXTERN  asm_mc68882_finish
    EXTERN  asm_mc68882_nan

    ; enter : dehl = IEEE float x
    ;
    ; exit  : dehl = 1 / sqrt(x)
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_invsqrt
    ld c,__FPU_OP_FSQRT|__FPU_TO_FP1
    call asm_mc68882_fload      ; FP1 = sqrt(x)
    jp C,asm_mc68882_nan
    ld hl,invsqrt_commands
    jp asm_mc68882_finish

    SECTION rodata_fp_mc68882

.invsqrt_commands
    defw __FPU_ROM_FP0|__FPU_ROM_ONE
    defw __FPU_FP1_FP0|__FPU_OP_FDIV
    defw 0
