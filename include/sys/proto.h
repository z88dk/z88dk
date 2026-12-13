#ifndef __SYS_PROTO_H__
#define __SYS_PROTO_H__

// 
// 

// x80cc passes the arguments of a variadic function on the stack, right to left, and nothing
// else that way: the reversed parameter list below then arrives as __smallc wants it.
#ifdef __X80CC
#define __ZPROTO_VA , ...
#else
#define __ZPROTO_VA
#endif

// One argument: its order cannot matter, so only x80cc is touched. It gets the argument on the
// stack through the variadic __name (___name in the library), and every other compiler gets
// the declaration exactly as it was written: r = return type, lib = __LIB__ or nothing, p = * or
// nothing, attr = __smallc or nothing.
#ifdef __X80CC
#define __ZPROTO1(r,lib,p,n,t1,a1,attr) extern r p __##n  (t1 a1 __ZPROTO_VA); \
  static inline r p n(t1 a1) { return __##n  (a1); }
#else
#define __ZPROTO1(r,lib,p,n,t1,a1,attr) extern r lib p n(t1 a1) attr;
#endif

#if __SCCZ80
#define __ZPROTO2(r,p, n,t1,a1,t2,a2) extern r __LIB__ p n(t1 a1,t2 a2) __smallc;
#elif __SDCC
#define __ZPROTO2(r,p, n,t1,a1,t2,a2) extern r p n(t1 a1,t2 a2) __smallc;
#else
#define __ZPROTO2(r,p, n,t1, a1,t2, a2) extern r p __##n  (t2 a2,t1 a1 __ZPROTO_VA); \
  __attribute__((always_inline)) \
  static inline r p n(t1 a1,t2 a2) \
        __attribute__((overloadable)) \
        __attribute__((enable_if(1, ""))) { \
        return __##n  (a2,a1); \
  }
#endif

#if __SCCZ80
#define __ZPROTO3(r,p, n,t1,a1,t2,a2,t3,a3) extern r __LIB__ p n(t1 a1,t2 a2, t3 a3) __smallc;
#elif __SDCC
#define __ZPROTO3(r,p, n,t1,a1,t2,a2,t3,a3) extern r p n(t1 a1,t2 a2, t3 a3) __smallc;
#else
#define __ZPROTO3(r,p, n,t1,a1,t2,a2,t3,a3) extern r p __##n  (t3 a3, t2 a2,t1 a1 __ZPROTO_VA); \
  __attribute__((always_inline)) \
  static inline r p n(t1 a1,t2 a2, t3 a3) \
        __attribute__((overloadable)) \
        __attribute__((enable_if(1, ""))) { \
        return __##n  (a3, a2,a1); \
  }
#endif

// __ZPROTO2/3 for a function with no effect but its result (__z88dk_pure in sys/compiler.h): the
// same declaration with the mark in it. __ZPROTO1 takes it in its attr argument.
#if __SCCZ80
#define __ZPROTO2_PURE(r,p, n,t1,a1,t2,a2) extern r __LIB__ p n(t1 a1,t2 a2) __smallc __z88dk_pure;
#define __ZPROTO3_PURE(r,p, n,t1,a1,t2,a2,t3,a3) extern r __LIB__ p n(t1 a1,t2 a2, t3 a3) __smallc __z88dk_pure;
#elif __SDCC
#define __ZPROTO2_PURE(r,p, n,t1,a1,t2,a2) extern r p n(t1 a1,t2 a2) __smallc __z88dk_pure;
#define __ZPROTO3_PURE(r,p, n,t1,a1,t2,a2,t3,a3) extern r p n(t1 a1,t2 a2, t3 a3) __smallc __z88dk_pure;
#else
#define __ZPROTO2_PURE(r,p, n,t1,a1,t2,a2) __ZPROTO2(r,p, n,t1,a1,t2,a2)
#define __ZPROTO3_PURE(r,p, n,t1,a1,t2,a2,t3,a3) __ZPROTO3(r,p, n,t1,a1,t2,a2,t3,a3)
#endif

#if __SCCZ80
#define __ZPROTO4(r,p, n,t1,a1,t2,a2,t3,a3,t4,a4) extern r __LIB__ p n(t1 a1,t2 a2, t3 a3,t4 a4) __smallc;
#elif __SDCC
#define __ZPROTO4(r,p, n,t1,a1,t2,a2,t3,a3,t4,a4) extern r p n(t1 a1,t2 a2, t3 a3, t4 a4) __smallc;
#else
#define __ZPROTO4(r,p, n,t1,a1,t2,a2,t3,a3,t4,a4) extern r p __##n  (t4 a4, t3 a3, t2 a2,t1 a1 __ZPROTO_VA); \
  __attribute__((always_inline)) \
  static inline r p n(t1 a1,t2 a2, t3 a3, t4 a4) \
        __attribute__((overloadable)) \
        __attribute__((enable_if(1, ""))) { \
        return __##n  (a4, a3, a2,a1); \
  }
#endif

#if __SCCZ80
#define __ZPROTO5(r,p, n,t1,a1,t2,a2,t3,a3,t4,a4,t5,a5) extern r __LIB__ p n(t1 a1,t2 a2, t3 a3,t4 a4,t5 a5) __smallc;
#elif __SDCC
#define __ZPROTO5(r,p, n,t1,a1,t2,a2,t3,a3,t4,a4,t5,a5) extern r p n(t1 a1,t2 a2, t3 a3, t4 a4,t5 a5) __smallc;
#else
#define __ZPROTO5(r,p, n,t1,a1,t2,a2,t3,a3,t4,a4,t5,a5) extern r p __##n  (t5 a5, t4 a4, t3 a3, t2 a2,t1 a1 __ZPROTO_VA); \
  __attribute__((always_inline)) \
  static inline r p n(t1 a1,t2 a2, t3 a3,t4 a4,t5 a5) \
        __attribute__((overloadable)) \
        __attribute__((enable_if(1, ""))) { \
        return __##n  (a5, a4, a3, a2,a1); \
  }
#endif



#endif
