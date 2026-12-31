;
; asm_mc68882_timeout - count an FPU that did not answer, and reset it
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_timeout

    EXTERN  asm_mc68882_timeouts

    ; Without the reset the FPU stays in the middle of the instruction, and
    ; every operation after this one fails as well.
    ;
    ; Restoring a null state frame stops whatever the FPU is doing, at any
    ; time. An abort is only defined on an MC68882 while an instruction is
    ; open. The FPU registers are lost, and so is the operation that failed.
    ;
    ; exit  : carry set
    ;
    ; uses  : af

.asm_mc68882_timeout
    xor a
    out (__IO_FPU_RESTORE_H),a
    out (__IO_FPU_RESTORE_L),a
    in a,(__IO_FPU_RESTORE_H)   ; the FPU expects its verdict to be read
    in a,(__IO_FPU_RESTORE_L)

    push hl
    ld hl,(asm_mc68882_timeouts)
    inc hl
    ld a,h
    or l
    jr Z,full                   ; stay at 65535
    ld (asm_mc68882_timeouts),hl
.full
    pop hl
    scf
    ret
