SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_qmul
EXTERN l_i64_load
EXTERN l_i64_store
EXTERN l_i64_mult
EXTERN l_80cc_i64_loadpush

; 64-bit multiply for x80cc, mapped onto the sccz80 l_i64_mult, whose low 64 bits are the same for
; signed and unsigned operands. The operands are eight bytes each, passed by address, and the
; result is written over the first.
;
; enter : hl = address of the first operand (and of the result), de = address of the second
; exit  : [hl] = result
; uses  : af, bc, de, hl, and whatever l_i64_mult uses

__x80_qmul:
   push hl
   ex de,hl
   call l_i64_load
   pop hl
   push hl
   call l_80cc_i64_loadpush
   call l_i64_mult
   pop bc
   jp l_i64_store
