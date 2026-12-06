
; void _divu_(divu_t *d, unsigned int numer, unsigned int denom)

SECTION code_clib
SECTION code_stdlib

PUBLIC _divu_

EXTERN asm__divu

_divu_:

   pop af
   pop de
   pop hl
   pop bc
   
   push bc
   push hl
   push de
   push af
   
   jp asm__divu

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC __divu_
defc __divu_ = _divu_
ENDIF

; Clang bridge for Classic
IF __CLASSIC
PUBLIC ____divu_
defc ____divu_ = _divu_
ENDIF
