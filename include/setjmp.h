/*
 *	setjmp.h
 *
 *	Routines for dealing with longjmps
 *
 *	$Id: setjmp.h,v 1.7 2016-03-25 22:10:53 dom Exp $
 */


#ifndef __SETJMP_H__
#define __SETJMP_H__

#include <sys/compiler.h>

/*
 * We have no register variables so we just need to
 * save sp and pc (and ix to cope with sdcc)
 */

typedef struct {
	int	iy;
	int	ix;
	int	sp;
	int	pc;
} jmp_buf;

#ifndef __Z88DK_NORETURN
#ifdef __80CC
#define __Z88DK_NORETURN _Noreturn
#else
#define __Z88DK_NORETURN
#endif
#endif

#define setjmp(env)         l_setjmp(&(env))
#define longjmp(env, val)   l_longjmp(&(env), val)

/* Not through __ZPROTO1: setjmp has to see its caller's frame, not a wrapper's. x80cc gets the
   arguments of both on the stack, as the library takes them, from the variadic declaration. */
extern int __LIB__ l_setjmp(jmp_buf *env __ZPROTO_VA);
extern __Z88DK_NORETURN int __LIB__ l_longjmp(jmp_buf *env, int val __ZPROTO_VA) __stdc;

#endif /* _SETJMP_H */
