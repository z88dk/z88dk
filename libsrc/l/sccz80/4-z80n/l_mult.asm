
SECTION code_clib
SECTION code_l_sccz80
PUBLIC  l_mult
PUBLIC  l_mult_u

PUBLIC  l_mult_0

; Entry: bc = value1
;        de = value2
; Exit:  hl = value1 * value2
.l_mult_0
    ld hl,bc

; Entry: hl = value1
;        de = value2
; Exit:  hl = value1 * value2

.l_mult
.l_mult_u
    ; h = yh, d = xh
    ld c,e                      ; c = xl
    ld e,l                      ; e = yl
    ; xh*yh is not relevant for 16b result at all
    mul de                      ; yl * xh
    ld a,e                      ; part of r:8:15
    ld e,c
    ld d,h
    mul de                      ; yh * xl
    add a,e                     ; second part of r:8:15
    ld e,c
    ld d,l
    mul de                      ; xl*yl (e = r:0:7)
    add a,d                     ; third/last part of r:8:15, ae = result
    ld h,a                      ; load result into hl
    ld l,e
    ret
