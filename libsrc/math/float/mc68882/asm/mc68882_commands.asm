;
; asm_mc68882_commands - run commands that stay inside the FPU
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_commands

    EXTERN  asm_mc68882_waitidle

    ; enter : hl = command words, 0 ends them
    ;
    ; exit  : carry clear, sent
    ;         carry set, the FPU did not become idle
    ;
    ; uses  : af, b, hl

.asm_mc68882_commands
    ld a,(hl)
    inc hl
    or (hl)
    ret Z                       ; carry is clear
    call asm_mc68882_waitidle
    ret C

    ld a,(hl)
    out (__IO_FPU_COMMAND_H),a
    dec hl
    ld a,(hl)
    out (__IO_FPU_COMMAND_L),a
    inc hl
    inc hl
    jr asm_mc68882_commands
