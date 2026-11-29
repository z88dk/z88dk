
SECTION code_l_sccz80
PUBLIC  l_i64_sint2i64
PUBLIC  l_i64_slong2i64

EXTERN  __i64_acc


l_i64_sint2i64:
    ld      a,h
    rlca
    sbc     a
    ld      e,a
    ld      d,a
l_i64_slong2i64:
    ld      c,l
    ld      b,h
    ld      hl,__i64_acc
    ld      (hl+),c
    ld      (hl+),b
    ld      (hl+),e
    ld      (hl+),d
    ld      a,d
    rlca
    sbc     a
    ld      (hl+),a
    ld      (hl+),a
    ld      (hl+),a
    ld      (hl),a
    ret
