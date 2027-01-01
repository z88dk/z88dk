;
; asm_mc68882_timeouts - how many times the FPU did not answer
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION bss_clib
    SECTION bss_fp_mc68882

    PUBLIC  asm_mc68882_timeouts

.asm_mc68882_timeouts
    defs 2
