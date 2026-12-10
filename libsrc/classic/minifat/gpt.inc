;
; GPT fallback for the classic mini-FAT mount.
;
; Shared by the z80, 8085, 8080, and vm1 fat_mount.asm cores. Each
; caller defines the GPT_* DEFC constants and the GPT_ADVANCE_LBA
; macro, then INCLUDEs this file after fat_mount_code. The byte-identical
; 8085, 8080, and vm1 cores define the same 6-line GPT_ADVANCE_LBA. The
; z80 core overrides it with the 16-bit adc hl form. The gbz80 core keeps
; its own block (one entry index, byte LBA slots) in gbz80/fat_mount.asm.
;
; Copyright (c) November 2026 Phillip Stevens (feilipu), MIT.

; GPT fallback. No MBR primary produced a volume boot record.
; Read LBA 0 again. The last tried partition sector sits in the window.
; A protective entry is the only signal that points at GPT. The MBR
; type bytes are read here for the first time. Any one of the four
; primaries with type $EE opens the pass. When none carries $EE the
; pass never starts and the failure code is unchanged.
; fat_work holds the walk state. The saved start LBAs are dead here.
; The walk state is seven bytes, fat_work+0 to +6:
; fat_work+0 is the entry-array sector LBA. The low byte is first.
; fat_work+4 is the entry byte offset in the sector. 0, 128, 256, 384.
; fat_work+6 is the number of entries left to scan.
; fat_gptmark is the parse marker byte in fat_bss.asm. fat_work holds
; the total sector count across bytes 4 to 7 during the parse, so the
; marker stays outside fat_work. fat_mount_vol_bad routes a marked
; parse to fat_mount_gfail. The mount entry clears the marker.
; A started pass that misses ends at fat_mount_gfail, which stores 13.
; So a failed entry sector read, a refused cluster size, a corrupt
; header, or a volume end past $10000000 all report
; FR_NO_FILESYSTEM. Every read is bounded. A first
; LBA that passes the volume boot record check wins, so an EFI System
; Partition is a valid result.
; Call. The MBR scan is finished and the stack is balanced.
; Return. Success is an exit into fat_parse_bpb.
; Return. Gate miss is an exit to fat_mount_fail. GPT miss is an exit
; to fat_mount_gfail, which reports 13.
fat_mount_gpt:
    ld      bc,0
    ld      de,0
    call    fat_move_window         ;read LBA 0 again
    jp      NC,fat_mount_fail       ;the MBR is not readable. Same failure as before.
    ld      hl,fatwin+MBR_PTE+PTE_Type ;the first primary type byte
    ld      b,4                     ;four primary entries
fat_mount_gee:
    ld      a,(hl)
    cp      $EE                     ;protective entry type
    jr      Z,fat_mount_gpth        ;any one $EE opens the pass
    ld      de,SZ_PTE               ;step to the next 16-byte entry
    add     hl,de
    djnz    fat_mount_gee           ;a primary type byte remains
    jp      fat_mount_fail          ;no protective entry. The pass stays closed.
; Read the GPT header at LBA 1.
fat_mount_gpth:
    ld      bc,0
    ld      de,GPT_HDR_LBA
    call    fat_move_window         ;read the GPT header
    jp      NC,fat_mount_gfail      ;the header is not readable
; The signature check compares the eight bytes to the "EFI PART" literal.
    ld      de,fatwin+GPT_SIG       ;window byte pointer
    ld      hl,gpt_sig              ;the eight-byte literal
    ld      b,GPT_SIG_LEN           ;eight bytes
fat_mount_gsig:
    ld      a,(de)
    cp      (hl+)                   ;one byte at a time, step the literal
    jp      NZ,fat_mount_gfail      ;the header signature is not EFI PART
    inc     de
    djnz    fat_mount_gsig          ;a signature byte remains
; HeaderSize at offset 12 must be 92.
    ld      a,(fatwin+GPT_HSIZE)
    cp      92                      ;header size low byte
    jp      NZ,fat_mount_gfail
    ld      hl,fatwin+GPT_HSIZE+1
    ld      a,(hl+)
    or      (hl+)
    or      (hl)
    jp      NZ,fat_mount_gfail      ;header size is not 92
; The entry-array LBA at offset 72 needs a zero high dword.
    ld      hl,fatwin+GPT_PTE_LBA+4
    ld      a,(hl+)
    or      (hl+)
    or      (hl+)
    or      (hl)
    jp      NZ,fat_mount_gfail      ;the entry array is at or past $100000000
    ld      a,(fatwin+GPT_PTE_LBA+3)
    cp      (MAX_LBA28>>24)+1       ;high byte at or past $10
    jp      NC,fat_mount_gfail      ;the entry array is at or past $10000000
    ld      hl,(fatwin+GPT_PTE_LBA)
    ld      de,(fatwin+GPT_PTE_LBA+2)
    ld      a,l
    or      h
    or      e
    or      d
    jp      Z,fat_mount_gfail       ;an entry-array LBA of zero is invalid
    ld      (fat_work),hl           ;walk LBA low word
    ld      (fat_work+2),de         ;walk LBA high word
