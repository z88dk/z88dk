    SECTION code_l_sccz80
    PUBLIC  l_long_clrlsb

; Entry: DEHL = x
; Exit:  DEHL = x & (x - 1), the lowest set bit cleared
; Only the lowest non-zero byte changes: the bytes below it are 0 and stay 0.
; Uses A.
l_long_clrlsb:
	ld	a,l
	or	a
	jr	z,byte1
	dec	a
	and	l
	ld	l,a
	ret
byte1:
	ld	a,h
	or	a
	jr	z,byte2
	dec	a
	and	h
	ld	h,a
	ret
byte2:
	ld	a,e
	or	a
	jr	z,byte3
	dec	a
	and	e
	ld	e,a
	ret
byte3:
	ld	a,d
	dec	a
	and	d
	ld	d,a
	ret
