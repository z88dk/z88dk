; What the Aquarius+ console and crt give the tile backend: the video mode, the
; paging port and window (bank 2, $8000: the stack is at $C000 in a test), a
; stand-in for the generic console, and helpers to see the video RAM.

    SECTION bss_user
    PUBLIC  _mock_mode
    PUBLIC  __aquarius_mode

_mock_mode:
__aquarius_mode:    defb    1

    SECTION data_user
    PUBLIC  __aquarius_video_base
    PUBLIC  CLIB_VIDEO_PAGE_PORT

    defc    CLIB_VIDEO_PAGE_PORT = $F2
__aquarius_video_base:  defw    $8000

    SECTION code_user
    PUBLIC  _vram_get
    PUBLIC  _vram_fill
    PUBLIC  _port_get
    PUBLIC  generic_console_printc
    PUBLIC  generic_console_set_ink
    PUBLIC  generic_console_set_paper
    PUBLIC  _console_ioctl

; uint8_t vram_get(uint16_t offset) __z88dk_fastcall
_vram_get:
    ld      de,$8000
    add     hl,de
    ld      a,20
    out     (CLIB_VIDEO_PAGE_PORT),a
    ld      l,(hl)
    xor     a
    out     (CLIB_VIDEO_PAGE_PORT),a
    ld      h,0
    ret

; void vram_fill(uint8_t value) __z88dk_fastcall: the whole 16K
_vram_fill:
    ld      a,20
    out     (CLIB_VIDEO_PAGE_PORT),a
    ld      a,l
    ld      hl,$8000
    ld      de,$8001
    ld      bc,$3FFF
    ld      (hl),a
    ldir
    xor     a
    out     (CLIB_VIDEO_PAGE_PORT),a
    ret

; uint8_t port_get(void): the page the window shows
_port_get:
    in      a,(CLIB_VIDEO_PAGE_PORT)
    ld      l,a
    ld      h,0
    ret

generic_console_printc:
generic_console_set_ink:
generic_console_set_paper:
_console_ioctl:
    ret
