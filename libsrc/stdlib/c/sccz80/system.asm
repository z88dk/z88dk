
; int system(const char *string)

SECTION code_clib
SECTION code_stdlib

PUBLIC system

EXTERN asm_system

defc system = asm_system

; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___system
defc ___system = system
ENDIF
