; sccz80 crt0 library - 8085 version
;
; feilipu 10/2021

SECTION code_clib
SECTION code_l_sccz80

PUBLIC  l_mult
PUBLIC  l_mult_u
PUBLIC  l_mult_0

; HL = DE * HL [signed]
.l_mult
; HL = DE * HL [unsigned]
.l_mult_u
    ld      bc,hl

; HL = DE * BC [signed]
.l_mult_0
    ld      a,b
    or      a
    jp      z,byte8
    ld      a,d
    or      a
    jp      nz,wide16

    ; DE fits in 8 bits and BC does not: swap them. B is not read below.
    ld      a,c
    ld      c,e
    ld      e,a
    ld      d,b

byte8:
    ; BC fits in 8 bits (B == 0): C is the multiplier. Shift it right
    ; one bit at a time so the loop stops once the remaining multiplier
    ; is zero (leading zeros cost nothing), while DE doubles each trip.
    ld      hl,0
loop8:
    ld      a,c
    rrca                    ; C bit 0 -> carry
    jp      nc,noadd
    add     hl,de
noadd:
    xor     a
    ld      a,c
    rra                     ; C >>= 1
    ld      c,a
    or      a
    ret     z
    rl      de              ; DE <<= 1 (carry is clear from `or a`)
    jp      loop8

wide16:
    ld      hl,0
    ld      a,4             ; 16 bits (4 iterations)
.mul1
    add     hl,hl
    rl      de
    jp      NC,mul2
    add     hl,bc
.mul2
    add     hl,hl
    rl      de
    jp      NC,mul3
    add     hl,bc
.mul3
    add     hl,hl
    rl      de
    jp      NC,mul4
    add     hl,bc
.mul4
    add     hl,hl
    rl      de
    jp      NC,mul5
    add     hl,bc
.mul5
    dec     a
    jp      NZ,mul1
    ret
