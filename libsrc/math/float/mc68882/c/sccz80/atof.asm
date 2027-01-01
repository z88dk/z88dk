;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  atof
    EXTERN  asm_strtod

    ; stack = char *, ret. The caller takes it off.

.atof
    pop bc
    pop hl
    push hl
    push bc
    ld de,0                     ; no end pointer
    call asm_strtod
    exx
    ret

    PUBLIC  _atof
    defc    _atof = atof
