;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  dstore

    ; scanf names this for 6 byte floats and never calls it for 4 byte ones.
    ; Without it here the 6 byte float code is linked.

.dstore
    ret
