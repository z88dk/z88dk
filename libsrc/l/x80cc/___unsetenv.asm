SECTION code_clib
SECTION code_l_x80cc

PUBLIC ___unsetenv
EXTERN _unsetenv

; Entry point for x80cc, which calls unsetenv through the stack-based ___unsetenv that sys/proto.h declares
; (__ZPROTO1). A C function gets that name from the compiler; this one is written in assembler.
; One argument, so the stack order is the same for smallc and stdc.

defc ___unsetenv = _unsetenv
