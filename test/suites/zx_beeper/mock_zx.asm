; The ROM's BEEPER as far as interrupts go (it has them on when it returns), the
; variables of the sound library, and a look at whether interrupts are on

    SECTION code_user
    PUBLIC  call_rom3
    PUBLIC  _set_interrupts
    PUBLIC  _get_interrupts
    PUBLIC  _beeps
    PUBLIC  __snd_tick
    PUBLIC  __bit_irqstatus
    PUBLIC  __SYSVAR_BORDCR

call_rom3:
    ex      (sp),hl
    inc     hl                  ; past the address
    inc     hl
    ex      (sp),hl
    ld      a,(_beeps)
    inc     a
    ld      (_beeps),a
    ei
    ret

; void set_interrupts(uint8_t on) __z88dk_fastcall
_set_interrupts:
    di
    ld      a,l
    and     a
    ret     z
    ei
    ret

; uint8_t get_interrupts(void)
_get_interrupts:
    ld      a,i
    ld      hl,0
    ret     po
    inc     l
    ret

    SECTION bss_user
_beeps:             defb    0
__snd_tick:         defb    0
__bit_irqstatus:    defw    0
__SYSVAR_BORDCR:    defb    0
