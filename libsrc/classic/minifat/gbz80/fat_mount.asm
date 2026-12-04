;
; fat_mount: mount FAT12, FAT16, or FAT32 from LBA 0 or an MBR.
;
; Copyright (c) November 2026 Phillip Stevens (feilipu), MIT.

INCLUDE "minifat.inc"

SECTION code_lib

PUBLIC  fat_mount
PUBLIC  _fat_mount

EXTERN  _cpm_fat_vol
EXTERN  asm_disk_initialize
EXTERN  clst_cache_sclust
EXTERN  fat_clst_ok
EXTERN  fat_copy
EXTERN  fat_cwd
EXTERN  fat_fsi_dirty
EXTERN  fat_fsi_lba
EXTERN  fat_last_clst
EXTERN  fat_ld32
EXTERN  fat_ldhl
EXTERN  fat_move_window
EXTERN  fat_sthl
EXTERN  fat_subhlbc
EXTERN  fat_wflag
EXTERN  fat_winsect
EXTERN  fat_work
EXTERN  fat_gptmark
EXTERN  fatwin

DEFC    MAX_FAT12       = $0FF5
DEFC    MAX_FAT16       = $FFF5
DEFC    MAX_FAT32       = $0FFFFFF5
DEFC    MAX_FATSZ       = $1FFFFF
DEFC    MAX_LBA28       = $0FFFFFFF
DEFC    BPB_BytsPerSec  = 11
DEFC    BPB_SecPerClus  = 13
DEFC    BPB_RsvdSecCnt  = 14
DEFC    BPB_NumFATs     = 16
DEFC    BPB_RootEntCnt  = 17
DEFC    BPB_TotSec16    = 19
DEFC    BPB_FATSz16     = 22
DEFC    BPB_TotSec32    = 32
DEFC    BPB_FATSz32     = 36
DEFC    BPB_ExtFlags    = 40
DEFC    BPB_FSVer       = 42
DEFC    BPB_RootClus32  = 44
DEFC    BPB_FSInfo      = 48
DEFC    BS_55AA         = 510
DEFC    MBR_PTE         = 446
DEFC    SZ_PTE          = 16
DEFC    PTE_StLba       = 8
DEFC    PTE_Type        = 4
DEFC    GPT_HDR_LBA     = 1
DEFC    GPT_SIG         = 0
DEFC    GPT_HSIZE       = 12
DEFC    GPT_PTE_LBA     = 72
DEFC    GPT_PTE_CNT     = 80
DEFC    GPT_PTE_SZ      = 84
DEFC    GPT_ENT_LBA     = 32
DEFC    SZ_GPT_ENT      = 128
DEFC    GPT_ENTS_SEC    = 4
DEFC    GPT_MAX         = 16
DEFC    GPT_SIG_LEN     = 8

; Check the sector in fatwin.
; 55 AA is required at offset 510.
; There is no JumpBoot check.
; BPB_Media is never read.
; BytsPerSec at offset 11 must be 512.
; csize at offset 13 must be 2^n.
; SecPerClus of 65 or more stores 19.
; 19 is a cluster size of 64 KiB or more.
; The reserved count at offset 14 must not be zero.
; One or two FATs are allowed at offset 16.
; Call. No arguments. The sector is already in fatwin.
; Return. Carry is set when every check passes.
; Return. Carry is clear when a check fails.
; Writes. SecPerClus of 65 or more stores 19 at _cpm_fat_vol+27.
; Clobber. AF, B, HL. C and DE stay.
fat_check_vbr:
    ld      a,(fatwin+BS_55AA)
    cp      $55                             ; offset 510 low byte
    jr      NZ,fat_check_fail               ; offset 510 is not $55
    ld      a,(fatwin+BS_55AA+1)
    cp      $AA                             ; offset 510 high byte
    jr      NZ,fat_check_fail               ; offset 510 is not $AA
    ld      a,(fatwin+BPB_BytsPerSec)
    or      a
    jr      NZ,fat_check_fail               ; offset 11 low byte is not zero
    ld      a,(fatwin+BPB_BytsPerSec+1)
    cp      2                               ; 512
    jr      NZ,fat_check_fail               ; offset 11 is not 512
    ld      a,(fatwin+BPB_SecPerClus)
    or      a
    jr      Z,fat_check_fail                ; offset 13 is zero
    ld      b,a
    dec     a
    and     b
    jr      NZ,fat_check_fail               ; csize is not 2^n
    ld      a,b
    cp      65                              ; SecPerClus of 65 or more
    jr      C,fat_check_rsvd                ; SecPerClus is below 65
    ld      a,19                            ; cluster size of 64 KiB or more
    ld      (_cpm_fat_vol+27),a
    jr      fat_check_fail
; The reserved count and the FAT count still need a check.
fat_check_rsvd:
    ld      a,(fatwin+BPB_RsvdSecCnt)
    ld      hl,fatwin+BPB_RsvdSecCnt+1
    or      (hl)
    jr      Z,fat_check_fail                ; offset 14 is zero
    ld      a,(fatwin+BPB_NumFATs)
    cp      1                               ; one FAT
    jr      Z,fat_check_ok                  ; offset 16 is one FAT
    cp      2                               ; two FATs
    jr      NZ,fat_check_fail               ; offset 16 is not one or two FATs
; The sector can be a volume boot record. The type comes later.
fat_check_ok:
    scf                                     ; carry is set
    ret
; A check failed. Carry is clear.
fat_check_fail:
    or      a                               ; clear carry
    ret

; Burn time between bring-up tries.
; Call. No arguments.
; Return. A is 0 and carry is clear.
; Clobber. AF. BC, DE, and HL stay.
fat_ide_delay:
    xor     a                               ; clear A and carry
; The count in A has not wrapped back to zero.
fat_ide_d0:
    push    hl
    pop     hl
    push    hl
    pop     hl
    dec     a
    jr      NZ,fat_ide_d0                   ; the delay is not finished
    ret

; Ask the drive until it is ready.
; Call. No arguments. L is set to 0 for asm_disk_initialize.
; Return. Carry is set when the drive is ready.
; Return. Carry is clear after eight busy tries.
; Clobber. AF, B, DE, HL. C stays.
fat_ide_bringup:
    ld      b,8
; One bring-up try. B counts the tries that remain.
fat_ide_br1:
    push    bc
    ld      l,0                             ; drive 0
    call    asm_disk_initialize             ; ready is carry set
    pop     bc
    ret     C                               ; the drive is ready
    call    fat_ide_delay                   ; pause before another try
    dec     b
    jr      NZ,fat_ide_br1                  ; tries left
    or      a                               ; eight tries stayed busy
    ret

