/* A storage class is not a parameter name in a declaration. */
#if CASE == 0
typedef char (*F)(static);
#elif CASE == 1
char (*fp)(static);
#elif CASE == 2
int g(static);
#elif CASE == 3
int f(int static);
#elif CASE == 4
int fd(int static) { return 1; }
#elif CASE == 5
int kr(static) int static; { return 0; }
#elif CASE == 6
int fp2(int (static));
#elif CASE == 7
int fa(int auto);
#elif CASE == 8
int fe(int extern);
#elif CASE == 9
int ft(int typedef);
#else
#error bad CASE
#endif
