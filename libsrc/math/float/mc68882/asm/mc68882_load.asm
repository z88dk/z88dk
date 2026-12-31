;
; asm_mc68882_fload, asm_mc68882_lload, asm_mc68882_lop - send an operand to the FPU
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_crt_init

    EXTERN  asm_mc68882_init

    ; Nothing reaches the FPU without this module, so a program that uses the
    ; FPU links it, and the FPU is made ready before main().

    push bc
    push hl
    call asm_mc68882_init
    pop hl
    pop bc

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_fload
    PUBLIC  asm_mc68882_lload
    PUBLIC  asm_mc68882_lop

    EXTERN  asm_mc68882_timeout
    EXTERN  asm_mc68882_waitidle

    ; asm_mc68882_fload: FP0 = FP0 <op> float
    ;
    ; enter : dehl = IEEE float
    ;         c = __FPU_OP_, with __FPU_OP_FMOVE it is FP0 = float
    ;
    ; asm_mc68882_lload: FP0 = signed long
    ;
    ; enter : dehl = signed long
    ;
    ; asm_mc68882_lop: FP0 = FP0 <op> signed long
    ;
    ; enter : dehl = signed long
    ;         c = __FPU_OP_
    ;
    ; The FPU is left working. The next command waits for it.
    ;
    ; exit  : carry clear, sent
    ;         carry set, the FPU did not answer
    ;
    ; uses  : af, bc

.asm_mc68882_fload
    call asm_mc68882_waitidle
    ret C
    ld a,__FPU_CMD_SINGLE_IN
    jr command

.asm_mc68882_lload
    ld c,__FPU_OP_FMOVE
.asm_mc68882_lop
    call asm_mc68882_waitidle
    ret C
    ld a,__FPU_CMD_LONG_IN

.command
    out (__IO_FPU_COMMAND_H),a
    ld a,c
    out (__IO_FPU_COMMAND_L),a

    ; The FPU takes a request as accepted once it is read, and does not make it
    ; again. So do not miss one: either byte is enough to recognise it. A real
    ; MC68882 was never seen to change its answer between the two reads.

    ld c,0                      ; 256 tries
.request
    in a,(__IO_FPU_RESPONSE_H)
    ld b,a
    in a,(__IO_FPU_RESPONSE_L)
    cp __FPU_PRIM_4_BYTES
    jr Z,send
    ld a,b
    and 0x7F
    cp __FPU_PRIM_TO_FPU
    jr Z,send
    dec c
    jr NZ,request
    jp asm_mc68882_timeout

.send
    ld a,d
    out (__IO_FPU_OPERAND_0),a
    ld a,e
    out (__IO_FPU_OPERAND_1),a
    ld a,h
    out (__IO_FPU_OPERAND_2),a
    ld a,l
    out (__IO_FPU_OPERAND_3),a
    or a
    ret