; Mount FAT12, FAT16, or FAT32 from LBA 0 or an MBR.
; SFD is LBA 0.
; Otherwise the code tries four primary MBR partitions.
; The partition entry is 16 bytes at offset 446.
; The start LBA is at byte 8 of that entry.
; A primary partition needs no type byte.
; When no primary mounts, a type $EE protective entry adds one bounded
; GPT pass: the header at LBA 1, then at most sixteen partition entries.
; A GPT pass that starts reports 13 when it misses. Its exit clears
; the stored error byte first, so a failed entry read never reports
; 1 or 19. Without the protective entry the pass stays closed.
; An extended partition still fails the volume boot record check.
; Call. fat_mount has no arguments.
; Return. Success leaves L at 0, H at 0, and carry set.
; Return. Failure leaves H at 0 and carry clear.
; Return. L is 1 for a sector error, 3 when not ready, 13 for no filesystem, or 19 for a cluster of 64 KiB or more.
; Writes. The path stores 1, 3, or 19 at _cpm_fat_vol+27 and returns that value in L.
; Writes. The fail exit clears +27. L is 13 when that byte was 0.
; Writes. A later f_* call reads L.
; Writes. fs_type is stored at _cpm_fat_vol only after every check.
; Clobber. AF, BC, DE, HL.
_fat_mount:
fat_mount:
    xor     a
    ld      (_cpm_fat_vol),a                ; fs_type stays 0 until every check passes
    ld      (_cpm_fat_vol+26),a
    ld      (_cpm_fat_vol+27),a
    ld      (fat_gptmark),a                 ; a previous mount may have set the marker
    ld      b,8
; One cold-start try. A miss retries while B remains.
fat_mount_cold:
    push    bc
    call    fat_ide_bringup                 ; carry means the drive is ready
    jr      C,fat_mount_up                  ; the drive is ready
    ld      a,3                             ; 3 means the drive is not ready
    ld      (_cpm_fat_vol+27),a
    jr      fat_mount_cold1
; The drive is ready. Clear the old volume state.
fat_mount_up:
    xor     a
    ld      (_cpm_fat_vol+27),a             ; a later miss is not a sector error
    ld      (fat_wflag),a
    ld      (_cpm_fat_vol+25),a             ; free count is not valid yet
    ld      (fat_last_clst),a
    ld      (fat_last_clst+1),a
    ld      (fat_last_clst+2),a
    ld      (fat_last_clst+3),a
    ld      (fat_fsi_lba),a
    ld      (fat_fsi_lba+1),a
    ld      (fat_fsi_lba+2),a
    ld      (fat_fsi_lba+3),a
    ld      (fat_fsi_dirty),a
    ld      hl,clst_cache_sclust
    ld      (hl+),a
    ld      (hl+),a
    ld      (hl+),a
    ld      (hl),a
    ld      hl,$FFFF
    call    fat_sthl
    defw    fat_winsect
    call    fat_sthl
    defw    fat_winsect+2
    ld      bc,0
    ld      de,0
    call    fat_move_window                 ; read LBA 0
    jr      C,fat_mount_lba0                ; LBA 0 is in the window
    ld      a,1                             ; 1 is a sector error
    ld      (_cpm_fat_vol+27),a
    jr      fat_mount_cold1
; LBA 0 is in the window.
fat_mount_lba0:
    call    fat_check_vbr                   ; carry means a volume boot record
    pop     bc
    jr      C,fat_parse_bpb                 ; superfloppy VBR
    ld      a,(fatwin+BS_55AA)
    cp      $55                             ; offset 510 low byte
    jr      NZ,fat_mount_cold2              ; offset 510 is not an MBR signature
    ld      a,(fatwin+BS_55AA+1)
    cp      $AA                             ; offset 510 high byte
    jr      NZ,fat_mount_cold2              ; offset 510 is not an MBR signature
    jr      fat_mount_mbr
; Pop the saved try count, then maybe retry.
fat_mount_cold1:
    pop     bc
; Cold-start tries remain, or the mount fails.
fat_mount_cold2:
    dec     b
    jr      NZ,fat_mount_cold               ; cold-start tries left
    jp      fat_mount_fail

; Four primary entries. The type byte is not read.
fat_mount_mbr:
    ld      hl,fatwin+MBR_PTE+PTE_StLba
    ld      de,fat_work
    ld      b,4                             ; four primary partitions
; Copy byte 8 of the 16-byte entry at offset 446.
fat_mount_savept:
    push    bc
    ld      bc,4
    call    fat_copy                       ; copy the partition start LBA
    ld      bc,SZ_PTE-4                     ; step to the next 16-byte entry
    add     hl,bc
    pop     bc
    dec     b
    jr      NZ,fat_mount_savept             ; four primary PTEs
    ld      hl,fat_work
    ld      b,4
; Try one saved start LBA.
fat_mount_trypt:
    push    bc
    push    hl
    ld      e,(hl+)
    ld      d,(hl+)
    ld      c,(hl+)
    ld      b,(hl)
    ld      a,b
    or      c
    or      d
    or      e
    jr      Z,fat_mount_nextpt              ; the start LBA is zero
    ld      a,b
    cp      (MAX_LBA28>>24)+1               ; high byte at or past $10
    jr      NC,fat_mount_nextpt             ; the start LBA is at or past $10000000
    call    fat_move_window                 ; read this partition
    jr      C,fat_mount_ptok                ; the partition sector is in the window
    ld      a,1                             ; 1 is a sector error
    ld      (_cpm_fat_vol+27),a
    jr      fat_mount_nextpt
; The partition sector was read.
fat_mount_ptok:
    xor     a
    ld      (_cpm_fat_vol+27),a             ; this read is not a sector error
    call    fat_check_vbr                   ; carry means a volume boot record
    jr      C,fat_mount_gotpt               ; this entry passed the volume boot record check
; This entry is not a FAT volume. Step to the next start LBA.
fat_mount_nextpt:
    pop     hl
    ld      bc,4
    add     hl,bc
    pop     bc
    dec     b
    jr      NZ,fat_mount_trypt              ; more primary PTEs
    jp      fat_mount_gpt
; An extended partition fails the check above.
fat_mount_gotpt:
    pop     hl
    pop     bc
