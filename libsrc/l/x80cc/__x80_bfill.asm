SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_bfill

; Byte fill loop that x80cc replaced with a call.
;
; enter : hl = destination, de = count (0 fills nothing), a = byte
; exit  : hl, d unchanged
; uses  : af, bc, e

__x80_bfill:
   ld b,d
   ld c,e
   ld e,a

   ld a,b
   or c
   ret z

   push hl

IF __CPU_INTEL__ | __CPU_GBZ80__

loop:
   ld (hl),e
   inc hl
   dec bc
   ld a,b
   or c
   jp nz,loop

ELSE

   ld (hl),e
   dec bc
   ld a,b
   or c
   jr z,done

   push de
   ld d,h
   ld e,l
   inc de
   ldir
   pop de

done:

ENDIF

   pop hl
   ret
