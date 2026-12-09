#ifndef __STDNORETURN_H__
#define __STDNORETURN_H__

/*
 * C11 <stdnoreturn.h>.
 *
 * 80cc and sdcc know _Noreturn. sccz80 does not, so there it expands to nothing and
 * the function is simply not marked.
 */

#if !defined(__80CC) && !defined(__SDCC)
#define _Noreturn
#endif

#define noreturn _Noreturn

#endif
