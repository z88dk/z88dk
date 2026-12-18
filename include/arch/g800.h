#ifndef __G800_H__
#define __G800_H__

#include <sys/compiler.h>

// invlcd(1) -> invert LCD display
// invlcd(0) -> undo inversion
extern void __LIB__  invlcd(int invert) __z88dk_fastcall;

// lcd_contrast(x) - set LCD contrast (0..17)
extern void __LIB__  lcd_contrast(int contrast) __z88dk_fastcall;

// Turn on/off the LCD display
extern void __LIB__  lcd_on(void);
extern void __LIB__  lcd_off(void);

#endif