; Read the BIOS parameter block. The type is not stored yet.
fat_parse_bpb:
    ld      a,(fatwin+BPB_SecPerClus)
    ld      (_cpm_fat_vol+1),a              ; csize from offset 13
    ld      a,(fatwin+BPB_NumFATs)
    ld      (_cpm_fat_vol+24),a             ; n_fats from offset 16
    call    fat_ldhl
    defw    fatwin+BPB_RootEntCnt
    call    fat_sthl
    defw    _cpm_fat_vol+2                  ; n_rootent
    call    fat_ldhl
    defw    fatwin+BPB_FATSz16
    push    de
    ld      de,hl
    pop     hl
    ld      a,d
    or      e
    jr      NZ,fat_mount_fsz                ; offset 22 is not zero
    call    fat_ldhl
    defw    fatwin+BPB_FATSz32+2
    ld      bc,hl
    call    fat_ldhl
    defw    fatwin+BPB_FATSz32
    push    de
    ld      de,hl
    pop     hl
    jr      fat_mount_fsz32
; FATSz16 at offset 22 is the FAT size. The high half is zero.
fat_mount_fsz:
    ld      bc,0
; fatsz is in BCDE. Reject a size at or above $200000 before any double.
fat_mount_fsz32:
    push    de
    ld      de,hl
    pop     hl
    call    fat_sthl
    defw    _cpm_fat_vol+20                 ; fatsz
    ld      hl,bc
    call    fat_sthl
    defw    _cpm_fat_vol+22
    ld      a,b
    or      a
    jp      NZ,fat_mount_fail               ; fatsz is at or above $01000000
    ld      a,c
    cp      (MAX_FATSZ+1)>>16               ; high byte of $200000
    jp      NC,fat_mount_fail               ; fatsz is at or above $200000
    call    fat_ldhl
    defw    fatwin+BPB_TotSec16
    ld      a,h
    or      l
    jr      NZ,fat_mount_tsz16              ; offset 19 is not zero
    call    fat_ldhl
    defw    fatwin+BPB_TotSec32+2
    ld      de,hl
    call    fat_ldhl
    defw    fatwin+BPB_TotSec32
    jr      fat_mount_tsz
; TotSec16 at offset 19 is the sector count. The high half is zero.
fat_mount_tsz16:
    ld      de,0
; HLDE is the total sector count.
fat_mount_tsz:
    call    fat_sthl
    defw    fat_work+4                      ; tsect
    push    de
    ld      de,hl
    pop     hl                              ; HL is tsect high. DE is tsect low.
    call    fat_sthl
    defw    fat_work+6
    push    hl                              ; tsect high
    ld      a,(fat_winsect)                 ; bsect low
    ld      l,a
    ld      a,(fat_winsect+1)
    ld      h,a
    add     hl,de                           ; sum low
    ld      de,hl                           ; DE is the low sum. Carry stays.
    pop     hl                              ; tsect high. Carry stays.
    ld      bc,hl                           ; tsect high. Carry stays.
    ld      a,(fat_winsect+2)               ; bsect high. Carry stays.
    adc     a,c
    ld      l,a
    ld      a,(fat_winsect+3)               ; Carry stays.
    adc     a,b
    ld      h,a
    jp      C,fat_mount_vol_bad             ; the sum wrapped past 32 bits
    cp      (MAX_LBA28>>24)+1               ; end versus $10000000
    jr      C,fat_mount_volok               ; the end is below the limit
    jp      NZ,fat_mount_vol_bad            ; the end is above the limit
    ld      a,l
    or      d
    or      e
    jp      NZ,fat_mount_vol_bad            ; the end is above the limit
fat_mount_volok:
    call    fat_ldhl
    defw    _cpm_fat_vol+22
    ld      de,hl
    call    fat_ldhl
    defw    _cpm_fat_vol+20                 ; fatsz
    ld      a,(_cpm_fat_vol+24)
    cp      2                               ; two FATs
    jr      NZ,fat_mount_fatarea            ; there is one FAT
    add     hl,hl                           ; double the low half
    rl      e                               ; fatsz * n_fats. Carry leaves the high half.
    rl      d
    jp      C,fat_mount_fail                ; two FAT copies do not fit
; Add the reserved sector count to the FAT area.
fat_mount_fatarea:
    ld      bc,hl
    call    fat_ldhl
    defw    fatwin+BPB_RsvdSecCnt
    add     hl,bc                           ; add offset 14
    jr      NC,fat_mount_sy1                ; the reserved add fits in 16 bits
    inc     de
    ld      a,d
    or      e
    jp      Z,fat_mount_fail                ; the system area wrapped
; HL stays the low half of the system area.
fat_mount_sy1:
    push    hl
    call    fat_ldhl
    defw    fatwin+BPB_FATSz16
    ld      a,h
    or      l
    pop     hl
    jr      Z,fat_mount_r32root             ; FATSz16 == 0
    push    hl
    call    fat_ldhl
    defw    _cpm_fat_vol+2                  ; n_rootent
    ld      a,h
    or      l
    jr      Z,fat_mount_rootbad             ; FAT16 root count is 0
    ld      a,l
    and     $0F
    jr      NZ,fat_mount_rootbad            ; not a whole number of sectors
    ld      bc,hl
    pop     hl
    ld      a,b
    or      a                               ; n_rootent >> 4 via rra, not srl
    rra
    ld      b,a
    ld      a,c
    rra
    ld      c,a
    ld      a,b
    or      a
    rra
    ld      b,a
    ld      a,c
    rra
    ld      c,a
    ld      a,b
    or      a
    rra
    ld      b,a
    ld      a,c
    rra
    ld      c,a
    ld      a,b
    or      a
    rra
    ld      b,a
    ld      a,c
    rra
    ld      c,a                             ; root sectors = n_rootent/16
    jr      fat_mount_addroot
; FAT32 shape. Offset 17 and offset 42 must be zero.
fat_mount_r32root:
    push    hl
    call    fat_ldhl
    defw    fatwin+BPB_RootEntCnt
    ld      a,h
    or      l
    jr      NZ,fat_mount_rootbad            ; FAT32 root count must be 0
    ld      a,(fatwin+BPB_FSVer)
    ld      hl,fatwin+BPB_FSVer+1
    or      (hl)
    jr      NZ,fat_mount_rootbad            ; FSVer must be 0
    pop     hl
    ld      bc,0                            ; FAT32 has no static root
    jr      fat_mount_addroot
fat_mount_rootbad:
    pop     hl
    jp      fat_mount_fail
; Add the static root sectors to the system area.
fat_mount_addroot:
    add     hl,bc                           ; system sectors plus the root
    jr      NC,fat_mount_sy2                ; the root add fits in 16 bits
    inc     de
    ld      a,d
    or      e
    jp      Z,fat_mount_fail                ; the root area wrapped
