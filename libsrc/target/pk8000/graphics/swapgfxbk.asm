;
;       Page the graphics VRAM in/out - used by all the gfx functions
;
;       The VRAM is underneath the ROM in slot 0 of the memory map. Writes
;       always reach the RAM, but reads return the ROM, so the RAM has to be
;       paged in (port $80, 2 bits per 16k slot, 0 = ROM, 3 = RAM) for the
;       pixel routines to do their read-modify-write.
;       Interrupts are left disabled, C programs on this target run with
;       interrupts off and the IRQ vector is in the ROM
;

    SECTION code_clib

    PUBLIC  __gfx_vram_page_in
    PUBLIC  __gfx_vram_page_out
    PUBLIC  swapgfxbk
    PUBLIC  _swapgfxbk
    PUBLIC  swapgfxbk1
    PUBLIC  _swapgfxbk1
    PUBLIC  __pk8000_bank

    defc    PK8000_BANK_ROM = $fc
    defc    PK8000_BANK_RAM = $ff

__gfx_vram_page_in:
swapgfxbk:
_swapgfxbk:
    di
    push    af
    ld      a, PK8000_BANK_RAM
    ld      (__pk8000_bank), a
    out     ($80), a
    pop     af
    ret

swapgfxbk1:
_swapgfxbk1:
__gfx_vram_page_out:
    push    af
    ld      a, PK8000_BANK_ROM
    ld      (__pk8000_bank), a
    out     ($80), a
    pop     af
    ret

    SECTION data_clib

; What is currently in port $80, pixel routines put this back after reading
__pk8000_bank:
    defb    PK8000_BANK_ROM
