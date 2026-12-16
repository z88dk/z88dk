SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_mcpyp_even
PUBLIC __x80_mcpyp_odd

; Copy of a known size above 32 bytes for x80cc, two bytes a trip. The trips are the pairs of
; bytes, as two counters one inside the other: C is the low byte (0 for 256) and B the high byte
; plus one where C is not 0. An odd count enters at the second byte of the first pair.
;
; enter : hl = destination, de = source, bc = trips
; exit  : -
; uses  : af, bc, de, hl

IF __CPU_Z80__ | __CPU_Z180__ | __CPU_Z80N__ | __CPU_EZ80__

__x80_mcpyp_even:
   ld a,c
   or a
   jr z,even_k
   dec b
even_k:
   sla c
   rl b
   ex de,hl
   ldir
   ret

__x80_mcpyp_odd:
   ld a,c
   or a
   jr z,odd_k
   dec b
odd_k:
   sla c
   rl b
   dec bc
   ex de,hl
   ldir
   ret

ELSE

__x80_mcpyp_even:
   ld a,(de)
   ld (hl),a
   inc de
   inc hl
__x80_mcpyp_odd:
   ld a,(de)
   ld (hl),a
   inc de
   inc hl
   dec c
   jp nz,__x80_mcpyp_even
   dec b
   jp nz,__x80_mcpyp_even
   ret

ENDIF
