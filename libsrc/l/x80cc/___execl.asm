SECTION code_clib
SECTION code_l_x80cc

PUBLIC ___execl
EXTERN execl

; Entry point for x80cc, which calls execl through the stack-based ___execl that sys/proto.h declares
; (__ZPROTOn, parameters reversed). The target is the smallc entry, which takes its arguments
; left to right as that expects.

defc ___execl = execl
