/*
 *  stdint.h - integer types
 *
 *	$Id: stdbool.h,v 1.1 2012-04-20 15:46:39 stefano Exp $
 */

#ifndef __STDBOOL_H__
#define __STDBOOL_H__

#include <sys/compiler.h>

#ifndef __80CC
/* 80cc treats bool, true, false as C23 keywords */
typedef unsigned char bool;

#define true 1
#define false 0
#endif

#define __bool_true_false_are_defined 1

#endif