; HLDE is sysect. Subtract it from the total sector count.
fat_mount_sy2:
    call    fat_sthl
    defw    fat_work+8                      ; sysect
    push    de
    ld      de,hl
    pop     hl
    call    fat_sthl
    defw    fat_work+10
    call    fat_ldhl
    defw    fat_work+8
    ld      bc,hl
    call    fat_ldhl
    defw    fat_work+4                      ; tsect - sysect
    call    fat_subhlbc                     ; tsect - sysect
    call    fat_sthl
    defw    fat_work+12
    call    fat_ldhl
    defw    fat_work+10
    ld      bc,hl
    call    fat_ldhl
    defw    fat_work+6
    ld      a,l
    sbc     a,c
    ld      l,a
    ld      a,h
    sbc     a,b
    ld      h,a
    call    fat_sthl
    defw    fat_work+14
    jp      C,fat_mount_fail                ; the total is below sysect
    ld      a,(_cpm_fat_vol+1)              ; csize is 2^n
    ld      b,0
; Count the shifts in csize.
; srl sets Z when the result is zero.
fat_mount_log:
    or      a                              ; csize shifts right by 1. rra leaves Z stale.
    rra
    or      a
    jr      Z,fat_mount_shr                 ; B holds log2(csize)
    inc     b
    jr      fat_mount_log
; Shift the data sectors down by log2(csize).
fat_mount_shr:
    call    fat_ldhl
    defw    fat_work+14
    ld      de,hl
    call    fat_ldhl
    defw    fat_work+12
    ld      a,b
    or      a
    jr      Z,fat_mount_ncl                 ; csize is 1, so nclst is the data sectors
; Shift nclst one bit to the right.
fat_mount_shrl:
    ld      a,d
    or      a                               ; nclst >>= 1 through rra
    rra
    ld      d,a
    ld      a,e
    rra
    ld      e,a
    ld      a,h
    rra
    ld      h,a
    ld      a,l
    rra
    ld      l,a
    dec     b
    jr      NZ,fat_mount_shrl               ; shifts left
; HLDE is nclst.
fat_mount_ncl:
    call    fat_sthl
    defw    fat_work+12                     ; nclst low
    push    de
    ld      de,hl
    pop     hl
    call    fat_sthl
    defw    fat_work+14                     ; nclst high
    ld      a,h
    or      l
    or      d
    or      e
    jp      Z,fat_mount_fail                ; the volume has no clusters
    ld      a,h
    cp      $10
    jp      NC,fat_mount_fail               ; nclst is at or past $10000000
    cp      $0F
    jr      NZ,fat_mount_band               ; the high byte is below $0F
    ld      a,l
    inc     a
    jr      NZ,fat_mount_band               ; byte 2 is not $FF
    ld      a,d
    inc     a
    jr      NZ,fat_mount_band               ; byte 1 is not $FF
    ld      a,e
    cp      (MAX_FAT32 & $FF)+1             ; low byte past $0FFFFFF5
    jp      NC,fat_mount_fail               ; a count above $0FFFFFF5 is rejected
; Choose FAT12, FAT16, or FAT32 from nclst.
fat_mount_band:
    ld      a,h
    or      l
    jr      NZ,fat_mount_fat32              ; nclst does not fit in 16 bits
    ld      hl,de                           ; low still in DE
    ld      bc,MAX_FAT12+1                  ; $0FF5 + 1
    call    fat_subhlbc                     ; nclst - ($0FF5+1)
    jr      C,fat_mount_fat12               ; nclst <= $0FF5
    ld      hl,de                           ; drop the compare difference
    ld      bc,MAX_FAT16                    ; $FFF5
    call    fat_subhlbc                     ; nclst - $FFF5
    jr      Z,fat_mount_fat16               ; $FFF5 stays FAT16
    jr      NC,fat_mount_fat32              ; nclst is above $FFF5
; nclst is in the FAT16 band, including $FFF5.
fat_mount_fat16:
    call    fat_ldhl
    defw    _cpm_fat_vol+2                  ; FAT32 shape, count in the FAT16 band
    ld      a,h
    or      l
    jp      Z,fat_mount_fail                ; a FAT32-shaped record in the FAT16 band is rejected
    ld      a,FS_FAT16                      ; 2 is FAT16
    jr      fat_mount_type
; nclst is above the FAT16 limit.
fat_mount_fat32:
    call    fat_ldhl
    defw    fatwin+BPB_FATSz16              ; FAT16 shape, count in the FAT32 band
    ld      a,h
    or      l
    jp      NZ,fat_mount_fail               ; a FAT16 size cannot hold this FAT32 count
    ld      a,FS_FAT32                      ; 3 is FAT32
    jr      fat_mount_type
; FAT12 is reached only by the jump above.
; The FAT12 block sits after the FAT32 block so a count of 4085 does not fall into it by accident.
fat_mount_fat12:
    call    fat_ldhl
    defw    _cpm_fat_vol+2                  ; FAT12 uses the FAT16 root shape
    ld      a,h
    or      l
    jp      Z,fat_mount_fail                ; the FAT12 root entry count is zero
    ld      a,FS_FAT12                      ; 1 is FAT12
; Hold the type at +26. +0 is written only at fat_mount_ok.
fat_mount_type:
    ld      (_cpm_fat_vol+26),a             ; fs_type waits until every check passes
    call    fat_ldhl
    defw    fat_work+14
    ld      de,hl
    call    fat_ldhl
    defw    fat_work+12
    ld      bc,2                            ; n_fatent is nclst plus 2
    add     hl,bc                           ; nclst + 2
    jr      NC,fat_mount_nfe                ; nclst + 2 fits in 16 bits
    inc     de
    ld      a,d
    or      e
    jp      Z,fat_mount_fail                ; n_fatent wrapped
; Store n_fatent. Then check that fatsz covers it.
fat_mount_nfe:
    call    fat_sthl
    defw    _cpm_fat_vol+4                  ; n_fatent
    push    de
    ld      de,hl
    pop     hl
    call    fat_sthl
    defw    _cpm_fat_vol+6
    call    fat_ldhl
    defw    _cpm_fat_vol+4
    ld      de,(_cpm_fat_vol+6)
    ; The FAT must be long enough for n_fatent.
    ; A short FAT would let a cluster walk leave the FAT.
    ld      a,(_cpm_fat_vol+26)             ; type held at +26
    cp      FS_FAT12                        ; 1 is FAT12
    jr      Z,fat_mount_need12              ; FAT12 entries are 12 bits
    cp      FS_FAT32                        ; 3 is FAT32
    jr      Z,fat_mount_need32              ; FAT32 entries are 4 bytes
    ld      bc,255                          ; round the FAT16 byte count up
    add     hl,bc                           ; n_fatent + 255
    jr      NC,fat_mount_need16             ; the FAT16 sum fits in 16 bits
    inc     de
