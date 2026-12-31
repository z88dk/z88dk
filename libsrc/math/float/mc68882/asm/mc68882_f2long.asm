;
; asm_mc68882_f2slong, asm_mc68882_f2ulong - IEEE float to long
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_f2slong
    PUBLIC  asm_mc68882_f2ulong

    EXTERN  asm_mc68882_fload
    EXTERN  asm_mc68882_lstore
    EXTERN  asm_mc68882_nan

    ; The fraction is dropped, as C wants. The FPU answers the nearest long
    ; to a number that is too large for one.
    ;
    ; enter : dehl = IEEE float
    ;
    ; exit  : dehl = long
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_f2ulong
    ld a,d
    cp 0x4F
    jr C,asm_mc68882_f2slong    ; less than 2^31
    cp 0x80
    jr NC,asm_mc68882_f2slong   ; negative

    ld c,__FPU_OP_FINTRZ
    call asm_mc68882_fload
    jp C,asm_mc68882_nan
    ld de,0x4F80                ; take 2^32 away, the FPU only has signed longs
    ld hl,0
    ld c,__FPU_OP_FSUB
    call asm_mc68882_fload
    jr finish

.asm_mc68882_f2slong
    ld c,__FPU_OP_FINTRZ
    call asm_mc68882_fload

.finish
    jp C,asm_mc68882_nan
    jp asm_mc68882_lstore
