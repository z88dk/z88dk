;
; l_f32_f16tof / l_f32_ftof16 - IEEE binary16 and binary32
;
; The MC68882 library stores an IEEE binary32 value. _Float16 in z88dk is
; IEEE binary16. The pack and unpack steps are the math16 bridge that
; math32 calls (asm_f24_f32, asm_f32_f24, asm_f16_f24, asm_f24_f16), copied
; here so this library does not need math16.lib.
;
;  Copyright (c) 2020 Phillip Stevens
;
;  This Source Code Form is subject to the terms of the Mozilla Public
;  License, v. 2.0. If a copy of the MPL was not distributed with this
;  file, You can obtain one at http://mozilla.org/MPL/2.0/.
;
;  feilipu, May 2020
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  l_f32_ftof16
    PUBLIC  l_f32_f16tof

    ; enter : l_f32_ftof16  dehl = binary32
    ;         l_f32_f16tof  hl   = binary16
    ;
    ; exit  : l_f32_ftof16  hl   = binary16
    ;         l_f32_f16tof  dehl = binary32
    ;
    ; uses  : af, de, hl

.l_f32_ftof16
    call f32_to_f24
    jp f24_to_f16

.l_f32_f16tof
    call f16_to_f24
    jp f24_to_f32

; binary32 in dehl -> unpacked (exponent in d, sign in e[7], mantissa in hl)
.f32_to_f24
    ld a,l
    sla e
    rl d
    rra
    scf
    rr e
    ld l,h
    ld h,e
    ld e,a
    and 0x70
    ret Z
    set 0,l
    ret

; unpacked -> binary32 in dehl
.f24_to_f32
    ld a,e
    ld e,h
    ld h,l
    ld l,0
    sla e
    rla
    rr de
    ret

; unpacked -> binary16 in hl
.f24_to_f16
    ld a,l
    and 0x0e
    ld a,l
    jr Z,rounded
    add a,0x10
    jr NC,rounded
    inc h
    jr NZ,rounded
    rr h
    rra
    inc d

.rounded
    ld l,a

    ld a,d
    sub a,127-15
    jp C,f16_zero
    cp 31
    jp NC,f16_ovf

    add hl,hl
    add hl,hl
    rla
    add hl,hl
    rla
    rla
    sla e
    rra
    ld l,h
    ld h,a
    ret

.f16_ovf
    cp 143
    jp NZ,f16_inf

    ld a,h
    or l
    jp Z,f16_inf
    ld a,e
    and 0x80
    or 0x7c
    ld h,a
    ld l,0x80
    ret

.f16_zero
    ld a,e
    and 0x80
    ld h,a
    ld l,0
    ret

.f16_inf
    ld a,e
    and 0x80
    or 0x7c
    ld h,a
    ld l,0
    ret

; binary16 in hl -> unpacked. A zero exponent returns unpacked zero.
.f16_to_f24
    ld e,h
    ld a,h
    ld h,l
    ld l,0
    rra
    rr hl
    rra
    rr hl
    and 0x1f
    jp Z,f24_zero
    cp 31
    jr Z,f16_special
    add a,127-15
    ld d,a
    scf
    rr hl
    ret

.f16_special
    ld d,255
    ret

.f24_zero
    ld a,e
    and 0x80
    ld e,a
    xor a
    ld d,a
    ld h,a
    ld l,a
    ret
