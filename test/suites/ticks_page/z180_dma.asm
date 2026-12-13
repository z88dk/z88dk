; Z180 DMA0 and DMA1 under z88dk-ticks.
; Results are stored at 0x0100. Stop at 0x007e. Run with -mz180.
;
; burst_out is one burst OUT: 13 states plus 5 bytes at 6 states (DCNTL 0).
; wait_out is the same copy with one memory wait: 13 states plus 5 bytes at 8.
;
; A BCR of 0 arms a length of 65536. The partial copy below stops it
; after out0 (13 states, 4 bytes) and xor a (4 states, 1 byte).

    org 0
    jp main
    defs $7e - $
stop:
    nop
    defs $180 - $
main:
    ld sp, $ff80
    ld de, $100

    in0 a, ($30)
    call stb                 ; reset DSTAT is 32
    in0 a, ($31)
    call stb                 ; reset DMODE is C1
    in0 a, ($32)
    call stb                 ; reset DCNTL is F0

    ld a, $c0
    out0 ($3f), a            ; ICR moves the block to 0xC0
    ld a, $40
    out0 ($f2), a            ; DCNTL
    in0 a, ($f2)
    call stb                 ; 40
    xor a
    out0 ($ff), a            ; ICR back to 0
    out0 ($32), a            ; DCNTL 0: the 6-state byte

    ld a, $1f
    out0 ($22), a
    in0 a, ($22)
    call stb                 ; bank nibble reads 0F

    ; Cycle steal, 8 bytes, both addresses increment.
    ld hl, pat8
    push de
    ld de, $0a00
    ld bc, 8
    ldir
    pop de
    xor a
    ld hl, $0a00
    ld c, $20
    call put24
    xor a
    ld hl, $0a10
    ld c, $23
    call put24
    ld hl, 8
    ld c, $26
    call put16
    xor a
    out0 ($31), a
    ld a, $40
    out0 ($30), a
    call poll0
    ld hl, $0a10
    ld b, 8
    call snap
    in0 a, ($20)
    call stb                 ; SAR0L is 08

    ; Source decrements, destination increments: the copy is reversed.
    ld hl, $0a20
    ld a, 1
    ld b, 4
revplant:
    ld (hl), a
    inc hl
    inc a
    djnz revplant
    xor a
    ld hl, $0a23
    ld c, $20
    call put24
    xor a
    ld hl, $0a30
    ld c, $23
    call put24
    ld hl, 4
    ld c, $26
    call put16
    ld a, $04
    out0 ($31), a
    ld a, $40
    out0 ($30), a
    call poll0
    ld hl, $0a30
    ld b, 4
    call snap
    in0 a, ($20)
    call stb                 ; SAR0L is 1F

    ; Fixed source, incrementing destination.
    ld a, $aa
    ld ($0a40), a
    xor a
    ld hl, $0a40
    ld c, $20
    call put24
    xor a
    ld hl, $0a50
    ld c, $23
    call put24
    ld hl, 4
    ld c, $26
    call put16
    ld a, $08
    out0 ($31), a
    ld a, $40
    out0 ($30), a
    call poll0
    ld hl, $0a50
    ld b, 4
    call snap
    in0 a, ($20)
    call stb                 ; SAR0L stays 40

    ; DWE0 = 1 ignores DE0. DWE0 = 0 starts the copy.
    ld a, $ff
    ld ($0a60), a
    xor a
    ld hl, $0a60
    ld c, $20
    call put24
    xor a
    ld hl, $0a70
    ld c, $23
    call put24
    ld hl, 1
    ld c, $26
    call put16
    xor a
    out0 ($31), a
    ld a, $50
    out0 ($30), a
    ld a, ($0a70)
    call stb                 ; still 00
    in0 a, ($30)
    call stb                 ; still 32
    ld a, $40
    out0 ($30), a
    call poll0
    ld a, ($0a70)
    call stb                 ; FF

    ; Burst of 5 bytes finishes inside the enabling OUT.
    ld hl, $0a80
    ld a, 1
    ld b, 5
burplant:
    ld (hl), a
    inc hl
    inc a
    djnz burplant
    xor a
    ld hl, $0a80
    ld c, $20
    call put24
    xor a
    ld hl, $0a90
    ld c, $23
    call put24
    ld hl, 5
    ld c, $26
    call put16
    ld a, $02
    out0 ($31), a
    xor a
    out0 ($32), a
    ld a, $40
