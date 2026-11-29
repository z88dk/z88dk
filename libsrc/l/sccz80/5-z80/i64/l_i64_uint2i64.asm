
SECTION code_l_sccz80
PUBLIC  l_i64_uint2i64
PUBLIC  l_i64_ulong2i64

EXTERN  __i64_acc


l_i64_uint2i64:
    ld      de,0
l_i64_ulong2i64:
    ld      c,l
    ld      b,h
    ld      hl,__i64_acc
    ld      (hl+),c
    ld      (hl+),b
    ld      (hl+),e
    ld      (hl+),d
    xor     a
    ld      (hl+),a
    ld      (hl+),a
    ld      (hl+),a
    ld      (hl),a
    ret
