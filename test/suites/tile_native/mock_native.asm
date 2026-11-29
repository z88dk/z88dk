; The parts of a SAM or ZX build that the native tile backends need, as a flat
; 64K with the screen at SCREEN_BASE. The paging routines do what the real
; ones do to the registers and the stack (they use a, bc and af', and keep the
; old HMPR under the return address), so a draw routine that relies on a
; register they destroy, or leaves the stack unbalanced, fails here.

    SECTION code_user
    PUBLIC  SCREEN_BASE
    PUBLIC  THIS_FUNCTION_ONLY_WORKS_WITH_RAM_SUBTYPES
    PUBLIC  __sam_graphics_pagein
    PUBLIC  __sam_graphics_pageout
    PUBLIC  __zx_screenmode
    PUBLIC  _pagein_calls
    PUBLIC  _pageout_calls
    PUBLIC  generic_console_printc
    PUBLIC  generic_console_set_ink
    PUBLIC  generic_console_set_paper
    PUBLIC  _console_ioctl

    defc    SCREEN_BASE = 0x8000
    defc    THIS_FUNCTION_ONLY_WORKS_WITH_RAM_SUBTYPES = 1
    defc    HMPR = 251
    defc    VMPR = 252

__sam_graphics_pagein:
    ld      a,(_pagein_calls)
    inc     a
    ld      (_pagein_calls),a
    pop     bc
    ex      af,af'
    in      a,(HMPR)
    push    af
    push    bc
    and     @11100000
    ld      c,a
    in      a,(VMPR)
    and     @00011111
    or      c
    out     (HMPR),a
    ex      af,af'
    ret

__sam_graphics_pageout:
    ld      a,(_pageout_calls)
    inc     a
    ld      (_pageout_calls),a
    pop     bc
    ex      af,af'
    pop     af
    out     (HMPR),a
    ex      af,af'
    push    bc
    ret

; the generic console, for SAM mode 3 which has no native backend
generic_console_printc:
generic_console_set_ink:
generic_console_set_paper:
    ret

_console_ioctl:
    ld      hl,0
    ret

    SECTION bss_user
__zx_screenmode:    defb    0
_pagein_calls:      defb    0
_pageout_calls:     defb    0