; The entry count field at offset 80. The scan covers at most sixteen.
; A high count byte means more than 255 entries. The scan clamps then.
    ld      hl,fatwin+GPT_PTE_CNT+1
    ld      a,(hl+)
    or      (hl+)
    or      (hl)
    jp      NZ,fat_mount_gclamp     ;past 255 entries. Sixteen is enough.
    ld      a,(fatwin+GPT_PTE_CNT)  ;the low count byte
    or      a
    jp      Z,fat_mount_gfail       ;the header claims no entries
    cp      GPT_MAX+1               ;more than sixteen
    jr      C,fat_mount_gesz        ;one to sixteen entries
fat_mount_gclamp:
    ld      a,GPT_MAX               ;sixteen entries is enough
fat_mount_gesz:
    ld      (fat_work+6),a          ;the entries left to scan
; The entry size at offset 84 must be 128.
    ld      a,(fatwin+GPT_PTE_SZ)
    cp      SZ_GPT_ENT              ;128
    jp      NZ,fat_mount_gfail
    ld      hl,fatwin+GPT_PTE_SZ+1
    ld      a,(hl+)
    or      (hl+)
    or      (hl)
    jp      NZ,fat_mount_gfail      ;the entry size is not 128
    ld      hl,0
    ld      (fat_work+4),hl         ;the first entry offset is zero
; Walk one entry. fat_move_window runs at the top of every entry. When
; the last step probed a partition, the window holds that partition, so
; this call reloads the array sector. A hit on the array sector is free.
fat_mount_gwalk:
    ld      a,(fat_work+6)
    or      a
    jp      Z,fat_mount_gfail       ;no entry left. 13.
    dec     a
    ld      (fat_work+6),a          ;one entry is consumed
    ld      de,(fat_work)           ;the entry-array sector LBA
    ld      bc,(fat_work+2)
    call    fat_move_window         ;a window hit does not read
    jp      NC,fat_mount_gfail      ;the entry array is not readable
    ld      hl,(fat_work+4)         ;the entry offset in the sector
    ld      de,fatwin+GPT_ENT_LBA   ;FirstLBA of the entry
    add     hl,de
    ld      e,(hl+)
    ld      d,(hl+)
    ld      c,(hl+)
    ld      b,(hl+)                 ;BCDE is the partition start LBA
    ld      a,(hl+)                 ;start LBA high dword
    or      (hl+)
    or      (hl+)
    or      (hl)
    jp      NZ,fat_mount_gnext      ;the start is at or past $100000000
    ld      a,b
    cp      (MAX_LBA28>>24)+1       ;high byte at or past $10
    jp      NC,fat_mount_gnext      ;the start is at or past $10000000
    ld      a,b
    or      c
    or      d
    or      e
    jp      Z,fat_mount_gnext       ;an unused entry has a zero start
    call    fat_move_window         ;read the partition sector
    jr      C,fat_mount_gchk
    ld      a,1                     ;1 is a sector error
    ld      (_cpm_fat_vol+27),a     ;kept; gfail clears it at the end
    jr      fat_mount_gnext
; The partition sector was read.
fat_mount_gchk:
    xor     a
    ld      (_cpm_fat_vol+27),a     ;this read is not a sector error
    call    fat_check_vbr           ;carry means a volume boot record
    ld      a,1
    ld      (fat_gptmark),a         ;this parse came from a GPT entry
    jp      C,fat_parse_bpb         ;first VBR wins. The volume is in the window.
fat_mount_gnext:
    ld      hl,(fat_work+4)         ;step to the next entry slot
    ld      bc,SZ_GPT_ENT
    add     hl,bc
    ld      a,h
    cp      2                       ;the offset reached the sector end
    jr      C,fat_mount_goff        ;the next entry stays in this sector
    ld      hl,0                    ;the first slot of the next sector
fat_mount_goff:
    ld      (fat_work+4),hl         ;keep the entry offset
    jp      C,fat_mount_gwalk       ;the array sector stays in the window
    ld      hl,(fat_work)           ;walk LBA low word
    ld      bc,1
    add     hl,bc                   ;carry feeds GPT_ADVANCE_LBA
    ld      (fat_work),hl
    GPT_ADVANCE_LBA                 ;step the high word, A is the LBA byte 3
    cp      (MAX_LBA28>>24)+1       ;the array LBA stayed under $10000000
    jp      NC,fat_mount_gfail      ;a past-limit array ends the scan
    jp      fat_mount_gwalk
; A started GPT pass that misses is FR_NO_FILESYSTEM, even when an
; entry sector read stored 1 or a VBR-like sector stored 19. Clear the
; error byte, then report 13.
fat_mount_gfail:
    xor     a
    ld      (_cpm_fat_vol+27),a     ;a started GPT miss leaves no other code
    jp      fat_mount_fail
gpt_sig:
    defb    "EFI PART"              ;the eight-byte header signature
