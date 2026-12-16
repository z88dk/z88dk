SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_lsdiv

; 32-bit signed divide for x80cc, mapped onto z88dk l_divs_32_32x32 (l_long_div where that has no
; shadow registers). x80cc passes the first operand in DE:HL and the second as
; BC (low) with its high word on the stack above the return address, which the caller removes;
; z88dk takes the second in DE:HL and the first on the stack, which it removes itself.
;
; The remainder is kept for __x80_signed_remainder, which x80cc calls after a division whose
; quotient and remainder are both wanted: the remainder itself on the Z80 family, the operands
; and the quotient elsewhere, where the remainder is taken from them.
;
; enter : de:hl = first operand, bc = low word of second, [sp+2] = high word of second
; exit  : de:hl = result
; uses  : af, bc, de, hl

IF !__CPU_INTEL__ && !__CPU_GBZ80__

EXTERN l_divs_32_32x32
PUBLIC __x80_rt_r

__x80_lsdiv:
   push de
   push hl
   ld hl,6
   add hl,sp
   ld e,(hl)
   inc hl
   ld d,(hl)
   ld h,b
   ld l,c
   call lsdiv_take
   exx
   ld (__x80_rt_r),hl
   ld (__x80_rt_r+2),de
   exx
   ret

lsdiv_take:
   exx
   pop bc
   pop hl
   pop de
   push bc
   exx
   jp l_divs_32_32x32

SECTION bss_clib
SECTION bss_l_x80cc

__x80_rt_r:   defs 4

ELSE

EXTERN l_long_div
PUBLIC __x80_rt_a
PUBLIC __x80_rt_b
PUBLIC __x80_rt_q

__x80_lsdiv:
   ld (__x80_rt_a),hl
   ex de,hl
   ld (__x80_rt_a+2),hl
   ex de,hl
   ld (__x80_rt_b),bc
   push de
   push hl
   ld hl,6
   add hl,sp
   ld e,(hl)
   inc hl
   ld d,(hl)
   ex de,hl
   ld (__x80_rt_b+2),hl
   ex de,hl
   ld h,b
   ld l,c
   call l_long_div
   ld (__x80_rt_q),hl
   ex de,hl
   ld (__x80_rt_q+2),hl
   ex de,hl
   ret

SECTION bss_clib
SECTION bss_l_x80cc

__x80_rt_a:   defs 4
__x80_rt_b:   defs 4
__x80_rt_q:   defs 4

ENDIF