burst_out:
    out0 ($30), a
burst_end:
    in0 a, ($30)
    call stb                 ; 32, DE0 already clear
    in0 a, ($31)
    call stb                 ; written 02 reads C3
    ld hl, $0a90
    ld b, 5
    call snap

    ; Same burst with DCNTL memory wait = 1. Byte cost is 8 states.
    xor a
    ld hl, $0a80
    ld c, $20
    call put24
    xor a
    ld hl, $0a90
    ld c, $23
    call put24
    ld hl, 5
    ld c, $26
    call put16
    ld a, $40
    out0 ($32), a
    ld a, $40
wait_out:
    out0 ($30), a
wait_end:
    xor a
    out0 ($32), a

    ; DMA1, level /DREQ, I/O to memory. The port is CBAR and reads F0.
    xor a
    out0 ($31), a
    ld a, $02
    out0 ($32), a
    xor a
    ld hl, $0aa0
    ld c, $28
    call put24
    ld a, $3a
    out0 ($2b), a
    xor a
    out0 ($2c), a
    ld hl, 4
    ld c, $2e
    call put16
    ld a, $80
    out0 ($30), a
    call poll1
    ld hl, $0aa0
    ld b, 4
    call snap

    ; Channel 0, I/O to memory, same port.
    ld a, $0c
    out0 ($31), a
    xor a
    out0 ($32), a
    xor a
    ld hl, $003a
    ld c, $20
    call put24
    xor a
    ld hl, $0ab0
    ld c, $23
    call put24
    ld hl, 1
    ld c, $26
    call put16
    ld a, $40
    out0 ($30), a
    call poll0
    ld a, ($0ab0)
    call stb                 ; F0

    ; Channel 0, memory to I/O. The port is IAR1B.
    ld a, $5a
    ld ($0ac0), a
    xor a
    out0 ($2d), a
    ld a, $30
    out0 ($31), a
    xor a
    ld hl, $0ac0
    ld c, $20
    call put24
    xor a
    ld hl, $002d
    ld c, $23
    call put24
    ld hl, 1
    ld c, $26
    call put16
    ld a, $40
    out0 ($30), a
    call poll0
    in0 a, ($2d)
    call stb                 ; 5A

    ; Physical address 0x12000, not logical 0x2000.
    call bank
    ld a, ($2000)
    call stb                 ; 00, BBR is 0 again
    xor a
    out0 ($31), a
    xor a
    out0 ($32), a
    ld a, $01
    ld hl, $2000
    ld c, $20
    call put24
    xor a
    ld hl, $0ad0
    ld c, $23
    call put24
    ld hl, 1
    ld c, $26
    call put16
    ld a, $40
    out0 ($30), a
    call poll0
    ld a, ($0ad0)
    call stb                 ; A5

    ; 20-bit increment wraps 0xFFFFF to 0x00000.
    ; CBR F0 maps logical 0xFFFF onto that byte. The code is not in page F.
    ld a, $f0
    out0 ($38), a
    ld a, $5a
    ld ($ffff), a
    xor a
    out0 ($38), a
    ld a, $0f
    ld hl, $ffff
    ld c, $20
    call put24
    xor a
    ld hl, $0ae0
    ld c, $23
    call put24
    ld hl, 1
    ld c, $26
    call put16
    xor a
    out0 ($31), a
    ld a, $40
    out0 ($30), a
    call poll0
    ld a, ($0ae0)
    call stb                 ; 5A
    in0 a, ($20)
    call stb                 ; 00
    in0 a, ($21)
    call stb                 ; 00
    in0 a, ($22)
    call stb                 ; 00

    ; Edge /DREQ on an I/O channel. No pin, so the byte stays put.
    xor a
    ld hl, $003a
    ld c, $20
    call put24
    xor a
    ld hl, $0b00
    ld c, $23
    call put24
    ld hl, 1
    ld c, $26
    call put16
    ld a, $0c
    out0 ($31), a
    ld a, $04
    out0 ($32), a
    ld a, $40
    out0 ($30), a
    nop
    nop
    nop
    ld a, ($0b00)
    call stb                 ; 00
    in0 a, ($30)
    call stb                 ; 73
    xor a
    out0 ($30), a            ; clear DE before DMS returns to level
    xor a
    out0 ($32), a

    ; A reserved mode does not transfer and does not clear DE.
    ld a, $a5
    ld ($0b10), a
    xor a
    ld hl, $0b10
    ld c, $20
    call put24
    xor a
    ld hl, $0b20
    ld c, $23
    call put24
    ld hl, 1
    ld c, $26
    call put16
    ld a, $28
    out0 ($31), a
    xor a
    out0 ($32), a
    ld a, $40
    out0 ($30), a
    nop
    nop
    nop
    ld a, ($0b20)
    call stb                 ; 00
    in0 a, ($30)
    call stb                 ; 73
    xor a
    out0 ($30), a
    xor a
    out0 ($31), a

    ld a, $a5
    out0 ($2d), a
    in0 a, ($2d)
    call stb                 ; IAR1B reads back A5

    ; BCR 0 is 65536. Five bytes move, then DE is cleared.
    ld hl, $0b30
    ld a, $11
    ld b, 6
