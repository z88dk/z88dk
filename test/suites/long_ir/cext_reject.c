/* One feature per -DT_<name>: --reject=<name> or its group must turn it away. */
#if defined(T_CASE_RANGES)
int f(int v) { switch (v) { case 1 ... 3: return 1; } return 0; }
#elif defined(T_ELVIS)
int f(int v) { return v ?: 2; }
#elif defined(T_HEX_FLOAT)
int f(void) { return (int)0x1p3; }
#elif defined(T_OCTAL_PREFIX)
int f(void) { return 0o17; }
#elif defined(T_DELIMITED_ESCAPES)
int f(void) { return '\x{41}'; }
#elif defined(T_COUNTOF)
int f(void) { int a[3]; return _Countof(a); }
#elif defined(T_NAMED_LOOPS)
int f(void) { a: for (;;) { for (;;) break a; } return 1; }
#elif defined(T_SELECTION_DECLARATIONS)
int g(void) { return 1; }
int f(void) { if (int x = g(); x > 0) return x; return 0; }
#elif defined(T_UTF8_IDENTIFIERS)
int f(void) { int café = 1; return café; }
#elif defined(T_KR_DEFINITION)
int f(a) int a; { return a; }
#elif defined(T_EMPTY_PARAMETER_LIST)
int g();
int f(void) { return g(); }
#else
#error "no feature selected"
#endif
