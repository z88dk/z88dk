

    SECTION code_fp

    PUBLIC  fpclassify

    EXTERN  ___dai32_setup_single
    EXTERN  ___dai32_fpac

; Return 0 = normal
;	 1 = zero
;	 2 = nan
;	 3 = infinite

fpclassify:
    call    ___dai32_setup_single
    ld      a, (___dai32_fpac+1)        ;top of the mantissa: 0 only for a zero
    ld      hl, 1
    or      a
    ret     z
    dec     hl
    ret
