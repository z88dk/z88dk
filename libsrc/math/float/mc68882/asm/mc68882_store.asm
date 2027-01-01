;
; asm_mc68882_fstore, asm_mc68882_lstore - fetch FP0 from the FPU
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_fstore
    PUBLIC  asm_mc68882_lstore

    EXTERN  asm_mc68882_waitidle
    EXTERN  asm_mc68882_nan
    EXTERN  asm_mc68882_timeout

    ; asm_mc68882_fstore: exit dehl = FP0 as an IEEE float
    ; asm_mc68882_lstore: exit dehl = FP0 as a signed long
    ;
    ; If the FPU does not answer the result is the bit pattern of a NaN.
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_fstore
    ld c,__FPU_CMD_SINGLE_OUT
    jr store

.asm_mc68882_lstore
    ld c,__FPU_CMD_LONG_OUT

.store
    call asm_mc68882_waitidle
    jp C,asm_mc68882_nan

    ld a,c
    out (__IO_FPU_COMMAND_H),a
    xor a
    out (__IO_FPU_COMMAND_L),a

    ; Either byte of the request is enough, see asm_mc68882_fload

    ld c,a                      ; 256 tries
.request
    in a,(__IO_FPU_RESPONSE_H)
    ld b,a
    in a,(__IO_FPU_RESPONSE_L)
    cp __FPU_PRIM_4_BYTES
    jr Z,fetch
    ld a,b
    and 0x7F
    cp __FPU_PRIM_FROM_FPU
    jr Z,fetch
    dec c
    jr NZ,request
    call asm_mc68882_timeout
    jp asm_mc68882_nan

.fetch
    in a,(__IO_FPU_OPERAND_0)
    ld d,a
    in a,(__IO_FPU_OPERAND_1)
    ld e,a
    in a,(__IO_FPU_OPERAND_2)
    ld h,a
    in a,(__IO_FPU_OPERAND_3)
    ld l,a
    ret
