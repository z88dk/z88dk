;
; derror_pinfnc - +infinity for strtod("inf") and strtod("infinity")
;
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  derror_pinfnc

    ; __strtod_special_form enters at derror_pinfnc-2. Those two bytes
    ; discard the two pointers it pushed. The label itself is +infinity
    ; with carry reset.
    ;
    ; exit  : dehl' = +infinity
    ;         carry reset
    ;
    ; uses  : f, hl, de', hl'

    pop hl
    pop hl
.derror_pinfnc
    exx
    ld de,0x7F80
    ld hl,0
    exx
    or a
    ret
