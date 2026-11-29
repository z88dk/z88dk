; sccz80 crt0 library - 8080 version
; Unsigned 64-bit compare of the stacked operand with __i64_acc
;
; enter : stack = return to the wrapper, return to the caller, operand (8 bytes)
;         __i64_acc = right side
; exit  : operand removed from the stack, both returns restored, hl = 1
;         carry set if operand < __i64_acc, z set if equal

SECTION code_clib
SECTION code_l_sccz80

PUBLIC  l_i64_ucmp

EXTERN  l_sub_64_mde_mhl
EXTERN  __i64_acc
EXTERN  l_testzero_64_mhl


l_i64_ucmp:
	ld	hl,4
	add	hl,sp
	ex	de,hl
	ld	hl,__i64_acc
	call	l_sub_64_mde_mhl

	; If we have a carry then secondary > primary
	jr	c,secondary_bigger


	; We could have equality here
	ld	hl,4 
	add	hl,sp
	call	l_testzero_64_mhl

	; z/nz is set
	; Cleanup stack
	pop	bc
	pop	de
	ld	hl,8
	add	hl,sp
	ld	sp,hl
	push	de
	push	bc
        ld      hl,1    ; Saves some mem in comparison functions
	scf
	ccf
	ret
	


; operand < __i64_acc
secondary_bigger:
	;Clean up stack
	pop	bc
	pop	de
	ld	hl,8
	add	hl,sp
	ld	sp,hl
	push	de
	push	bc
        ld      hl,1    ; Saves some mem in comparison functions
	ld	a,1
	and	a	;Sets nz
	scf
        ret


