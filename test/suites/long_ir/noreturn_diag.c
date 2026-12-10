/* noreturn functions that can return: ok1 and ok3 do not, the other four do
   (ok2 because die is not itself noreturn). The Makefile rule counts them. */
extern void die(void);
[[noreturn]] void ok1(void) { for (;;) ; }
[[noreturn]] void ok2(void) { die(); }
[[noreturn]] void ok3(int x) { if (x) ok1(); else ok2(); }
[[noreturn]] void bad1(void) { return; }
[[noreturn]] void bad2(int x) { if (x) ok1(); }
[[noreturn]] void bad3(void) { }
