defvars base+2

{
#if 0
    skipped ds.b 1
#endif
    ds
    DS DS.B (2+3)
    DS.W 0
    marker
} : module after_block
defvars 1 { name ds.p length+1 } : section after_inline
defvars 2 { }
#if marker
module leaked
#endif
