/* Same-line storage that must be rejected. Each CASE is one declaration. */
#if !defined(CASE) || CASE == 0
int static extern x = 1;
#elif CASE == 1
int static static x;
#elif CASE == 2
int main(void) { int static static x; return x; }
#elif CASE == 3
int main(void) { int const static static x; return x; }
#elif CASE == 4
int main(void) { int static typedef T; T x; return x; }
#elif CASE == 5
int main(void) { int extern x = 1; return x; }
#else
#error "unknown CASE"
#endif
