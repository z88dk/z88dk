    SECTION code_l_sccz80
    PUBLIC  l_80cc_i64_loadpush


; Push the 8 bytes at (hl) to the stack, leaving the ACC alone
; Same stack image as l_i64_load followed by l_i64_push
;
; uses: bc, de, hl
l_80cc_i64_loadpush:
	pop	bc
	ex	de,hl		;de = source
	ld	hl,-8
	add	hl,sp
	ld	sp,hl
	push	bc
	ex	de,hl		;hl = source, de = destination
	ld	bc,8
	ldir
	ret