bigplant:
    ld (hl), a
    inc hl
    add a, $11
    djnz bigplant
    xor a
    ld hl, $0b30
    ld c, $20
    call put24
    xor a
    ld hl, $0b40
    ld c, $23
    call put24
    ld hl, 0
    ld c, $26
    call put16
    xor a
    out0 ($31), a
    xor a
    out0 ($32), a
    ld a, $40
    out0 ($30), a            ; 13 states: 4 bytes
    xor a                    ; 4 states: 1 byte
    out0 ($30), a
    in0 a, ($26)
    call stb                 ; FB
    in0 a, ($27)
    call stb                 ; FF
    ld hl, $0b40
    ld b, 6
    call snap                ; 11 22 33 44 55 00

    ; Channel 0 takes the byte. Channel 1 stays idle.
    ld hl, $0b50
    ld a, $61
    ld b, 8
priplant:
    ld (hl), a
    inc hl
    inc a
    djnz priplant
    xor a
    ld hl, $0b50
    ld c, $20
    call put24
    xor a
    ld hl, $0b60
    ld c, $23
    call put24
    ld hl, 8
    ld c, $26
    call put16
    xor a
    ld hl, $0b70
    ld c, $28
    call put24
    ld a, $3a
    out0 ($2b), a
    xor a
    out0 ($2c), a
    ld hl, 1
    ld c, $2e
    call put16
    xor a
    out0 ($31), a
    ld a, $02
    out0 ($32), a
    ld a, $c0
    out0 ($30), a            ; 4 bytes on channel 0
    xor a                    ; the 5th byte
    out0 ($30), a
    ld hl, $0b60
    ld b, 6
    call snap                ; 61 62 63 64 65 00
    ld a, ($0b70)
    call stb                 ; 00
    xor a
    out0 ($32), a

    ; 30 x ld a,a is 120 CPU states. The enabling out0 leaves 1 state.
    ; 121 states move 40 bytes. The window is 120 + 40*6 = 360.
    xor a
    ld hl, $0c00
    ld c, $20
    call put24
    xor a
    ld hl, $0c80
    ld c, $23
    call put24
    ld hl, 64
    ld c, $26
    call put16
    xor a
    out0 ($31), a
    xor a
    out0 ($32), a
    ld a, $40
    out0 ($30), a
rate_loop:
    REPT 30
    ld a, a
    ENDR
rate_end:
    xor a
    out0 ($30), a
    jp stop

stb:
    ld (de), a
    inc de
    ret

snap:
    ld a, (hl)
    inc hl
    call stb
    djnz snap
    ret

poll0:
    in0 a, ($30)
    and $40
    jr nz, poll0
    ret

poll1:
    in0 a, ($30)
    and $80
    jr nz, poll1
    ret

; A is the bank nibble. HL is the low 16 bits. C is SAR0L, DAR0L, or MAR1L.
put24:
    ld b, 0
    out (c), l
    inc c
    out (c), h
    inc c
    out (c), a
    ret

; HL is the count. C is BCR0L or BCR1L.
put16:
    ld b, 0
    out (c), l
    inc c
    out (c), h
    ret

pat8:
    defb $11, $22, $33, $44, $55, $66, $77, $88

    ASSERT ($ < $0a00)
    defs $f000 - $
bank:
    ld a, $10
    out0 ($39), a            ; BBR. Page F stays put while CBR is 0.
    ld a, $a5
    ld ($2000), a            ; physical 0x12000
    xor a
    out0 ($39), a
    ret

    ASSERT ($ < $10000)
