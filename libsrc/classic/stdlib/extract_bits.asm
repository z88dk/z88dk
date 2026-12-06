; unsigned long extract_bits(unsigned char *resp, unsigned int start, unsigned int size)
; CALLER linkage for function pointers

    SECTION code_clib
    PUBLIC  extract_bits
    PUBLIC  _extract_bits

    EXTERN  asm_extract_bits

extract_bits:
_extract_bits:

    pop     af
    pop     bc
    pop     de
    pop     hl
    push    hl
    push    de
    push    bc
    push    af

    jp      asm_extract_bits

; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___extract_bits
defc ___extract_bits = extract_bits
ENDIF
