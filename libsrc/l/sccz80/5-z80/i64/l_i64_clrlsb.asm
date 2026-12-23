    SECTION code_l_sccz80
    PUBLIC  l_i64_clrlsb
    EXTERN  __i64_acc

; Entry: acc = x
; Exit:  acc = x & (x - 1), the lowest set bit cleared
; Only the lowest non-zero byte changes: the bytes below it are 0 and stay 0.
l_i64_clrlsb:
	ld	hl,__i64_acc
	ld	b,8
loop:
	ld	a,(hl)
	or	a
	jr	nz,found
	inc	hl
	djnz	loop
	ret
found:
	dec	a
	and	(hl)
	ld	(hl),a
	ret