; FAT16 sectors are (n_fatent + 255) / 256.
fat_mount_need16:
    ld      l,h
    ld      h,e
    ld      e,d
    ld      d,0
    jr      fat_mount_needc
; One FAT12 uses (n_fatent * 3 + 1) / 2 bytes.
; The extra byte covers the last entry.
; The sector count rounds those bytes up to 512.
; n_fatent fits in 16 bits on this path.
fat_mount_need12:
    push    hl
    add     hl,hl                           ; n_fatent * 2
    pop     bc
    add     hl,bc                           ; n_fatent * 3
    inc     hl                              ; add 1
    or      a
    ld      a,h
    rra
    ld      h,a
    ld      a,l
    rra
    ld      l,a                             ; bytes = (n_fatent * 3 + 1) / 2
    ld      bc,511                          ; round up to 512
    add     hl,bc                           ; bytes plus 511
    or      a
    ld      a,h
    rra
    ld      l,a
    ld      h,0
    ld      de,0
    jr      fat_mount_needc
; FAT32 sectors are (n_fatent + 127) / 128.
fat_mount_need32:
    ld      bc,127
    add     hl,bc                           ; n_fatent + 127
    jr      NC,fat_mount_need32s            ; the FAT32 sum fits in 16 bits
    inc     de
; Seven shifts divide by 128.
fat_mount_need32s:
    ld      b,7
; One shift of the FAT32 sector count remains.
fat_mount_need32l:
    ld      a,d
    or      a                               ; needed bytes >>= 1 via rra
    rra
    ld      d,a
    ld      a,e
    rra
    ld      e,a
    ld      a,h
    rra
    ld      h,a
    ld      a,l
    rra
    ld      l,a
    dec     b
    jr      NZ,fat_mount_need32l            ; seven shifts left
; Compare fatsz with the sectors this FAT needs.
fat_mount_needc:
    ld      bc,(_cpm_fat_vol+20)            ; fatsz
    ld      a,c
    sub     l                               ; fatsz minus the needed sectors
    ld      a,b
    sbc     a,h
    ld      bc,(_cpm_fat_vol+22)
    ld      a,c
    sbc     a,e
    ld      a,b
    sbc     a,d
    jp      C,fat_mount_fail                ; the FAT does not cover n_fatent
    call    fat_ldhl
    defw    fatwin+BPB_RsvdSecCnt
    ld      bc,hl
    call    fat_ldhl
    defw    fat_winsect                     ; fatbase = bsect + nrsv
    add     hl,bc                           ; fatbase = volbase + reserved
    call    fat_sthl
    defw    _cpm_fat_vol+8
    call    fat_ldhl
    defw    fat_winsect+2
    ld      bc,0
    ld      a,l
    adc     a,c
    ld      l,a
    ld      a,h
    adc     a,b
    cp      (MAX_LBA28>>24)+1               ; high byte at or past $10
    jp      NC,fat_mount_fail               ; fatbase is at or past $10000000
    ld      h,a
    call    fat_sthl
    defw    _cpm_fat_vol+10
    call    fat_ldhl
    defw    fat_work+8
    ld      bc,hl
    call    fat_ldhl
    defw    fat_winsect                     ; database = bsect + sysect
    add     hl,bc                           ; database = volbase + sysect
    call    fat_sthl
    defw    _cpm_fat_vol+16
    call    fat_ldhl
    defw    fat_work+10
    ld      bc,hl
    call    fat_ldhl
    defw    fat_winsect+2
    ld      a,l
    adc     a,c
    ld      l,a
    ld      a,h
    adc     a,b
    cp      (MAX_LBA28>>24)+1               ; high byte at or past $10
    jp      NC,fat_mount_fail               ; database is at or past $10000000
    ld      h,a
    call    fat_sthl
    defw    _cpm_fat_vol+18
    ld      a,(_cpm_fat_vol+26)             ; type held at +26
    cp      FS_FAT32                        ; 3 is FAT32
    jr      Z,fat_mount_r32                 ; the FAT32 root cluster comes from offset 44
    call    fat_ldhl
    defw    _cpm_fat_vol+2
    ld      bc,hl
    call    fat_ldhl
    defw    _cpm_fat_vol+16                 ; dirbase = database - rootsecs
    ld      a,b
    or      a                               ; root sectors = n_rootent >> 4
    rra
    ld      b,a
    ld      a,c
    rra
    ld      c,a
    ld      a,b
    or      a
    rra
    ld      b,a
    ld      a,c
    rra
    ld      c,a
    ld      a,b
    or      a
    rra
    ld      b,a
    ld      a,c
    rra
    ld      c,a
    ld      a,b
    or      a
    rra
    ld      b,a
    ld      a,c
    rra
    ld      c,a
    call    fat_subhlbc                     ; database - root sectors
    call    fat_sthl
    defw    _cpm_fat_vol+12
    call    fat_ldhl
    defw    _cpm_fat_vol+18
    ld      a,l
    sbc     a,0
    ld      l,a
    ld      a,h
    sbc     a,0
    ld      h,a
    call    fat_sthl
    defw    _cpm_fat_vol+14
    jp      fat_mount_ok
