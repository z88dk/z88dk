/*
 *  stdint.h - integer types
 *
 *	$Id: stdbool.h,v 1.1 2012-04-20 15:46:39 stefano Exp $
 */

#ifndef __STDBOOL_H__
#define __STDBOOL_H__

#include <sys/compiler.h>

#if !(defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L)
/* From C23 bool, true and false are keywords. zcc sets __STDC_VERSION__ from -std= (80cc defaults to C23;
   sccz80 and sdcc default to C99, and sccz80 stays there) */
typedef unsigned char bool;

#define true 1
#define false 0
#endif

#define __bool_true_false_are_defined 1

#endif

