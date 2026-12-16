SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_qlshr
EXTERN __i64_acc
EXTERN l_i64_store
EXTERN l_80cc_i64_loadpush
EXTERN l_i64_asr_u

; 64-bit logical shift right for x80cc, mapped onto the sccz80 64-bit routine l_i64_asr_u. The value is eight bytes, passed by
; address, shifted in place by a 16-bit count: a count of 256 or more is taken as 255, which
; shifts every bit out.
;
; enter : hl = address of the value (and of the result), de = shift count
; exit  : [hl] = result
; uses  : af, bc, de, hl, and whatever l_i64_asr_u uses

__x80_qlshr:
   push hl
   ld a,d
   or a
   ld a,e
   jp z,count_ok
   ld a,255
count_ok:
   ld (__i64_acc),a
   call l_80cc_i64_loadpush
   call l_i64_asr_u
   pop bc
   jp l_i64_store
