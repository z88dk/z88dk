;
; __dtoa_sgnabs - take the sign off a float
;
; Copyright (c) 2019 Phillip Stevens
; Adapted from math32/asm/z80/f32__dtoa_sgnabs.asm for the MC68882, 2026 John Scherer
;
; This Source Code Form is subject to the terms of the Mozilla Public
; License, v. 2.0. If a copy of the MPL was not distributed with this
; file, You can obtain one at http://mozilla.org/MPL/2.0/.
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  __dtoa_sgnabs

    ; enter : dehl' = IEEE float x
    ;
    ; exit  : dehl' = |x|
    ;         a = 1 if x was negative, 0 if not
    ;
    ; uses  : af

.__dtoa_sgnabs
    exx
    ld a,d
    res 7,d
    exx
    rlca
    and 1
    ret
