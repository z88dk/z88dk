; The generic names of l_r800_mulu_32_32x32.asm. In a module of their own, so
; that a program which has linked the generic l_mulu_32_32x32.asm can still
; link the r800 routine by its r800 name.

SECTION code_clib
SECTION code_math

PUBLIC l_mulu_32_32x32
PUBLIC l0_mulu_32_32x32

EXTERN l_r800_mulu_32_32x32
EXTERN l0_r800_mulu_32_32x32

l_mulu_32_32x32:
    jp l_r800_mulu_32_32x32

l0_mulu_32_32x32:
    jp l0_r800_mulu_32_32x32
