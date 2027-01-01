;
; asm_mc68882_waitidle - wait until the FPU will take a command
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_waitidle

    EXTERN  asm_mc68882_timeout

    ; Idle is a null primitive with come again clear and PF set. Come again
    ; clear is not enough: a transfer request has it clear, and so does the
    ; null primitive the FPU answers while it is working.
    ;
    ; Both bytes of the response are read every time, whatever the first says.
    ;
    ; exit  : carry clear, the FPU is idle
    ;         carry set, it did not become idle, or there is no FPU. It has
    ;         been reset.
    ;
    ; uses  : af, b

.asm_mc68882_waitidle
    in a,(__IO_FPU_RESPONSE_H)
    ld b,a
    in a,(__IO_FPU_RESPONSE_L)
    bit __FPU_NULL_PF_BIT,a
    jr Z,busy
    ld a,b
    and 0xFE
    cp __FPU_PRIM_NULL
    ret Z                       ; carry is clear

.busy
    push de
    ld de,0x8000                ; far longer than the slowest instruction

.poll
    in a,(__IO_FPU_RESPONSE_H)
    ld b,a
    in a,(__IO_FPU_RESPONSE_L)
    bit __FPU_NULL_PF_BIT,a
    jr Z,again
    ld a,b
    and 0xFE
    cp __FPU_PRIM_NULL
    jr Z,done                   ; carry is clear

.again
    dec de
    ld a,d
    or e
    jr NZ,poll
    call asm_mc68882_timeout    ; carry is set

.done
    pop de
    ret