; FAT32 root cluster from offset 44.
fat_mount_r32:
    call    fat_ldhl
    defw    fatwin+BPB_RootClus32
    ld      a,l
    sub     2                               ; a cluster below 2 is invalid
    ld      a,h
    sbc     a,0
    ld      de,(fatwin+BPB_RootClus32+2)
    ld      a,e
    sbc     a,0
    ld      a,d
    sbc     a,0
    jp      C,fat_mount_fail                ; BPB_RootClus below 2 fails the mount
    call    fat_ldhl
    defw    _cpm_fat_vol+4                  ; n_fatent low
    push    hl
    call    fat_ldhl
    defw    _cpm_fat_vol+6                  ; n_fatent high
    ld      bc,hl
    pop     de
    call    fat_ldhl
    defw    fatwin+BPB_RootClus32
    or      a                               ; clear carry before the compare
    ld      a,l
    sub     e
    ld      a,h
    sbc     a,d
    call    fat_ldhl                        ; carry and BC stay
    defw    fatwin+BPB_RootClus32+2
    ld      a,l
    sbc     a,c
    ld      a,h
    sbc     a,b
    jp      NC,fat_mount_fail               ; RootClus >= n_fatent
    call    fat_ldhl
    defw    fatwin+BPB_RootClus32
    call    fat_sthl
    defw    _cpm_fat_vol+12
    call    fat_ldhl
    defw    fatwin+BPB_RootClus32+2
    call    fat_sthl
    defw    _cpm_fat_vol+14
    xor     a
    ld      (_cpm_fat_vol+2),a              ; FAT32 has no static root count
    ld      (_cpm_fat_vol+3),a
    ld      a,(fatwin+BPB_ExtFlags)         ; bit 7 of the low byte
    and     $80                             ; offset 40 bit 7 disables mirroring
    jr      Z,fat_mount_ok                  ; mirroring stays enabled
    ld      a,(fatwin+BPB_ExtFlags)
    and     $0F                             ; active FAT index
    ld      b,a
    ld      a,(_cpm_fat_vol+24)             ; n_fats
    cp      b                               ; n_fats compared with the active index
    jp      C,fat_mount_fail                ; the active index is above n_fats
    jp      Z,fat_mount_fail                ; active index == n_fats
    ld      a,b
    or      a
    jr      Z,fat_mount_act0                ; the active FAT is already fatbase
    call    fat_ldhl
    defw    _cpm_fat_vol+8
    ld      de,(_cpm_fat_vol+20)
    add     hl,de                           ; fatbase of the active FAT
    call    fat_sthl
    defw    _cpm_fat_vol+8
    call    fat_ldhl
    defw    _cpm_fat_vol+10
    ld      de,(_cpm_fat_vol+22)
    ld      a,l
    adc     a,e
    ld      l,a
    ld      a,h
    adc     a,d
    cp      (MAX_LBA28>>24)+1               ; high byte past $0FFFFFFF
    jp      NC,fat_mount_fail               ; active FAT above 28 bits
    ld      h,a
    call    fat_sthl
    defw    _cpm_fat_vol+10
; One FAT stays active. Do not write the other copy.
fat_mount_act0:
    ld      a,1
    ld      (_cpm_fat_vol+24),a             ; do not mirror onto the inactive FAT
; Every check has passed. Publish fs_type now.
fat_mount_ok:
    ld      a,(_cpm_fat_vol+26)
    ld      (_cpm_fat_vol),a                ; fs_type is stored only after every check
    xor     a
    ld      (_cpm_fat_vol+26),a
    ld      (_cpm_fat_vol+27),a
    ld      a,(_cpm_fat_vol)
    cp      FS_FAT32                        ; 3 is FAT32
    jr      Z,fat_mount_cwd32               ; the current directory is the FAT32 root
    xor     a
    ld      (fat_cwd),a                     ; FAT12 and FAT16 start at cluster 0
    ld      (fat_cwd+1),a
    ld      (fat_cwd+2),a
    ld      (fat_cwd+3),a
    ld      hl,0                            ; L is 0 and H is 0
    scf                                     ; carry is set
    ret
; FAT32 success. Seed the hint, then return L at 0 with carry set.
fat_mount_cwd32:
    call    fat_seed_fsinfo                 ; a miss still leaves this mount successful
    call    fat_ldhl
    defw    _cpm_fat_vol+12                 ; FAT32 root cluster
    call    fat_sthl
    defw    fat_cwd
    call    fat_ldhl
    defw    _cpm_fat_vol+14
    call    fat_sthl
    defw    fat_cwd+2
    ld      hl,0                            ; L is 0 and H is 0
    scf                                     ; carry is set
    ret
; The volume end is past 28 bits. 19 is the same code as a refused csize.
; A parse that came from a GPT entry is a GPT miss and reports 13.
fat_mount_vol_bad:
    ld      a,(fat_gptmark)                 ; the GPT parse marker
    or      a
    jp      NZ,fat_mount_gfail              ; a GPT miss is 13, not 19
    ld      a,19                            ; the volume end is past $10000000
    ld      (_cpm_fat_vol+27),a
; Copy the stored code into L, then clear +27.
fat_mount_fail:
    ld      a,(_cpm_fat_vol+27)             ; 1, 3, 19, or 0
    ld      l,a
    xor     a
    ld      (_cpm_fat_vol),a                ; fs_type stays unpublished
    ld      (_cpm_fat_vol+26),a
    ld      (_cpm_fat_vol+27),a             ; the exit clears +27
    ld      a,l
    or      a
    jr      NZ,fat_mount_code               ; L already holds 1, 3, or 19
    ld      l,13                            ; 13 means there is no filesystem
; H is 0. or a clears carry on every failure exit.
fat_mount_code:
    ld      h,0
    or      a                               ; carry is clear
    ret

; GPT fallback. No MBR primary produced a volume boot record.
; Read LBA 0 again. The last tried partition sector sits in the window.
; A protective entry is the only signal that points at GPT. The MBR
; type bytes are read here for the first time. Any one of the four
; primaries with type $EE opens the pass. When none carries $EE the
; pass never starts and the failure code is unchanged.
; fat_work holds the walk state. The saved start LBAs are dead here.
; The walk state is six bytes, fat_work+0 to +5:
; fat_work+0 is the entry-array sector LBA. The low byte is first.
; fat_work+4 is the entry index in the sector. It runs 0 to 3.
; fat_work+5 is the number of entries left to scan.
; fat_gptmark marks an entry that passed the volume boot record
; check. fat_work holds the total sector count across bytes 4 to 7
; during the parse, so the marker stays outside fat_work.
; fat_mount_vol_bad routes a marked parse to fat_mount_gfail. The
; mount entry clears the marker.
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
; The Game Boy core has no 16-bit (nn) load or store except HL. The
; walk keeps the LBA in byte slots and the entry index in one byte.
fat_mount_gpt:
    ld      bc,0                            ; LBA 0
    ld      de,0
    call    fat_move_window                 ; read LBA 0 again
    jp      NC,fat_mount_fail                ; the MBR is not readable. Same failure as before.
    ld      hl,fatwin+MBR_PTE+PTE_Type       ; the first primary type byte
    ld      b,4                              ; four primary entries
fat_mount_gee:
    ld      a,(hl)
    cp      $EE                             ; protective entry type
    jr      Z,fat_mount_gpth                 ; any one $EE opens the pass
    ld      de,SZ_PTE                        ; step to the next 16-byte entry
    add     hl,de
    djnz    fat_mount_gee                    ; a primary type byte remains
    jp      fat_mount_fail                   ; no protective entry. The pass stays closed.
