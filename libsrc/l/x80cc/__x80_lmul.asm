SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_lmul
EXTERN l_long_mult

; 32-bit multiply for x80cc, mapped onto z88dk l_long_mult. x80cc passes the first operand in DE:HL and the second as
; BC (low) with its high word on the stack above the return address, which the caller removes;
; z88dk takes the second in DE:HL and the first on the stack, which it removes itself.
;
; enter : de:hl = first operand, bc = low word of second, [sp+2] = high word of second
; exit  : de:hl = result
; uses  : af, bc, de, hl

__x80_lmul:
   push de
   push hl
   ld hl,6
   add hl,sp
   ld e,(hl)
   inc hl
   ld d,(hl)
   ld h,b
   ld l,c
   call l_long_mult
   ret
