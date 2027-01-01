;
; unsigned int mc68882_timeouts(void)
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  mc68882_timeouts
    PUBLIC  _mc68882_timeouts

    EXTERN  asm_mc68882_timeouts

.mc68882_timeouts
._mc68882_timeouts
    ld hl,(asm_mc68882_timeouts)
    ret