; Read the GPT header at LBA 1.
fat_mount_gpth:
    ld      bc,0                            ; LBA 1
    ld      de,GPT_HDR_LBA
    call    fat_move_window                 ; read the GPT header
    jp      NC,fat_mount_gfail               ; the header is not readable
; The signature check compares the eight bytes to the "EFI PART" literal.
    ld      de,fatwin+GPT_SIG               ; window byte pointer
    ld      hl,gpt_sig                      ; the eight-byte literal
    ld      b,GPT_SIG_LEN                   ; eight bytes
fat_mount_gsig:
    ld      a,(de)
    cp      (hl+)                           ; one byte at a time, step the literal
    jp      NZ,fat_mount_gfail              ; the signature is not EFI PART
    inc     de
    djnz    fat_mount_gsig                  ; a signature byte remains
; HeaderSize at offset 12 must be 92.
    ld      a,(fatwin+GPT_HSIZE)
    cp      92                              ; header size low byte
    jp      NZ,fat_mount_gfail
    ld      hl,fatwin+GPT_HSIZE+1
    ld      a,(hl+)
    or      (hl+)
    or      (hl)
    jp      NZ,fat_mount_gfail               ; header size is not 92
; The entry-array LBA at offset 72 needs a zero high dword.
    ld      hl,fatwin+GPT_PTE_LBA+4
    ld      a,(hl+)
    or      (hl+)
    or      (hl+)
    or      (hl)
    jp      NZ,fat_mount_gfail               ; the entry array is at or past $100000000
    ld      a,(fatwin+GPT_PTE_LBA+3)
    cp      (MAX_LBA28>>24)+1               ; high byte at or past $10
    jp      NC,fat_mount_gfail               ; the entry array is at or past $10000000
; Copy the four LBA bytes to the walk slot and keep the OR in B.
    ld      hl,fatwin+GPT_PTE_LBA
    ld      a,(hl+)
    ld      (fat_work),a
    ld      b,a
    ld      a,(hl+)
    ld      (fat_work+1),a
    or      b
    ld      b,a
    ld      a,(hl+)
    ld      (fat_work+2),a
    or      b
    ld      b,a
    ld      a,(hl+)
    ld      (fat_work+3),a
    or      b
    jp      Z,fat_mount_gfail                ; an entry-array LBA of zero is invalid
; The entry count field at offset 80. The scan covers at most sixteen.
; A high count byte means more than 255 entries. The scan clamps then.
    ld      hl,fatwin+GPT_PTE_CNT+1
    ld      a,(hl+)
    or      (hl+)
    or      (hl)
    jp      NZ,fat_mount_gclamp              ; past 255 entries. Sixteen is enough.
    ld      a,(fatwin+GPT_PTE_CNT)           ; the low count byte
    or      a
    jp      Z,fat_mount_gfail                ; the header claims no entries
    cp      GPT_MAX+1                        ; more than sixteen
    jr      C,fat_mount_gesz                 ; one to sixteen entries
fat_mount_gclamp:
    ld      a,GPT_MAX                        ; sixteen entries is enough
fat_mount_gesz:
    ld      (fat_work+5),a                   ; the entries left to scan
; The entry size at offset 84 must be 128.
    ld      a,(fatwin+GPT_PTE_SZ)
    cp      SZ_GPT_ENT                      ; 128
    jp      NZ,fat_mount_gfail
    ld      hl,fatwin+GPT_PTE_SZ+1
    ld      a,(hl+)
    or      (hl+)
    or      (hl)
    jp      NZ,fat_mount_gfail               ; the entry size is not 128
    xor     a
    ld      (fat_work+4),a                  ; the first entry index is zero
; Walk one entry. fat_move_window runs at the top of every entry. When
; the last step probed a partition, the window holds that partition, so
; this call reloads the array sector. A hit on the array sector is free.
fat_mount_gwalk:
    ld      a,(fat_work+5)
    or      a
    jp      Z,fat_mount_gfail                ; no entry left. 13.
    dec     a
    ld      (fat_work+5),a                  ; one entry is consumed
    ld      hl,fat_work                     ; the entry-array sector LBA
    ld      e,(hl+)
    ld      d,(hl+)
    ld      c,(hl+)
    ld      b,(hl)
    call    fat_move_window                 ; a window hit does not read
    jp      NC,fat_mount_gfail               ; the entry array is not readable
    ld      a,(fat_work+4)                  ; entry index times 128
    ld      l,a
    ld      h,0
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl
    ld      de,fatwin+GPT_ENT_LBA           ; FirstLBA of the entry
    add     hl,de
    ld      e,(hl+)
    ld      d,(hl+)
    ld      c,(hl+)
    ld      b,(hl+)                         ; BCDE is the partition start LBA
    ld      a,(hl+)                         ; start LBA high dword
    or      (hl+)
    or      (hl+)
    or      (hl)
    jp      NZ,fat_mount_gnext              ; the start is at or past $100000000
    ld      a,b
    cp      (MAX_LBA28>>24)+1               ; high byte at or past $10
    jp      NC,fat_mount_gnext              ; the start is at or past $10000000
    ld      a,b
    or      c
    or      d
    or      e
    jp      Z,fat_mount_gnext               ; an unused entry has a zero start
    call    fat_move_window                 ; read the partition sector
    jr      C,fat_mount_gchk
    ld      a,1                             ; 1 is a sector error
    ld      (_cpm_fat_vol+27),a
    jr      fat_mount_gnext
; The partition sector was read.
fat_mount_gchk:
    xor     a
    ld      (_cpm_fat_vol+27),a             ; this read is not a sector error
    call    fat_check_vbr                   ; carry means a volume boot record
    ld      a,1                             ; marker value. The stores keep carry
    ld      hl,fat_gptmark                  ; write the marker before the test
    ld      (hl),a                          ; 1 when this parse came from a GPT entry
    jp      C,fat_parse_bpb                 ; first VBR wins. The volume is in the window.
fat_mount_gnext:
    xor     a                               ; a rejected probe leaves the
    ld      (fat_gptmark),a                 ; marker clear for the next entry
    ld      a,(fat_work+4)                  ; step to the next entry index
    inc     a
    cp      GPT_ENTS_SEC                    ; four entries per sector
    jr      NZ,fat_mount_gidx               ; the next entry stays in this sector
    xor     a
fat_mount_gidx:
    ld      (fat_work+4),a                  ; the next entry index
    jr      Z,fat_mount_gsec                ; the sector changed
    jp      fat_mount_gwalk
