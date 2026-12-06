SECTION code_clib
SECTION code_l_x80cc

PUBLIC ___fputc_cons
EXTERN fputc_cons

; Entry point for x80cc, which calls fputc_cons through the stack-based ___fputc_cons that sys/proto.h declares
; (__ZPROTO1). A C function gets that name from the compiler; this one is written in assembler.
; One argument, so the stack order is the same for smallc and stdc.

defc ___fputc_cons = fputc_cons
