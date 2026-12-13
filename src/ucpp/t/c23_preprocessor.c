/* C23 / C2y preprocessor features: #elifdef, #elifndef, __COUNTER__, __VA_OPT__ and
   an omitted variable argument. Each line below that starts with "R " is checked by
   t/c23_preprocessor.t after preprocessing. */
#define A
#undef B

#ifdef B
R_ELIFDEF wrong
#elifdef A
R_ELIFDEF ok
#else
R_ELIFDEF wrong
#endif

#ifdef B
R_ELIFNDEF wrong
#elifndef B
R_ELIFNDEF ok
#else
R_ELIFNDEF wrong
#endif

#ifdef A
R_FIRST ok
#elifdef A
R_FIRST wrong
#endif

#if 0
R_CHAIN wrong
#elifdef B
R_CHAIN wrong
#elifndef A
R_CHAIN wrong
#else
R_CHAIN ok
#endif

R_COUNTER __COUNTER__ __COUNTER__ __COUNTER__
#ifdef __COUNTER__
R_HAS_COUNTER ok
#endif

#define SUM(x, ...) (x __VA_OPT__(+ __VA_ARGS__))
R_SUM1 SUM(1)
R_SUM2 SUM(1, 2)
R_SUM3 SUM(1, 2, 3)
R_SUM4 SUM(1, )
#define F(a, ...) f(a __VA_OPT__(,) __VA_ARGS__)
R_F1 F(1)
R_F2 F(1, 2, 3)
#define G(...) g(0 __VA_OPT__(, __VA_ARGS__))
R_G1 G()
R_G2 G(5, 6)
#define H(x, ...) x ## __VA_OPT__(_yes)
R_H1 H(a)
R_H2 H(a, 1)
#define N(...) __VA_OPT__(first) __VA_OPT__(second)
R_N1 N()
R_N2 N(1)
