label: dMa.WR0 1,symbol+2,(3*4) : module after_dma
section next_line
dma.WR0 1, ; continue
 2,
 3 \ module after_dma
dma.WR0 symbol
label: dMa.WR1 1,symbol+2,(3*4) : module after_dma
section next_line
dma.WR1 1, ; continue
 2,
 3 \ module after_dma
dma.WR1 symbol
label: dMa.WR2 1,symbol+2,(3*4) : module after_dma
section next_line
dma.WR2 1, ; continue
 2,
 3 \ module after_dma
dma.WR2 symbol
label: dMa.WR3 1,symbol+2,(3*4) : module after_dma
section next_line
dma.WR3 1, ; continue
 2,
 3 \ module after_dma
dma.WR3 symbol
label: dMa.WR4 1,symbol+2,(3*4) : module after_dma
section next_line
dma.WR4 1, ; continue
 2,
 3 \ module after_dma
dma.WR4 symbol
label: dMa.WR5 1,symbol+2,(3*4) : module after_dma
section next_line
dma.WR5 1, ; continue
 2,
 3 \ module after_dma
dma.WR5 symbol
label: dMa.WR6 1,symbol+2,(3*4) : module after_dma
section next_line
dma.WR6 1, ; continue
 2,
 3 \ module after_dma
dma.WR6 symbol
label: dMa.CMD 1,symbol+2,(3*4) : module after_dma
section next_line
dma.CMD 1, ; continue
 2,
 3 \ module after_dma
dma.CMD symbol
#define VALUE 42
dma.wr0 1,
; skip a comment

#if 0
invalid tokens
#endif
    VALUE+2,
    other=3 : module after_dma
#if other
module leaked
#endif
dma.cmd 7