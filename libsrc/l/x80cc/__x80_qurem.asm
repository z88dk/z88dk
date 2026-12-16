SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_qurem
EXTERN __i64_acc
EXTERN l_i64_load
EXTERN l_i64_store
EXTERN l_80cc_i64_loadx
EXTERN l_80cc_i64_mod_u_x

; 64-bit unsigned remainder for x80cc, mapped onto the sccz80 64-bit routine l_80cc_i64_mod_u_x. The operands are
; eight bytes each, passed by address, and the result is written over the first.
;
; enter : hl = address of the first operand (and of the result), de = address of the second
; exit  : [hl] = result
; uses  : af, bc, de, hl, and whatever l_80cc_i64_mod_u_x uses

__x80_qurem:
   push hl
   ex de,hl
   call l_i64_load
   pop hl
   push hl
   call l_80cc_i64_loadx
   call l_80cc_i64_mod_u_x
   pop bc
   jp l_i64_store
