;
; asm_mc68882_init - leave the FPU ready for its first command
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_init

    EXTERN  asm_mc68882_timeout
    EXTERN  asm_mc68882_timeouts
    EXTERN  asm_mc68882_waitidle

    ; The program before this one may have been stopped in the middle of an
    ; instruction. The FPU does not always show it: one that waits for its
    ; result to be fetched reads as idle. 0xFF/0xFF means there is no chip
    ; and is not counted. Every other answer is a reset.
    ;
    ; uses  : af, bc, hl

.asm_mc68882_init
    in a,(__IO_FPU_RESPONSE_H)
    ld b,a
    in a,(__IO_FPU_RESPONSE_L)
    and b
    inc a
    jr Z,none                   ; all ones, there is nothing on the bus

    call asm_mc68882_timeout    ; reset
    call asm_mc68882_waitidle
.none
    ld hl,0                     ; none of that counts against this program
    ld (asm_mc68882_timeouts),hl
    ret