fat_mount_gsec:
    ld      hl,fat_work                     ; advance the walk LBA byte 0
    inc     (hl)
    jp      NZ,fat_mount_gwalk
    ld      hl,fat_work+1
    inc     (hl)
    jp      NZ,fat_mount_gwalk
    inc     hl
    inc     (hl)
    jp      NZ,fat_mount_gwalk
    inc     hl
    inc     (hl)                            ; byte 3. Bound-check it
    ld      a,(fat_work+3)
    cp      (MAX_LBA28>>24)+1               ; the array LBA stayed under $10000000
    jp      NC,fat_mount_gfail               ; a past-limit array ends the scan
    jp      fat_mount_gwalk

; A started GPT pass that misses is FR_NO_FILESYSTEM, even when an
; entry sector read stored 1 or a VBR-like sector stored 19. Clear the
; error byte, then report 13.
fat_mount_gfail:
    xor     a
    ld      (_cpm_fat_vol+27),a             ; a GPT miss leaves no other code
    jp      fat_mount_fail
gpt_sig:
    defb    "EFI PART"                      ; the eight-byte header signature

; Read the FAT32 info sector. The volume boot record is still in fatwin.
; Offset 48 holds the info-sector number.
; A field of $FFFFFFFF means the value is unknown.
; A bad info sector leaves the hint clear.
; The mount still succeeds.
; Call. No arguments. The volume boot record is still in fatwin.
; Return. This helper does not fail the mount.
; Return. Carry here is not a mount status. The caller sets carry after the return.
; Writes. A valid next-free hint is stored at fat_last_clst.
; Writes. A valid free count is stored at _cpm_fat_vol+28 and +25 is set.
; Clobber. AF, BC, DE, HL.
fat_seed_fsinfo:
    call    fat_ldhl
    defw    fatwin+BPB_FSInfo
    ld      a,h
    or      l
    ret     Z                               ; offset 48 is zero and the hint stays clear
    inc     hl
    ld      a,h
    or      l
    ret     Z                               ; offset 48 was $FFFF and the hint stays clear
    dec     hl
    ld      de,hl                           ; DE = sector offset
    call    fat_ldhl
    defw    fat_winsect
    add     hl,de                           ; volume LBA plus offset 48
    ld      de,hl
    call    fat_ldhl
    defw    fat_winsect+2
    ld      a,l
    adc     a,0
    ld      l,a
    ld      a,h
    adc     a,0
    cp      (MAX_LBA28>>24)+1               ; high byte at or past $10
    ret     NC                              ; an FSInfo LBA at or past $10000000 leaves the hint clear
    ld      h,a
    ld      bc,hl
    push    bc
    push    de
    call    fat_move_window                 ; read the info sector
    jp      NC,seed_drop                    ; the info sector was not read
    ld      hl,fatwin
    ld      a,(hl+)
    cp      $52                             ; lead byte 'R'
    jp      NZ,seed_drop                    ; the lead signature is not RRaA
    ld      a,(hl+)
    cp      $52                             ; lead byte 'R'
    jp      NZ,seed_drop                    ; the lead signature is not RRaA
    ld      a,(hl+)
    cp      $61                             ; lead byte 'a'
    jp      NZ,seed_drop                    ; the lead signature is not RRaA
    ld      a,(hl)
    cp      $41                             ; lead byte 'A'
    jp      NZ,seed_drop                    ; the lead signature is not RRaA
    ld      hl,fatwin+484
    ld      a,(hl+)
    cp      $72                             ; structure byte 'r'
    jp      NZ,seed_drop                    ; the structure signature is not rrAa
    ld      a,(hl+)
    cp      $72                             ; structure byte 'r'
    jp      NZ,seed_drop                    ; the structure signature is not rrAa
    ld      a,(hl+)
    cp      $41                             ; structure byte 'A'
    jp      NZ,seed_drop                    ; the structure signature is not rrAa
    ld      a,(hl)
    cp      $61                             ; structure byte 'a'
    jp      NZ,seed_drop                    ; the structure signature is not rrAa
    ld      a,(fatwin+510)
    cp      $55                             ; offset 510 low byte
    jp      NZ,seed_drop                    ; the info sector has no 55 AA
    ld      a,(fatwin+511)
    cp      $AA                             ; offset 510 high byte
    jp      NZ,seed_drop                    ; the info sector has no 55 AA
    pop     hl
    call    fat_sthl
    defw    fat_fsi_lba
    pop     hl
    call    fat_sthl
    defw    fat_fsi_lba+2
    xor     a
    ld      (fat_fsi_dirty),a
    ld      hl,fatwin+492                   ; next-free hint
    call    fat_ld32                        ; load the next-free hint
    ld      a,e
    and     d
    and     c
    and     b
    cp      $FF                             ; $FFFFFFFF
    jr      Z,seed_free                     ; the next-free hint is unknown
    call    fat_clst_ok                     ; C: hint is not a cluster
    jr      C,seed_free                     ; hint out of range
    ld      hl,de
    call    fat_sthl
    defw    fat_last_clst
    ld      hl,bc
    call    fat_sthl
    defw    fat_last_clst+2
; Read the free-count field.
seed_free:
    ld      hl,fatwin+488                   ; free count
    call    fat_ld32                        ; load the free count
    ld      a,e
    and     d
    and     c
    and     b
    cp      $FF                             ; $FFFFFFFF
    ret     Z                               ; the free count is unknown
    push    bc
    push    de
    call    fat_ldhl
    defw    _cpm_fat_vol+4                  ; nclst = n_fatent - 2
    ld      a,l
    sub     2                               ; n_fatent - 2 = nclst
    ld      l,a
    ld      a,h
    sbc     a,0
    ld      h,a
    call    fat_sthl
    defw    fat_work
    call    fat_ldhl
    defw    _cpm_fat_vol+6
    ld      a,l
    sbc     a,0
    ld      l,a
    ld      a,h
    sbc     a,0
    ld      h,a
    call    fat_sthl
    defw    fat_work+2
    pop     de                              ; free count
    pop     bc
    ld      hl,fat_work
    ld      a,(hl+)
    sub     e                               ; nclst minus the free count
    ld      a,(hl+)
    sbc     a,d
    ld      a,(hl+)
    sbc     a,c
    ld      a,(hl)
    sbc     a,b
    ret     C                               ; the free count is above nclst
    ld      hl,de
    call    fat_sthl
    defw    _cpm_fat_vol+28
    ld      hl,bc
    call    fat_sthl
    defw    _cpm_fat_vol+30
    ld      a,1
    ld      (_cpm_fat_vol+25),a             ; the free count is valid
    ret
; The info sector is not usable. Leave the hint clear.
seed_drop:
    pop     hl
    pop     hl
    ret
