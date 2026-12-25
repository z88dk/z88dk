; r800 32x32 -> 32 multiply (see l_r800_muls_32_32x32.asm for the signed
; wrapper). r800 objects stay z80-stamped (no __CPU_R800__ at z80asm
; level), so the __CPU_KC160__/__CPU_Z80N__/... dispatch in the generic
; l_mulu_32_32x32.asm can't reach r800 - l_r800_mulu_32_32x32_override.asm
; gives this routine the generic names. They are not PUBLIC here: the
; wrapper pulls this module in by its r800 name, and the generic one may
; be linked already.
;
; Built from three muluw hl,de 16x16->32 hardware partials instead of the
; 8x8 `mul` partials the other CPUs' l_*_mulu_32_32x32 use:
;   result_lo16 = low16(A_lo*B_lo)
;   result_hi16 = high16(A_lo*B_lo) + low16(A_lo*B_hi) + low16(A_hi*B_lo)
;                 (mod 2^16, overflow beyond bit 31 discarded)
;
; z80asm has no muluw mnemonic; $ED,$D3 is `muluw hl,de` raw-encoded.

SECTION code_clib
SECTION code_math

PUBLIC l_r800_mulu_32_32x32
PUBLIC l0_r800_mulu_32_32x32

l0_r800_mulu_32_32x32:

   ; the entry the 64-bit multiplies use
   ;
   ; enter : dede' = 32-bit operand x (high words in the active set)
   ;         bcbc' = 32-bit operand y

    push bc                     ; y_hi
    exx
    push de                     ; x_lo
    ld h,b
    ld l,c                      ; hl' = y_lo
    pop bc
    pop de                      ; de' = y_hi
    push bc
    exx
    pop hl                      ; dehl = x, dehl' = y

   ; compute:  dehl = dehl * dehl'
   ;
   ; enter : de hl  = 32-bit operand B (active set)
   ;         de'hl' = 32-bit operand A (exx set)
   ;
   ; exit  : dehl = 32-bit product, carry reset
   ;
   ; uses  : af, bc, de, hl, bc', de', hl'

l_r800_mulu_32_32x32:

    ; stash the six operand halves needed for the three partials, in the
    ; order they'll be popped: A_lo,B_hi, A_hi,B_lo, A_lo,B_lo
    push hl                     ; B_lo
    exx
    push hl                     ; A_lo
    exx
    push hl                     ; B_lo
    exx
    push de                     ; A_hi
    exx
    push de                     ; B_hi
    exx
    push hl                     ; A_lo
    exx

    ; mul2: A_lo * B_hi -> only the low word matters (16-bit accumulator seed)
    pop hl
    pop de
    defb $ED,$D3                ; muluw hl,de
    ld b,h
    ld c,l

    ; mul3: A_hi * B_lo -> low word, add into the accumulator
    pop hl
    pop de
    defb $ED,$D3                ; muluw hl,de
    ld a,c
    add a,l
    ld c,a
    ld a,b
    adc a,h
    ld b,a

    ; mul1: A_lo * B_lo -> full 32-bit; low word is the final answer as-is,
    ; high word adds into the same accumulator
    pop hl
    pop de
    defb $ED,$D3                ; muluw hl,de
    ld a,e
    add a,c
    ld e,a
    ld a,d
    adc a,b
    ld d,a

    xor a                        ; carry reset
    ret                          ; dehl = 32-bit product
