#ifndef __STDALIGN_H__
#define __STDALIGN_H__

/*
 * C11 <stdalign.h>.
 *
 * 80cc and sdcc know _Alignas and _Alignof. sccz80 does not: there alignas(x) is
 * dropped and alignof(x) is 1, which is what the targets guarantee, since nothing
 * is padded for alignment.
 */

#if defined(__80CC) || defined(__SDCC)

#define alignas _Alignas
#define alignof _Alignof

#else

#define alignas(x)
#define alignof(x) 1

#endif

#define __alignas_is_defined 1
#define __alignof_is_defined 1

#endif
