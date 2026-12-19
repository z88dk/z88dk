#ifndef RASTERCOLOR_H_
#define RASTERCOLOR_H_

#include "types.h"

void rastercolor_init(void);
#ifdef TARGET_GG
void rastercolor_fill(u16* pal, u8 idx); 
void rastercolor_setRowColor(u8 row, u16* pal, u8 idx);
#else
void rastercolor_fill(u8* pal, u8 idx);
void rastercolor_setRowColor(u8 row, u8* pal, u8 idx);
#endif

void inline rastercolor_start(void);
void rastercolor_hint(void);
void rastercolor_vint(void);

#endif /* RASTERCOLOR_H_ */
